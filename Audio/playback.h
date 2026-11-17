#ifndef PLAYBACK_H
#define PLAYBACK_H

#include "synth.h"
#include <cstddef>
#include <memory>
#include <vector>

// Core playback only: no audio device and no Python dependency.
// All public calls must be serialized on one thread until a command queue
// or another synchronization mechanism is added at integration time.
enum class Playback_State { Stopped, Playing, Paused };

struct Playback_Channel_State
{
    Channel_Key key;
    bool enabled = true;
    double gain = 1.0;       // User-selected gain, 0.0 to 1.0.
};

class Playback_Engine
{
public:
    // Backend retains/shared-owns the immutable song for the engine's lifetime.
    bool Load_Song(std::shared_ptr<const Rendered_Song> song);
    void Unload_Song();

    bool Play();
    bool Pause();
    bool Stop();  // Stops and resets to sample 0.

    bool Seek_To_Sample(std::size_t sample);
    // occurrence is zero-based in performed order; use it to disambiguate repeats.
    bool Seek_To_Measure(int measureNumber, std::size_t occurrence = 0);
    bool Seek_To_Performed_Measure(std::size_t performedIndex);

    bool Set_Channel_Enabled(const Channel_Key& key, bool enabled);
    bool Set_Channel_Gain(const Channel_Key& key, double gain);
    bool Set_Master_Gain(double gain);

    // Called by the future audio-output adapter. Writes requestedFrames mono
    // samples; unwritten/end-of-song/paused frames are set to zero.
    // Returns the count of song frames consumed (zero when paused/stopped).
    std::size_t Render_Audio_Block(float* output, std::size_t requestedFrames);

    Playback_State Get_State() const { return state_; }
    std::size_t Get_Position() const { return position_; }
    std::size_t Get_Total_Samples() const;
    double Get_Sample_Rate() const;
    double Get_Master_Gain() const { return masterGain_; }
    const std::vector<Playback_Channel_State>& Get_Channels() const { return channelStates_; }
    bool Has_Song() const { return static_cast<bool>(song_); }

private:
    struct Channel_Runtime
    {
        double currentGain = 1.0;
        double targetGain = 1.0;
    };

    std::size_t Find_Channel(const Channel_Key& key) const;
    void Reset_Gain_Ramps();

    std::shared_ptr<const Rendered_Song> song_;
    std::vector<Playback_Channel_State> channelStates_;
    std::vector<Channel_Runtime> runtime_;
    Playback_State state_ = Playback_State::Stopped;
    std::size_t position_ = 0;
    double masterGain_ = 0.25;  // Headroom for four simultaneously active voices.
};

#endif
