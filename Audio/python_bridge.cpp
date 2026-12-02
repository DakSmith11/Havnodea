// OPTIONAL Python adapter. Does not alter Parser, Synth, Playback, or Filter.
// All operations are serialized with one mutex; no hard real-time guarantees.
#include "parser.h"
#include "synth.h"
#include "playback.h"
#include "filter.h"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/numpy.h>

#include <algorithm>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace py = pybind11;

namespace {
class NativeSession {
public:
    // Import and render offline, then replace the song only on success.
    // Release the GIL while doing expensive native work.
    void load_musicxml(const std::string& path) {
        if (path.empty()) throw std::invalid_argument("MusicXML path cannot be empty");
        auto prepared = std::make_shared<Rendered_Song>();
        {
            py::gil_scoped_release unlock;
            XML_Score score;
            if (!Mxml_Reader(path, score))
                throw std::runtime_error("MusicXML parsing failed");
            const auto order = Build_Playback_Order(score);
            XML_Score performed;
            if (order.empty() || !Build_Performed_Score(score, order, performed))
                throw std::runtime_error("Could not build performed score");
            Merge_Ties(performed);
            Song song;
            XML_Score_to_Song(performed, song);
            if (!Render_Song(song, *prepared, Piano_Model::Automatic))
                throw std::runtime_error("Song rendering failed");
        }
        std::lock_guard<std::mutex> guard(mutex_);
        if (!prepared->channels.empty()) {
            if (!playback_.Load_Song(prepared))
                throw std::runtime_error("Playback rejected rendered song");
        } else {
            // Rest-only scores may render successfully but cannot be loaded
            // by the current Playback_Engine. Treat as unsupported for playback.
            throw std::runtime_error("Song has no playable audio channels");
        }
        rendered_ = std::move(prepared);
        filters_ = Filter_Manager{}; // Invalidate assignments from the old song.
        filtersConfigured_ = false;
    }

    // These assignments are explicit. Never infer SATB labels from part/staff.
    void configure_filters(const std::vector<Channel_Assignment>& assignments) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (!rendered_) throw std::runtime_error("No song loaded");
        Filter_Manager candidate;
        if (!candidate.Configure(*rendered_, assignments))
            throw std::invalid_argument("Assignments must cover each channel exactly once");
        if (!candidate.Apply(playback_))
            throw std::runtime_error("Playback rejected filter assignments");
        filters_ = std::move(candidate);
        filtersConfigured_ = true;
    }

    void enable_group(Choir_Group group, bool enabled) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (!filtersConfigured_) throw std::runtime_error("Filters not configured");
        if (!filters_.Set_Group_Enabled(group, enabled) || !filters_.Apply(playback_))
            throw std::runtime_error("Unable to update filter group");
    }

    void set_channel_gain(const Channel_Key& key, double gain) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (!playback_.Set_Channel_Gain(key, gain))
            throw std::invalid_argument("Invalid channel key or gain");
    }

    void set_master_gain(double gain) {
        std::lock_guard<std::mutex> guard(mutex_);
        if (!playback_.Set_Master_Gain(gain))
            throw std::invalid_argument("Master gain must be between 0 and 1");
    }

    void play() { std::lock_guard<std::mutex> guard(mutex_); require(playback_.Play(), "play"); }
    void pause() { std::lock_guard<std::mutex> guard(mutex_); require(playback_.Pause(), "pause"); }
    void stop() { std::lock_guard<std::mutex> guard(mutex_); require(playback_.Stop(), "stop"); }
    void seek_sample(std::size_t position) {
        std::lock_guard<std::mutex> guard(mutex_);
        require(playback_.Seek_To_Sample(position), "seek_sample");
    }
    void seek_measure(int number, std::size_t occurrence = 0) {
        std::lock_guard<std::mutex> guard(mutex_);
        require(playback_.Seek_To_Measure(number, occurrence), "seek_measure");
    }
    void seek_performed_measure(std::size_t index) {
        std::lock_guard<std::mutex> guard(mutex_);
        require(playback_.Seek_To_Performed_Measure(index), "seek_performed_measure");
    }

    void unload() {
        std::lock_guard<std::mutex> guard(mutex_);
        playback_.Unload_Song();
        rendered_.reset();
        filters_ = Filter_Manager{};
        filtersConfigured_ = false;
    }

    py::dict status() const {
        std::lock_guard<std::mutex> guard(mutex_);
        py::dict d;
        d["loaded"] = playback_.Has_Song();
        d["state"] = static_cast<int>(playback_.Get_State());
        d["position_samples"] = playback_.Get_Position();
        d["total_samples"] = playback_.Get_Total_Samples();
        d["sample_rate"] = playback_.Get_Sample_Rate();
        d["master_gain"] = playback_.Get_Master_Gain();
        d["filters_configured"] = filtersConfigured_;
        return d;
    }

    std::vector<Channel_Key> channels() const {
        std::lock_guard<std::mutex> guard(mutex_);
        std::vector<Channel_Key> keys;
        if (rendered_) for (const auto& c : rendered_->channels) keys.push_back(c.key);
        return keys;
    }

    std::vector<Measure_Cue> measure_cues() const {
        std::lock_guard<std::mutex> guard(mutex_);
        return rendered_ ? rendered_->measures : std::vector<Measure_Cue>{};
    }

    // Convenience function for Python prototyping, NOT a real-time callback.
    // A separate native audio adapter should render into preallocated buffers.
    py::tuple read_audio(std::size_t requested_frames) {
        if (requested_frames > 65536)
            throw std::invalid_argument("Maximum read size is 65536 frames");
        py::array_t<float> output(requested_frames);
        std::size_t consumed = 0;
        {
            py::gil_scoped_release unlock;
            std::lock_guard<std::mutex> guard(mutex_);
            consumed = playback_.Render_Audio_Block(output.mutable_data(), requested_frames);
        }
        return py::make_tuple(consumed, std::move(output));
    }

