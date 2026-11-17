
#include "playback.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace std;

namespace
{
bool Same_Channel(const Channel_Key& a, const Channel_Key& b)
{
    return a.partID == b.partID && a.staff == b.staff && a.voice == b.voice;
}
float Clamp_Output(double sample)
{
    // Final emergency protection only; normal mixing should remain below 1.
    if (!isfinite(sample))
    { return 0.0f; }
    return static_cast<float>(max(-1.0, min(1.0, sample)));
}
}

bool Playback_Engine::Load_Song(shared_ptr<const Rendered_Song> song)
{
    if (!song || !isfinite(song->sampleRate) || song->sampleRate <= 0.0 ||
        song->totalSamples == 0 || song->channels.empty()) return false;

    for (size_t i = 0; i < song->channels.size(); ++i)
    {
        const auto& channel = song->channels[i];
        if (channel.samples.size() != song->totalSamples)
        { return false; }
        for (size_t j = 0; j < i; ++j)
        {
            if (Same_Channel(channel.key, song->channels[j].key))
            { return false; }
        }
        for (double value : channel.samples)
        {
            if (!isfinite(value))
            { return false; }
        }
    }
    for (const auto& cue : song->measures)
    {
        if (cue.startSample > song->totalSamples)
        { return false; }
    }

    vector<Playback_Channel_State> newStates;
    vector<Channel_Runtime> newRuntime;
    newStates.reserve(song->channels.size());
    newRuntime.reserve(song->channels.size());
    
    for (const auto& channel : song->channels)
    {
        newStates.push_back({channel.key, true, 1.0});
        newRuntime.push_back({1.0, 1.0});
    }

    song_ = move(song);
    channelStates_ = move(newStates);
    runtime_ = move(newRuntime);
    position_ = 0;
    state_ = Playback_State::Stopped;
    masterGain_ = 0.25;
    return true;
}

void Playback_Engine::Unload_Song()
{
    state_ = Playback_State::Stopped;
    position_ = 0;
    song_.reset();
    channelStates_.clear();
    runtime_.clear();
}

bool Playback_Engine::Play()
{
    if (!song_)
    { return false; }
    
    if (position_ >= song_->totalSamples)
    { position_ = 0; }
    
    state_ = Playback_State::Playing;
    return true;
}
bool Playback_Engine::Pause()
{
    if (!song_ || state_ != Playback_State::Playing)
    { return false; }
    
    state_ = Playback_State::Paused;
    return true;
}
bool Playback_Engine::Stop()
{
    if (!song_)
    { return false; }
    
    state_ = Playback_State::Stopped;
    position_ = 0;
    Reset_Gain_Ramps();
    return true;
}
bool Playback_Engine::Seek_To_Sample(size_t sample)
{
    if (!song_ || sample > song_->totalSamples)
    { return false; }
    
    position_ = sample;
    Reset_Gain_Ramps();
    return true;
}
bool Playback_Engine::Seek_To_Measure(int measureNumber, size_t occurrence)
{
    if (!song_) return false;
    size_t match = 0;
    for (const auto& cue : song_->measures)
    {
        if (cue.measureNumber != measureNumber)
        { continue; }
        
        if (match++ == occurrence)
        { return Seek_To_Sample(cue.startSample); }
    }

    return false;
}
bool Playback_Engine::Seek_To_Performed_Measure(size_t performedIndex)
{
    if (!song_ || performedIndex >= song_->measures.size())
    { return false; }

    return Seek_To_Sample(song_->measures[performedIndex].startSample);
}

size_t Playback_Engine::Find_Channel(const Channel_Key& key) const
{
    for (size_t i = 0; i < channelStates_.size(); ++i)
    {
        if (Same_Channel(channelStates_[i].key, key))
        { return i; }
    }

    return channelStates_.size();
}

bool Playback_Engine::Set_Channel_Enabled(const Channel_Key& key, bool enabled)
{
    const size_t i = Find_Channel(key);

    if (i == channelStates_.size())
    { return false; }
    
    channelStates_[i].enabled = enabled;
    runtime_[i].targetGain = enabled ? channelStates_[i].gain : 0.0;
    return true;
}
bool Playback_Engine::Set_Channel_Gain(const Channel_Key& key, double gain)
{
    if (!isfinite(gain) || gain < 0.0 || gain > 1.0)
    { return false; }

    const size_t i = Find_Channel(key);

    if (i == channelStates_.size())
    { return false; }

    channelStates_[i].gain = gain;
    runtime_[i].targetGain = channelStates_[i].enabled ? gain : 0.0;

    return true;
}
bool Playback_Engine::Set_Master_Gain(double gain)
{
    if (!isfinite(gain) || gain < 0.0 || gain > 1.0)
    { return false; }

    masterGain_ = gain;
    return true;
}

void Playback_Engine::Reset_Gain_Ramps()
{
    for (size_t i = 0; i < runtime_.size(); ++i)
    {
        runtime_[i].currentGain = runtime_[i].targetGain;
    }
}

size_t Playback_Engine::Render_Audio_Block(float* output, size_t requestedFrames)
{
    if (requestedFrames == 0)
    { return 0; }

    if (!output)
    { return 0; }
    
    fill_n(output, requestedFrames, 0.0f);
    
    if (!song_ || state_ != Playback_State::Playing)
    { return 0; }
    
    if (position_ >= song_->totalSamples)
    {
        state_ = Playback_State::Stopped;
        return 0;
    }

    const size_t consumed = min(requestedFrames, song_->totalSamples - position_);
    // A first-order 5 ms gain smoothing step; no allocations in the sample loop.
    const double smoothingFrames = max(1.0, song_->sampleRate * 0.005);
    const double alpha = 1.0 - exp(-1.0 / smoothingFrames);

    for (size_t frame = 0; frame < consumed; ++frame)
    {
        double mixed = 0.0;
        for (size_t ch = 0; ch < channelStates_.size(); ++ch)
        {
            auto& ramp = runtime_[ch];
            ramp.currentGain += alpha * (ramp.targetGain - ramp.currentGain);
            mixed += song_->channels[ch].samples[position_ + frame] * ramp.currentGain;
        }
        output[frame] = Clamp_Output(mixed * masterGain_);
    }

    position_ += consumed;
    if (position_ >= song_->totalSamples)
    { state_ = Playback_State::Stopped; }

    return consumed;
}
size_t Playback_Engine::Get_Total_Samples() const
{
    return song_ ? song_->totalSamples : 0;
}

double Playback_Engine::Get_Sample_Rate() const
{
    return song_ ? song_->sampleRate : 0.0;
}
