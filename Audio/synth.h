#ifndef SYNTH_H
#define SYNTH_H

#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include <limits>
#include <utility>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include "tinyxml2.h"
#include "parser.h"

using namespace std;
using namespace tinyxml2;

constexpr double DEFAULT_SAMPLE_RATE = 44100.0; // in Hertz (default to 44100 Hz)

struct Note
{
    double startBeat = 0.0; // in beats
    double durationBeats = 0.0; // in beats
    int pitch = 0; // MIDI pitch value (0-127)
    int voice = 0; 

    // Preserved original XML data for reference
    string partID = ""; // Optional: Part ID for the note
    int staff = 1; // Optional: Staff number for the note
};
struct Measure
{
    int measureNumber;
    size_t sourceIndex = 0; // Index of the measure in the score's measures vector
    double startBeat = 0.0; // in beats
    double lengthBeats = 0.0; // in beats
    
    vector<Note> notes;
};
struct Song
{
    double BPM = 120.0; // converted from tempo

    vector<Measure> measures;
};
struct Synthed_Note
{
    double startTime_sec = 0.0; // in seconds
    double duration_sec = 0.0; // in seconds
    double frequency_Hz = 440.0; // in Hertz (default to 440 Hz)

    size_t startSample = 0; // index of the first sample in the note
    size_t durationSample = 0; // number of samples in the note

    // Original MusicXML identity.
    string partID = "";
    int staff = 1;
    int voice = 0;

    // Written measure identity.
    int measureNumber = 0;
    size_t sourceIndex = 0;

};
struct Channel_Key // Identifies a musical channel from the source score.
{
    string partID = "";
    int staff = 1;
    int voice = 0;
};
struct Rendered_Channel // An independently rendered audio channel.
{
    Channel_Key key;

    // Raw synchronized audio; not normalized.
    vector<double> samples;
};
struct Measure_Cue // Location of a performed measure in the song.
{
    size_t performedIndex = 0;

    int measureNumber = 0;
    size_t sourceIndex = 0;

    size_t startSample = 0;
};
struct Rendered_Song // Complete song data handed to the backend.
{
    double BPM = 120.0;
    double sampleRate = DEFAULT_SAMPLE_RATE;

    size_t totalSamples = 0;

    vector<Rendered_Channel> channels;
    vector<Measure_Cue> measures;
};
struct Render_Limits
{
    // Maximum number of notes processed per song.
    size_t maxNotes = 200000;

    // Maximum independent source channels.
    size_t maxChannels = 32;

    // Maximum duration: 30 minutes at 44.1 kHz.
    size_t maxTotalSamples = 44100ULL * 60 * 30;

    // Maximum final channel-audio allocation: 512 MiB.
    uint64_t maxAudioBytes = 512ULL * 1024 * 1024;
};

struct Piano_Partial
{
    // Relative strength of this partial.
    double amplitude = 1.0;

    // Ratio relative to the fundamental frequency.
    double frequencyRatio = 1.0;

    // Two-stage decay parameters.
    double fastDecay_sec = 0.1;
    double slowDecay_sec = 0.5;

    // Contribution of the fast-decaying component.
    double promptWeight = 0.5;

    // Initial phase of this partial.
    double phase = 0.0;
};
struct Piano_Profile
{
    // General harmonic characteristics.
    double harmonicExponent = 1.45;
    double inharmonicity = 0.00002;

    // Hammer characteristics.
    double hammerStrength = 1.5;
    double hammerDecay_sec = 0.06;
    double attack_sec = 0.004;

    // Overall note behavior.
    double fastDecay_sec = 1.0;
    double slowDecay_sec = 1.8;
    double release_sec = 0.18;

    bool usePartialDecay = false; // If true, use independent partial decay instead of common decay
    double promptWeight = 0.2; // Contribution of the fast-decaying component when using partial decay
    double partialDamping = 0.10; // Damping factor for partial decay when using independent partial decay

    // Harmonic shaping controls.
    // A value of zero disables the adjustment.
    double selectiveBoost = 0.0;
    double harmonicCut = 0.0;
    double harmonicCutKneeHz = 1800.0;

    // String characteristics.
    int stringCount = 3;
    double stringDetuneCents = 1.0;

    // Resonance and transient characteristics.
    double resonanceStrength = 0.0;
    double hammerNoiseStrength = 0.0;
    double hammerNoiseDecay_sec = 0.006;

    // When populated, these can define individual
    // partial characteristics rather than relying
    // entirely on harmonic rolloff equations.
    vector<Piano_Partial> partials;
};

enum class Piano_Region
{
    Lower_Middle,
    Transition,
    Upper
};
enum class Piano_Model
{
    Baseline,
    C1toC6,
    C7toC8,
    Automatic
};

// Transfering functions
void XML_Note_to_Note(const XML_Note& xmlNote, Note& note);
void XML_Measure_to_Measure(const XML_Measure& xmlMeasure, Measure& measure);
void XML_Score_to_Song(const XML_Score& xmlScore, Song& song);

double Get_Profile_Blend(int midiPitch);
bool Synthing_Note(const Note& note, double BPM, Synthed_Note& synthNote);
bool Get_C7toC8_Reference_Partials(int midiPitch, vector<Piano_Partial>& partials);

Piano_Region Get_Piano_Region(int midiPitch);
Piano_Profile Get_Piano_Profile_Baseline(double frequency_Hz);
Piano_Profile Get_Piano_Profile_C1toC6(double frequency_Hz);
vector<Synthed_Note> Build_Synthed_Notes(const Song& song);


// Song Creation functions
vector<double> Create_SIN_Wave(const Synthed_Note& synthNote);
vector<double> Create_SIN_Wave(const Synthed_Note& synthNote, const Piano_Profile& profile);
vector<double> Create_C7toC8_Wave(const Synthed_Note& synthNote);

void Blend_Waves(const vector<Synthed_Note>& synthNotes, vector<double>& audioBuffer);
void Blend_Waves(const vector<Synthed_Note>& synthNotes, vector<double>& audioBuffer, Piano_Model model);
void Normalize_Audio(vector<double>& audioBuffer, double targetPeak = 0.95);

bool Mix_Note_Waves(const vector<Synthed_Note>& synthNotes, vector<double>& audioBuffer, size_t totalSamples, Piano_Model model);
bool Render_Song(const Song& song, Rendered_Song& output, Piano_Model model = Piano_Model::Automatic, const Render_Limits& limits = {});

#endif