private:
    static void require(bool ok, const char* operation) {
        if (!ok) throw std::runtime_error(std::string("Playback rejected ") + operation);
    }
    mutable std::mutex mutex_;
    std::shared_ptr<const Rendered_Song> rendered_;
    Playback_Engine playback_;
    Filter_Manager filters_;
    bool filtersConfigured_ = false;
};
} // namespace

PYBIND11_MODULE(music_engine, m) {
    m.doc() = "Optional native MusicXML/choir playback interface";
    py::enum_<Choir_Group>(m, "ChoirGroup")
        .value("Soprano", Choir_Group::Soprano)
        .value("Alto", Choir_Group::Alto)
        .value("Tenor", Choir_Group::Tenor)
        .value("Bass", Choir_Group::Bass)
        .value("Piano", Choir_Group::Piano);
    py::enum_<Playback_State>(m, "PlaybackState")
        .value("Stopped", Playback_State::Stopped)
        .value("Playing", Playback_State::Playing)
        .value("Paused", Playback_State::Paused);
    py::class_<Channel_Key>(m, "ChannelKey")
        .def(py::init<>())
        .def_readwrite("part_id", &Channel_Key::partID)
        .def_readwrite("staff", &Channel_Key::staff)
        .def_readwrite("voice", &Channel_Key::voice);
    py::class_<Channel_Assignment>(m, "ChannelAssignment")
        .def(py::init<>())
        .def_readwrite("key", &Channel_Assignment::key)
        .def_readwrite("groups", &Channel_Assignment::groups);
    py::class_<Measure_Cue>(m, "MeasureCue")
        .def_readonly("performed_index", &Measure_Cue::performedIndex)
        .def_readonly("measure_number", &Measure_Cue::measureNumber)
        .def_readonly("source_index", &Measure_Cue::sourceIndex)
        .def_readonly("start_sample", &Measure_Cue::startSample);
    py::class_<NativeSession>(m, "NativeSession")
        .def(py::init<>())
        .def("load_musicxml", &NativeSession::load_musicxml, py::arg("path"))
        .def("configure_filters", &NativeSession::configure_filters, py::arg("assignments"))
        .def("enable_group", &NativeSession::enable_group, py::arg("group"), py::arg("enabled"))
        .def("set_channel_gain", &NativeSession::set_channel_gain, py::arg("key"), py::arg("gain"))
        .def("set_master_gain", &NativeSession::set_master_gain, py::arg("gain"))
        .def("play", &NativeSession::play)
        .def("pause", &NativeSession::pause)
        .def("stop", &NativeSession::stop)
        .def("seek_sample", &NativeSession::seek_sample, py::arg("position"))
        .def("seek_measure", &NativeSession::seek_measure, py::arg("measure_number"), py::arg("occurrence") = 0)
        .def("seek_performed_measure", &NativeSession::seek_performed_measure, py::arg("performed_index"))
        .def("unload", &NativeSession::unload)
        .def("status", &NativeSession::status)
        .def("channels", &NativeSession::channels)
        .def("measure_cues", &NativeSession::measure_cues)
        .def("read_audio", &NativeSession::read_audio, py::arg("requested_frames"));
}
