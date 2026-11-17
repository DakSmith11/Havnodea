#include "playback.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>

int main()
{
    auto song = std::make_shared<Rendered_Song>();
    song->sampleRate = 44100;
    song->totalSamples = 1000;
    Rendered_Channel a; a.key.partID = "P1"; a.key.staff=1; a.key.voice=1;
    a.samples.assign(1000,0.5);
    Rendered_Channel b; b.key.partID = "P1"; b.key.staff=2; b.key.voice=2;
    b.samples.assign(1000,0.5);
    song->channels = {a,b};
    song->measures = {{0,1,0,0},{1,2,1,500},{2,1,0,750}};
    Playback_Engine engine;
    assert(engine.Load_Song(song));
    assert(engine.Get_State() == Playback_State::Stopped);
    assert(engine.Play());
    float out[128] = {};
    assert(engine.Render_Audio_Block(out,128) == 128);
    assert(std::fabs(out[0] - 0.25f) < 1e-6f);
    assert(engine.Pause());
    assert(engine.Render_Audio_Block(out,128)==0 && out[0]==0.0f);
    assert(engine.Play());
    assert(engine.Seek_To_Measure(1,1) && engine.Get_Position()==750);
    assert(engine.Set_Channel_Enabled(a.key,false));
    assert(engine.Render_Audio_Block(out,128)==128);
    assert(out[127] < 0.25f && out[127] > 0.125f);
    assert(engine.Set_Channel_Gain(b.key,0.3));
    assert(engine.Seek_To_Performed_Measure(1));
    assert(engine.Get_Position()==500);
    assert(engine.Render_Audio_Block(out,128)==128);
    assert(out[0] <= 0.25f);
    assert(engine.Stop() && engine.Get_Position()==0);
    assert(engine.Render_Audio_Block(out,128)==0);
    assert(engine.Play());
    assert(engine.Seek_To_Sample(990));
    assert(engine.Render_Audio_Block(out,128)==10);
    assert(engine.Get_State()==Playback_State::Stopped);
    assert(out[11]==0.0f);
    engine.Unload_Song();
    assert(!engine.Play());
    std::cout << "PASS: playback smoke + seek + filtering + EOF\n";
}
