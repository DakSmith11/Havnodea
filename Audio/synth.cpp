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
#include "synth.h"

using namespace std;
using namespace tinyxml2;

// Transfering functions
void XML_Note_to_Note(const XML_Note& xmlNote, Note& note)
{
    note.startBeat = xmlNote.startBeat;
    note.durationBeats = xmlNote.durationBeats;
    note.pitch = xmlNote.pitch;
    note.voice = xmlNote.voice;

    // Preserve original XML data for reference
    note.partID = xmlNote.partID;
    note.staff = xmlNote.staff;
}
void XML_Measure_to_Measure(const XML_Measure& xmlMeasure, Measure& measure)
{
    measure.measureNumber = xmlMeasure.measureNumber;
    measure.sourceIndex = xmlMeasure.sourceIndex;
    measure.startBeat = xmlMeasure.startBeat;
    measure.lengthBeats = xmlMeasure.lengthBeats;
    
    measure.notes.clear();
    measure.notes.reserve(xmlMeasure.notes.size());

    for (const XML_Note& xmlNote : xmlMeasure.notes)
    {
        Note note;
        XML_Note_to_Note(xmlNote, note);
        measure.notes.push_back(note);
    }
}
void XML_Score_to_Song(const XML_Score& xmlScore, Song& song)
{
    if (xmlScore.tempo <= 0 || !isfinite(xmlScore.tempo)) // Check for invalid tempo value
    {
        cout << "Warning: Invalid tempo value in XML_Score. Using default BPM of 120." << endl;
        cout << "Using default BPM of 120." << endl;

        song.BPM = 120.0; // Default BPM
    }
    else
    {
        song.BPM = xmlScore.tempo;
    }

    song.measures.clear();
    song.measures.reserve(xmlScore.measures.size());

    for (const XML_Measure& xmlMeasure : xmlScore.measures)
    {
        Measure measure;
        XML_Measure_to_Measure(xmlMeasure, measure);
        song.measures.push_back(measure);
    }
}

double Get_Profile_Blend(int midiPitch)
{
    const double startPitch = 84.0; // C6
    const double endPitch = 96.0;   // C7

    const double blend = (static_cast<double>(midiPitch) - startPitch) 
        / (endPitch - startPitch);

    return max(0.0, min(1.0, blend));
}

bool Synthing_Note( const Note& note, double BPM, Synthed_Note& synthNote)
{
    if (BPM <= 0.0 || !isfinite(BPM))
    {
        cout << "Warning: Invalid BPM value. Using default BPM of 120." << endl;
        BPM = 120.0;
    }

    if (!isfinite(note.startBeat) || !isfinite(note.durationBeats) ||
        note.startBeat < 0.0 || note.durationBeats <= 0.0 || note.pitch < 0 ||
        note.pitch > 127)
    {
        cout << "Warning: Invalid note information." << endl;
        return false;
    }

    // Compute using additional precision where available.
    const long double startSeconds = static_cast<long double>(note.startBeat) * 60.0L / BPM;
    const long double durationSeconds = static_cast<long double>(note.durationBeats) * 60.0L / BPM;
    const long double startSamples = startSeconds * DEFAULT_SAMPLE_RATE;
    const long double durationSamples = durationSeconds * DEFAULT_SAMPLE_RATE;

    if (!isfinite(startSamples) || !isfinite(durationSamples) ||
        startSamples < 0.0L || durationSamples < 0.5L)
    { return false; }

    // Match the existing nearest-integer timing policy.
    const long double roundedStart = round(startSamples);
    const long double roundedDuration = round(durationSamples);

    // Ensure conversions fit both llround and size_t.
    const long double integerLimit = static_cast<long double>(numeric_limits<long long>::max());
    const long double sizeLimit = static_cast<long double>(numeric_limits<size_t>::max());

    if (!isfinite(roundedStart) || !isfinite(roundedDuration) ||
        roundedStart >= integerLimit || roundedDuration >= integerLimit ||
        roundedStart >= sizeLimit || roundedDuration >= sizeLimit || roundedDuration < 1.0L)
    { return false; }

    const size_t startIndex = static_cast<size_t>(roundedStart);
    const size_t durationCount = static_cast<size_t>(roundedDuration);

    // Ensure end-of-note arithmetic cannot overflow.
    if (durationCount > numeric_limits<size_t>::max() - startIndex)
    { return false; }

    // Construct a valid result before modifying output.
    Synthed_Note converted;

    converted.startTime_sec = static_cast<double>(startSeconds);
    converted.duration_sec = static_cast<double>(durationSeconds);
    converted.frequency_Hz = 440.0 * pow(2.0, (note.pitch - 69) / 12.0);
    converted.startSample = startIndex;
    converted.durationSample = durationCount;
    converted.partID = note.partID;
    converted.staff = note.staff;
    converted.voice = note.voice;

    synthNote = move(converted);

    return true;
}
bool Get_C7toC8_Reference_Partials(int midiPitch, vector<Piano_Partial>& partials)
{
    partials.clear();

    if (midiPitch == 96) // C7
    {
        const double fundamental = 2093.0045;

        partials =
        {
            {1.000, 2093.0045 / fundamental, 0.095, 0.480, 0.48, -0.20},
            {0.095, 4179.5    / fundamental, 0.070, 0.460, 0.65,  0.80},
            {0.034, 6462.0    / fundamental, 0.055, 0.240, 0.78,  1.40},
            {0.018, 8388.0    / fundamental, 0.045, 0.180, 0.82, -0.70},
            {0.012, 10535.0   / fundamental, 0.040, 0.130, 0.86,  0.60},
            {0.007, 12705.0   / fundamental, 0.035, 0.110, 0.90,  2.20},
            {0.004, 14880.0   / fundamental, 0.030, 0.085, 0.93, -1.50}
        };

        return true;
    }

    if (midiPitch == 108) // C8
    {
        const double fundamental = 4186.009;

        partials =
        {
            {1.000, 4186.009 / fundamental, 0.075, 0.340, 0.52,  0.15},
            {0.075, 8438.0   / fundamental, 0.055, 0.240, 0.72,  1.00},
            {0.055, 12929.0  / fundamental, 0.045, 0.140, 0.85, -0.75},
            {0.014, 16900.0  / fundamental, 0.035, 0.095, 0.90,  1.70},
            {0.006, 21120.0  / fundamental, 0.030, 0.070, 0.92, -1.20}
        };

        return true;
    }

    // Intermediate-note profiles are not yet defined.
    return false;
}
static bool Get_Upper_Register_Partials(int midiPitch, vector<Piano_Partial>& partials)
{
    partials.clear();

    if (midiPitch < 85 || midiPitch > 108)
    { return false; }

    // C#6-B6: use the C7 partial relationships,
    // shifted to each note's fundamental frequency.
    if (midiPitch < 96)
    { return Get_C7toC8_Reference_Partials(96, partials); }

    // Preserve the two approved reference profiles.
    if (midiPitch == 96 || midiPitch == 108)
    { return Get_C7toC8_Reference_Partials(midiPitch, partials); }

    vector<Piano_Partial> c7;
    vector<Piano_Partial> c8;

    if (!Get_C7toC8_Reference_Partials(96, c7) ||
        !Get_C7toC8_Reference_Partials(108, c8))
    { return false; }

    const double blend = (midiPitch - 96.0) / 12.0;

    auto lerp = [blend](double a, double b)
    { return a + (b - a) * blend; };

    // C7 has 7 partials; C8 has 5.
    // Fade the two additional C7 partials toward zero.
    partials.reserve(c7.size());

    for (size_t i = 0; i < c7.size(); ++i)
    {
        const Piano_Partial& a = c7[i];

        Piano_Partial b = a;

        if (i < c8.size())
        { b = c8[i]; }
        else
        { b.amplitude = 0.0; }

        Piano_Partial p;

        p.amplitude = lerp(a.amplitude, b.amplitude);
        p.frequencyRatio = lerp(a.frequencyRatio, b.frequencyRatio);
        p.fastDecay_sec = lerp(a.fastDecay_sec, b.fastDecay_sec);
        p.slowDecay_sec = lerp(a.slowDecay_sec, b.slowDecay_sec);
        p.promptWeight = lerp(a.promptWeight, b.promptWeight);
        p.phase = lerp(a.phase, b.phase);
        partials.push_back(p);
    }

    return true;
}

Piano_Region Get_Piano_Region(int midiPitch)
{
    // C6 is MIDI pitch 84, C7 is MIDI pitch 96

    if (midiPitch <= 84)
    {
        return Piano_Region::Lower_Middle;
    }
    else if (midiPitch < 96)
    {
        return Piano_Region::Transition;
    }
    else
    {
        return Piano_Region::Upper;
    }
}

Piano_Profile Get_Piano_Profile_Baseline(double frequencyHz)
{
    Piano_Profile profile;

    // Reject invalid frequencies before using log2().
    if (!isfinite(frequencyHz) || frequencyHz <= 0.0)
    { return profile; }

    // Recover the MIDI pitch from frequency.
    const double midiPitch = 69.0 + 12.0 * log2(frequencyHz / 440.0);

    // Normalize to the standard piano range A0-C8.
    double pitchPosition = (midiPitch - 21.0) / 87.0;
    pitchPosition = max(0.0, min(1.0, pitchPosition) );

    // Existing harmonic balance.
    profile.harmonicExponent = 1.45 - 0.35 * pitchPosition;

    // Existing string inharmonicity.
    profile.inharmonicity = 0.00002 + 0.0008 * pitchPosition * pitchPosition;

    // Existing hammer characteristics.
    profile.hammerStrength = 1.5 + 1.0 * pitchPosition;
    profile.hammerDecay_sec = 0.06;
    profile.attack_sec = 0.004;

    // Existing common note decay.
    // We will replace this with independent
    // partial decay in the following phase.
    profile.slowDecay_sec = 1.0 + 1.8 * (1.0 - pitchPosition);
    profile.release_sec = 0.18;

    // Existing tuning and string count.
    profile.stringDetuneCents = 0.8 + 0.7 * pitchPosition;

    if (midiPitch < 40.0)
    {
        profile.stringCount = 1;
    }
    else if (midiPitch < 52.0)
    {
        profile.stringCount = 2;
    }
    else
    {
        profile.stringCount = 3;
    }

    // Not enabled in the baseline model.
    profile.resonanceStrength = 0.0;
    profile.hammerNoiseStrength = 0.0;

    return profile;
}
Piano_Profile Get_Piano_Profile_C1toC6(double frequencyHz)
{
    Piano_Profile profile = Get_Piano_Profile_Baseline(frequencyHz);

    if (!isfinite(frequencyHz) || frequencyHz <= 0.0)
    { return profile; }

    const double midiPitch = 69.0 + 12.0 * log2(frequencyHz / 440.0);

    // J4 currently covers the F-series register.
    // C7-C8 will receive their own I3 implementation.
    if (midiPitch > 84.0)
    { return profile; }

    // C1 (24) through C6 (84).
    // Below C1, use the C1 tuning as the nearest anchor.
    const double clampedPitch = max(24.0, min(84.0, midiPitch));
    const int lowerIndex = min( 4, static_cast<int>(floor((clampedPitch - 24.0) / 12.0)) );
    const double fraction = (clampedPitch - (24.0 + 12.0 * lowerIndex)) / 12.0;

    // Interpolate octave anchor values.
    auto interpolate = [&](const double (&values)[6])
    {
        return values[lowerIndex] + (values[lowerIndex + 1] - values[lowerIndex]) * fraction;
    };

    const double slowDecay[6] =
        {1.80, 1.30, 1.10, 1.55, 0.70, 0.48};

    const double fastDecay[6] =
        {0.13, 0.13, 0.13, 0.13, 0.11, 0.09};

    const double prompt[6] =
        {0.24, 0.36, 0.42, 0.30, 0.48, 0.62};

    const double damping[6] =
        {0.08, 0.10, 0.12, 0.10, 0.18, 0.28};

    const double hammerMultiplier[6] =
        {0.55, 0.55, 0.55, 1.00, 1.00, 0.72};

    const double hammerDecay[6] =
        {0.028, 0.028, 0.028, 0.060, 0.060, 0.060};

    const double attack[6] =
        {0.006, 0.006, 0.006, 0.004, 0.004, 0.004};

    const double harmonicCut[6] =
        {0.0, 0.0, 0.0, 0.0, 0.75, 2.0};

    const double exponentAdjustment[6] =
        {0.0, 0.0, 0.0, 0.0, 0.0, 0.30};

    // J2: two-stage decay.
    profile.usePartialDecay = true;

    profile.slowDecay_sec = interpolate(slowDecay);
    profile.fastDecay_sec = interpolate(fastDecay);
    profile.promptWeight = interpolate(prompt);
    profile.partialDamping = interpolate(damping);

    // J3: softer hammer in the low register.
    // C6 also has the reduction selected in J1.
    profile.hammerStrength *= interpolate(hammerMultiplier);

    profile.hammerDecay_sec = interpolate(hammerDecay);
    profile.attack_sec = interpolate(attack);

    // J1: high-frequency shaping for C5-C6.
    profile.harmonicCut = interpolate(harmonicCut);
    profile.harmonicCutKneeHz = 1400.0;

    profile.harmonicExponent += interpolate(exponentAdjustment);

    // J1 low-frequency boost was not selected.
    profile.selectiveBoost = 0.0;

    return profile;
}

vector<Synthed_Note> Build_Synthed_Notes(const Song& song)
{
    vector<Synthed_Note> synthNotes;

    // Count notes so we can reserve sufficient storage.
    size_t noteCount = 0;

    for (const Measure& measure : song.measures)
    {
        noteCount += measure.notes.size();
    }

    synthNotes.reserve(noteCount);

    // Convert each performed note to synthesis timing.
    for (const Measure& measure : song.measures)
    {
        for (const Note& note : measure.notes)
        {
            Synthed_Note synthNote;

            if ( Synthing_Note(note,song.BPM, synthNote) )
            {
                synthNote.measureNumber = measure.measureNumber;
                synthNote.sourceIndex = measure.sourceIndex;
                synthNotes.push_back(synthNote);
            }
        }
    }

    // Keep synthesized notes in playback order.
    sort( synthNotes.begin(),
          synthNotes.end(),
          [](const Synthed_Note& a, const Synthed_Note& b)
        {
            return a.startSample < b.startSample;
        }
    );

    return synthNotes;
}


// Song creation
static constexpr double C7toC8_Release_sec = 0.18; // Release time for C7 and C8 notes
static Piano_Profile Select_Piano_Profile(double frequencyHz, Piano_Model model)
{
    if (model == Piano_Model::C1toC6)
    { return Get_Piano_Profile_C1toC6(frequencyHz); }

    return Get_Piano_Profile_Baseline(frequencyHz);
}
static bool Calculate_Mix_Length(const vector<Synthed_Note>& synthNotes, Piano_Model model, size_t& totalSamples)
{
    totalSamples = 0;

    for (const Synthed_Note& note : synthNotes)
    {
        if (!isfinite(note.frequency_Hz) || note.frequency_Hz <= 0.0 ||
            note.frequency_Hz >= DEFAULT_SAMPLE_RATE / 2.0 || note.durationSample == 0)
        { return false; }

  
        double release_sec = 0.0;

        if (model == Piano_Model::C7toC8 || model == Piano_Model::Automatic)
        {
            // Both approved models currently use a
            // 0.18-second release, including transitions.
            release_sec = C7toC8_Release_sec;
        }
        else
        {
            const Piano_Profile profile = Select_Piano_Profile(note.frequency_Hz, model);
            release_sec = profile.release_sec;
        }

        if (!isfinite(release_sec) || release_sec <= 0.0)
        { return false; }

        const double releaseDouble = ceil(DEFAULT_SAMPLE_RATE * release_sec);

        // Verify the value before converting to size_t.
        if (!isfinite(releaseDouble) || releaseDouble < 0.0 || releaseDouble >= static_cast<double> (numeric_limits<size_t>::max()) )
        { return false; }

        const size_t releaseSamples = static_cast<size_t>(releaseDouble);

        if (note.durationSample > numeric_limits<size_t>::max() - releaseSamples)
        { return false; }

        const size_t noteLength = note.durationSample + releaseSamples;

        if (note.startSample > numeric_limits<size_t>::max() - noteLength)
        { return false; }

        const size_t noteEnd = note.startSample + noteLength;

        totalSamples = max(totalSamples, noteEnd);
    }

    return true;
}

vector<double> Create_SIN_Wave(const Synthed_Note& synthNote, const Piano_Profile& profile)
{
    vector<double> wave;

    const double PI = acos(-1.0);
    const double strikePoint = 0.125; // Strike point for piano sound

    // Validate input parameters.
    if (!isfinite(DEFAULT_SAMPLE_RATE) ||
        DEFAULT_SAMPLE_RATE <= 0 ||
        !isfinite(synthNote.frequency_Hz) ||
        synthNote.frequency_Hz <= 0 ||
        synthNote.frequency_Hz >= DEFAULT_SAMPLE_RATE / 2.0 ||
        synthNote.durationSample == 0)
    {
        return wave;
    }

    // Validate piano profile parameters.
    if (!isfinite(profile.attack_sec) || profile.attack_sec <= 0.0 ||
    !isfinite(profile.release_sec) || profile.release_sec <= 0.0 ||
    !isfinite(profile.slowDecay_sec) || profile.slowDecay_sec <= 0.0 ||
    !isfinite(profile.hammerDecay_sec) || profile.hammerDecay_sec <= 0.0 ||
    !isfinite(profile.harmonicExponent) || profile.harmonicExponent <= 0.0 ||
    !isfinite(profile.inharmonicity) || profile.inharmonicity < 0.0 ||
    !isfinite(profile.hammerStrength) || profile.hammerStrength < 0.0 ||
    !isfinite(profile.stringDetuneCents) || profile.stringDetuneCents < 0.0 ||
    profile.stringCount < 1 || profile.stringCount > 3 || 
    !isfinite(profile.selectiveBoost) || profile.selectiveBoost < 0.0 ||
    !isfinite(profile.harmonicCut) || profile.harmonicCut < 0.0||
    !isfinite(profile.harmonicCutKneeHz) || profile.harmonicCutKneeHz <= 0.0)
    {
        cout << "Error: Invalid piano profile parameters." << endl;
        return {};
    }

    // Validate partial decay parameters if enabled.
    if (profile.usePartialDecay)
    {
        if (!isfinite(profile.fastDecay_sec) || profile.fastDecay_sec <= 0.0 ||
        !isfinite(profile.promptWeight) || profile.promptWeight < 0.0 ||
        profile.promptWeight > 1.0 || !isfinite(profile.partialDamping) ||
        profile.partialDamping < 0.0)
        {
            cout << "Error: Invalid two-stage decay settings." << endl;
            return {};
        }
    }


    // Piano sound settings.
    const double amplitude = 0.25;
    const double attack_sec = profile.attack_sec;
    const double release_sec = profile.release_sec;

    // Piano hammer attack settings.
    const double hammerAttackDecay_sec = profile.hammerDecay_sec;

    // Higher notes generally have a stronger, brighter initial attack.
    const double hammerStrength = profile.hammerStrength;
    const double twoPi = 2.0 * 3.14159265358979323846;

    // Higher notes generally have a brighter harmonic balance.
    const double harmonicExponent = profile.harmonicExponent;

    // Higher notes also receive a shorter natural decay.
    const double decay_sec = profile.slowDecay_sec;

    // Approximate piano-string inharmonicity.
    const double inharmonicity = profile.inharmonicity;

    // Simulate the number of strings used by a piano key.
    const size_t stringCount = static_cast<size_t>( max(1, min(3, profile.stringCount)) );

    double stringOffsetsCents[3] = {0.0, 0.0, 0.0};

    const double stringDetuneCents = profile.stringDetuneCents;

    if (stringCount == 2)
    {
        stringOffsetsCents[0] = -0.5 * stringDetuneCents;
        stringOffsetsCents[1] = 0.5 * stringDetuneCents;
    }
    else if (stringCount == 3)
    {
        stringOffsetsCents[0] = -stringDetuneCents;
        stringOffsetsCents[1] = 0.0;
        stringOffsetsCents[2] = stringDetuneCents;
    }
    
    // Calculate each string's slightly different fundamental frequency.
    double stringFrequencies[3] = {};

    for (size_t s = 0; s < stringCount; ++s)
    {
        stringFrequencies[s] = synthNote.frequency_Hz * pow(2.0, stringOffsetsCents[s] / 1200.0);
    }

    // Determine the number of harmonics based on the note's frequency.
    const double targetMaxHarmonicHz = 3500.0;
    const size_t maxHarmonicCount = 64;
    const double requestedHarmonics = targetMaxHarmonicHz / synthNote.frequency_Hz;

    const size_t harmonicCount = static_cast<size_t>( max(8.0, min(static_cast<double>(maxHarmonicCount), requestedHarmonics)));

    // Calculate the relative strength of each harmonic.
    vector<double> harmonics(harmonicCount);

    for (size_t h = 0; h < harmonicCount; ++h)
    {
        const double harmonicNumber = static_cast<double>(h + 1);
        const double strikeFactor = 0.2 + 0.8 * fabs( sin(PI * harmonicNumber * strikePoint) );

        // Original harmonic weighting.
        double weight = (1.0 / pow(harmonicNumber, harmonicExponent)) * strikeFactor;

        // Optional selective partial boost.
        // Disabled for J4, but available for later tests.
        const double partialFrequency = harmonicNumber * synthNote.frequency_Hz;
        const double center = synthNote.frequency_Hz < 55.0 ? 10.0 : synthNote.frequency_Hz < 110.0 ? 7.0 : 4.5;
        const double width = synthNote.frequency_Hz < 55.0 ? 6.0 : synthNote.frequency_Hz < 110.0 ? 4.0 : 2.6;
        const double z = (harmonicNumber - center) / width;
        weight *= 1.0 + profile.selectiveBoost * exp(-0.5 * z * z);

        // Gradual high-frequency harmonic suppression.
        const double over = max( 0.0,
            (partialFrequency - profile.harmonicCutKneeHz) / 1400.0 );

        weight /= 1.0 + profile.harmonicCut * over * over;
        harmonics[h] = weight;
    }


    const size_t releaseSamples = static_cast<size_t>(ceil(DEFAULT_SAMPLE_RATE * release_sec));

    if (releaseSamples > numeric_limits<size_t>::max() - synthNote.durationSample)
    {
        return wave;
    }

    const size_t totalSamples = synthNote.durationSample + releaseSamples;
    wave.reserve(totalSamples);

    // Piano amplitude envelope.
    auto Get_Note_Envelope = [&](double time_sec)
    {
        const double attack = 1.0 - exp(-time_sec / attack_sec);

        if (profile.usePartialDecay)
        { return attack; }

        // Preserve the original envelope for baseline notes.
        const double decay = exp(-time_sec / decay_sec);
        return attack * decay;
    };

    const double noteDuration_sec = static_cast<double>(synthNote.durationSample) / DEFAULT_SAMPLE_RATE;
    const double releaseStartLevel = Get_Note_Envelope(noteDuration_sec);

    // Generate the waveform, including its release tail.
    for (size_t i = 0; i < totalSamples; ++i)
    {
        const double time_sec = static_cast<double>(i) / DEFAULT_SAMPLE_RATE;
        double envelope = 0.0;

        if (i < synthNote.durationSample)
        {
            envelope = Get_Note_Envelope(time_sec);
        }
        else
        {
            const double releaseTime = time_sec - noteDuration_sec;
            envelope = releaseStartLevel * exp(-5.0 * releaseTime / release_sec);
        }

        double sample = 0.0;
        double activeHarmonicWeightTotal = 0.0;

        // Combine the harmonics produced by each simulated piano string.
        for (size_t h = 0; h < harmonicCount; ++h)
        {
            const double harmonicNumber = static_cast<double>(h + 1);

            double partialSum = 0.0;
            size_t activeStringCount = 0;

            // Generate this harmonic for each string.
            for (size_t s = 0; s < stringCount; ++s)
            {
                const double stringFrequency = stringFrequencies[s];

                // Calculate the slightly inharmonic frequency.
                const double harmonicFrequency = harmonicNumber * stringFrequency * sqrt((1.0 + inharmonicity * harmonicNumber * harmonicNumber) / (1.0 + inharmonicity));

                // Avoid frequencies above the Nyquist limit.
                if (harmonicFrequency >= DEFAULT_SAMPLE_RATE / 2.0)
                {
                    continue;
                }

                partialSum += sin(twoPi * harmonicFrequency * time_sec);
                ++activeStringCount;
            }

            if (activeStringCount == 0)
            {
                continue;
            }

            // Determine this harmonic's position in the harmonic spectrum.
            const double harmonicPosition = (harmonicNumber - 1.0) / 7.0;

            // Higher harmonics receive a stronger initial hammer attack.
            const double hammerBrightness = 1.0 + hammerStrength * harmonicPosition * exp(-time_sec / hammerAttackDecay_sec);

            // Apply the hammer brightness to the harmonic's strength.
            const double effectiveHarmonicWeight = harmonics[h] * hammerBrightness;

            // Normalize using original harmonic weights.
            activeHarmonicWeightTotal += harmonics[h];

            // Preserve the existing natural harmonic decay.

            double harmonicDecay = 0.0;

            if (profile.usePartialDecay)
            {
                // Higher harmonics decay more quickly.
                const double harmonicOffset = harmonicNumber - 1.0;
                const double dampingFactor = 1.0 + profile.partialDamping * harmonicOffset;
                const double fastTau = profile.fastDecay_sec / dampingFactor;
                const double slowTau = profile.slowDecay_sec / dampingFactor;

                // Initial attack component.
                const double fastComponent = profile.promptWeight * exp(-time_sec / fastTau);

                // Sustained string component.
                const double slowComponent = (1.0 - profile.promptWeight) * exp(-time_sec / slowTau);

                harmonicDecay = fastComponent + slowComponent;
            }
            else
            {
                // Preserve the original harmonic decay.
                harmonicDecay = exp(-time_sec * (0.7 + 0.45 * harmonicNumber));
            }

            const double harmonicAmplitude = effectiveHarmonicWeight * harmonicDecay;

            // Average the string contributions to maintain consistent volume.
            sample += harmonicAmplitude * (partialSum / static_cast<double>(activeStringCount));
        }

        if (activeHarmonicWeightTotal > 0.0)
        {
            sample /= activeHarmonicWeightTotal;
        }

        wave.push_back(amplitude * envelope * sample);
    }

    return wave;
}
vector<double> Create_SIN_Wave(const Synthed_Note& synthNote)
{
    // Preserve the original input validation.
    if (!isfinite(synthNote.frequency_Hz) ||
        synthNote.frequency_Hz <= 0.0)
    {
        return {};
    }

    const Piano_Profile profile =
        Get_Piano_Profile_Baseline(
            synthNote.frequency_Hz
        );

    return Create_SIN_Wave(
        synthNote,
        profile
    );
}
vector<double> Create_C7toC8_Wave(const Synthed_Note& synthNote)
{
    vector<double> wave;

    const double sampleRate = DEFAULT_SAMPLE_RATE;
    const double twoPi = 2.0 * acos(-1.0);
    const double nyquist = sampleRate / 2.0;

    // Initial waveform settings.
    const double amplitude = 0.25;
    const double attack_sec = 0.005;
    const double release_sec = C7toC8_Release_sec;

    // Validate note information.
    if (!isfinite(sampleRate) || sampleRate <= 0.0 ||
        !isfinite(synthNote.frequency_Hz) || synthNote.frequency_Hz <= 0.0 ||
        synthNote.frequency_Hz >= nyquist || synthNote.durationSample == 0)
    { return wave; }

    // Determine the MIDI pitch from the frequency.
    const double midiPitch = 69.0 + 12.0 * log2(synthNote.frequency_Hz / 440.0);
    
    if (!isfinite(midiPitch) || midiPitch < 0.0 || midiPitch > 127.0)
    { return {}; }
    
    const int roundedPitch = static_cast<int>(lround(midiPitch));

    // Reference data for C7 and C8.
    // Reject unsupported or detuned pitches.
    if (fabs(midiPitch - roundedPitch) > 0.01)
    { return wave; }

    vector<Piano_Partial> partials;

    if (!Get_Upper_Register_Partials(roundedPitch, partials))
    { return wave; }

    const double upperBlend = max(0.0, min(1.0, (roundedPitch - 96.0) / 12.0));
    const double hammerNoiseStrength = 0.025 + (0.015 - 0.025) * upperBlend;
    const double hammerNoiseDecay_sec = 0.012 + (0.008 - 0.012) * upperBlend;
    const double hammerNoiseAttack_sec = 0.0015;
    const double lowCutoffHz = 1200.0;
    const double highCutoffHz = 6500.0;
    const double lowAlpha = exp(-twoPi * lowCutoffHz / sampleRate);
    const double highAlpha = exp(-twoPi * highCutoffHz / sampleRate);

    double lowFiltered = 0.0;
    double highFiltered = 0.0;

    uint32_t noiseState = 0x6A09E667u + static_cast<uint32_t>(roundedPitch);

    // Validate all individual partial parameters.
    double totalAmplitude = 0.0;

    for (const Piano_Partial& partial : partials)
    {
        if (!isfinite(partial.amplitude) || partial.amplitude < 0.0 ||
            !isfinite(partial.frequencyRatio) || partial.frequencyRatio <= 0.0 ||
            !isfinite(partial.fastDecay_sec) || partial.fastDecay_sec <= 0.0 ||
            !isfinite(partial.slowDecay_sec) || partial.slowDecay_sec <= 0.0 ||
            !isfinite(partial.promptWeight) || partial.promptWeight < 0.0 ||
            partial.promptWeight > 1.0 || !isfinite(partial.phase))
        { return {}; }

        const double partialFrequency = synthNote.frequency_Hz * partial.frequencyRatio;

        if (isfinite(partialFrequency) && partialFrequency < nyquist)
        {
            totalAmplitude += partial.amplitude;
        }
    }

    if (!isfinite(totalAmplitude) || totalAmplitude <= 0.0)
    { return {}; }

    // Calculate the release-tail length safely.
    const double releaseDouble = ceil(release_sec * sampleRate);

    if (!isfinite(releaseDouble) || releaseDouble < 0.0 ||
        releaseDouble >= static_cast<double>(numeric_limits<size_t>::max()))
    { return {}; }

    const size_t releaseSamples = static_cast<size_t>(releaseDouble);

    if (synthNote.durationSample > numeric_limits<size_t>::max() - releaseSamples)
    { return {}; }

    const size_t totalSamples = synthNote.durationSample + releaseSamples;
    wave.reserve(totalSamples);
    const double noteDuration_sec = static_cast<double>(synthNote.durationSample) / sampleRate;

    // Generate the held note and release tail.
    for (size_t i = 0; i < totalSamples; ++i)
    {
        const double time_sec = static_cast<double>(i) / sampleRate;

        // Stop natural decay from advancing beyond
        // note-off; the release envelope takes over.
        const double decayTime = min(time_sec, noteDuration_sec);

        // Smooth hammer attack.
        const double attack = 1.0 - exp(-time_sec / attack_sec);

        double release = 1.0;

        if (i >= synthNote.durationSample)
        {
            const double releaseTime = time_sec - noteDuration_sec;
            release = exp(-5.0 * releaseTime / release_sec);
        }

        double sample = 0.0;

        for (const Piano_Partial& partial : partials)
        {
            const double frequency = synthNote.frequency_Hz * partial.frequencyRatio;

            // Never generate a partial above Nyquist.
            if (!isfinite(frequency) || frequency >= nyquist)
            { continue; }

            // Independently controlled prompt decay.
            const double fastComponent = partial.promptWeight * exp(-decayTime / partial.fastDecay_sec);

            // Independently controlled aftersound.
            const double slowComponent = (1.0 - partial.promptWeight) * exp(-decayTime / partial.slowDecay_sec);
            const double partialEnvelope = fastComponent + slowComponent;
            const double phase = twoPi * frequency * time_sec + partial.phase;

            sample += partial.amplitude * partialEnvelope * sin(phase);
        }

        // Normalize using the initial partial weights,
        // not time-varying decay values.
        sample /= totalAmplitude;

               // Generate deterministic pseudorandom noise.
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;

        const double whiteNoise = 2.0 * (static_cast<double>(noiseState) / 4294967295.0) - 1.0;

        // Low-pass filtering at two cutoff frequencies.
        lowFiltered = lowAlpha * lowFiltered + (1.0 - lowAlpha) * whiteNoise;

        highFiltered = highAlpha * highFiltered + (1.0 - highAlpha) * whiteNoise;

        // Subtract low-frequency content to approximate
        // a band-limited hammer-noise signal.
        const double bandNoise = highFiltered - lowFiltered;

        // A short, smooth hammer-strike envelope.
        const double hammerAttack = 1.0 - exp(-time_sec / hammerNoiseAttack_sec);
        const double hammerDecay = exp(-time_sec / hammerNoiseDecay_sec);
        const double hammerEnvelope = hammerAttack * hammerDecay;
        const double hammerNoise = hammerNoiseStrength * hammerEnvelope * bandNoise;

        // Preserve the existing pitched partial sound.
        // Apply note release to both sound components.
        const double outputSample = amplitude * release * (attack * sample + hammerNoise);

        wave.push_back(outputSample);
    }

    return wave;
}
static vector<double> Create_Automatic_Wave(const Synthed_Note& synthNote)
{
    if (!isfinite(synthNote.frequency_Hz) ||
        synthNote.frequency_Hz <= 0.0)
    { return {}; }

    const double midiPitch = 69.0 + 12.0 * log2(synthNote.frequency_Hz / 440.0);

    if (!isfinite(midiPitch) || midiPitch < 0.0 || midiPitch > 127.0)
    { return {}; }

    // C6 and below: approved J4 characteristics.
    if (midiPitch <= 84.0)
    {
        const Piano_Profile profile = Get_Piano_Profile_C1toC6(synthNote.frequency_Hz);
        return Create_SIN_Wave(synthNote, profile);
    }

    // C7-C8: interpolated upper-register model.
    if (midiPitch >= 96.0 && midiPitch <= 108.0)
    { return Create_C7toC8_Wave(synthNote); }

    // C#6-B6: transition between the C6 J4
    // characteristics and the upper-register model.
    if (midiPitch > 84.0 && midiPitch < 96.0)
    {
        const double c6Frequency = 440.0 * pow(2.0, (84 - 69) / 12.0);
        const Piano_Profile c6Profile = Get_Piano_Profile_C1toC6(c6Frequency);
        const vector<double> lowerWave = Create_SIN_Wave(synthNote, c6Profile);
        const vector<double> upperWave = Create_C7toC8_Wave(synthNote);

        if (lowerWave.empty() || upperWave.empty() || lowerWave.size() != upperWave.size())
        { return {}; }

        const int roundedPitch = static_cast<int>(lround(midiPitch));
        const double blend = Get_Profile_Blend(roundedPitch);

        vector<double> result(lowerWave.size());

        for (size_t i = 0; i < result.size(); ++i)
        { result[i] = (1.0 - blend) * lowerWave[i] + blend * upperWave[i]; }

        return result;
    }

    // Outside the supported C1-C8 prototype range,
    // retain the original baseline as a fallback.
    return Create_SIN_Wave(synthNote);
}

void Blend_Waves(const vector<Synthed_Note>& synthNotes, vector<double>& audioBuffer, Piano_Model model)
{
    size_t totalSamples = 0;

    if (!Calculate_Mix_Length(synthNotes, model, totalSamples))
    {
        cout << "Error: Could not calculate mix length." << endl;

        audioBuffer.clear();
        return;
    }

    if (!Mix_Note_Waves( synthNotes, audioBuffer, totalSamples, model))
    {
        audioBuffer.clear();
        return;
    }

    // Normalize only the completed full-song mix.
    Normalize_Audio(audioBuffer);
}
void Blend_Waves(const vector<Synthed_Note>& synthNotes, vector<double>& audioBuffer)
{
    // Preserve default behavior.
    Blend_Waves(synthNotes, audioBuffer, Piano_Model::Baseline);
}
void Normalize_Audio(vector<double>& audioBuffer, double targetPeak)
{
    // Reject invalid normalization targets.
    if (!isfinite(targetPeak) || targetPeak <= 0.0 || targetPeak > 1.0)
    {
        cout << "Warning: Invalid audio normalization target." << endl;
        return;
    }

    // Determine the maximum absolute sample amplitude.
    double peakAmplitude = 0.0;

    for (double sample : audioBuffer)
    { peakAmplitude = max( peakAmplitude, abs(sample) ); }

    // Reduce the amplitude only when the signal
    // exceeds the selected peak limit.
    if (peakAmplitude > targetPeak)
    {
        const double scale = targetPeak / peakAmplitude;

        for (double& sample : audioBuffer)
        { sample *= scale; }
    }
}

bool Mix_Note_Waves(const vector<Synthed_Note>& synthNotes, vector<double>& audioBuffer, size_t totalSamples, Piano_Model model)
{
    size_t requiredSamples = 0;

    // Verify the requested output buffer is long enough.
    if (!Calculate_Mix_Length( synthNotes, model, requiredSamples) || totalSamples < requiredSamples)
    {
        cout << "Error: Invalid note timing or insufficient mix length." << endl;

        audioBuffer.clear();
        return false;
    }

    // Initialize the complete output with silence.
    audioBuffer.assign(totalSamples, 0.0);

    // Generate and mix one note at a time.
    for (const Synthed_Note& synthNote : synthNotes)
    {
        vector<double> wave;

        if (model == Piano_Model::Automatic)
        { wave = Create_Automatic_Wave(synthNote); }
        else if (model == Piano_Model::C7toC8)
        { wave = Create_C7toC8_Wave(synthNote); }
        else
        {
            const Piano_Profile profile = Select_Piano_Profile(synthNote.frequency_Hz, model);
            wave = Create_SIN_Wave(synthNote, profile);
        }

        // Validate the generated waveform and its position.
        if (wave.empty() || synthNote.startSample > audioBuffer.size() ||
            wave.size() > audioBuffer.size() - synthNote.startSample)
        {
            cout << "Error: Failed to render note in mix." << endl;

            audioBuffer.clear();
            return false;
        }

        // Add the note at its absolute sample position.
        for (size_t i = 0; i < wave.size(); ++i)
        { audioBuffer[synthNote.startSample + i] += wave[i]; }
    }

    return true;
}
bool Render_Song(const Song& song, Rendered_Song& output, Piano_Model model, const Render_Limits& limits)
{
    // Generate synchronized audio channels and measure cues.
    // Returns false if rendering cannot be completed.
    
    // Work in a temporary result so failed rendering never exposes partially generated audio.
    Rendered_Song result;
    result.BPM = song.BPM;

    if (!isfinite(song.BPM) || song.BPM <= 0.0)
    { return false; }

    // Reject excessive note counts before allocating
    // the synthesized-note collection.
    size_t totalNotes = 0;

    for (const Measure& measure : song.measures)
    {
        if (totalNotes > limits.maxNotes || measure.notes.size() > limits.maxNotes - totalNotes)
        { return false; }

        totalNotes += measure.notes.size();
    }

    // Validate all notes before rendering.
    // Prevent malformed notes from being silently skipped.
    const long double sampleLimit = static_cast<long double>(numeric_limits<long long>::max()) - 1.0L;

    for (const Measure& measure : song.measures)
    {
        for (const Note& note : measure.notes)
        {
            if (!isfinite(note.startBeat) || !isfinite(note.durationBeats) ||
                note.startBeat < 0.0 || note.durationBeats <= 0.0 ||
                note.pitch < 0 || note.pitch > 127)
            { return false; }

            // Check sample-index conversion limits.
            const long double startSamples = static_cast<long double>(note.startBeat) * 60.0L / song.BPM * DEFAULT_SAMPLE_RATE;
            const long double durationSamples = static_cast<long double>(note.durationBeats) * 60.0L / song.BPM * DEFAULT_SAMPLE_RATE;

            if (!isfinite(startSamples) || !isfinite(durationSamples) ||
                startSamples < 0.0L || durationSamples < 0.5L ||
                startSamples >= sampleLimit || durationSamples >= sampleLimit)
            { return false; }
        }
    }

    const auto synthNotes = Build_Synthed_Notes(song);

    // Every validated note must be successfully converted.
    // A failed conversion must not silently remove music.
    if (synthNotes.size() != totalNotes)
    { return false; }

    // Convert an absolute beat position to a sample
    // position, checking the numeric range first.
    auto beatToSample = [&](double beat, size_t& sample)
    {
        if (!isfinite(beat) || beat < 0.0)
        { return false; }

        const long double value = round(static_cast<long double>(beat) * 60.0L / song.BPM * DEFAULT_SAMPLE_RATE);

        if (!isfinite(value) || value < 0.0L || value >= static_cast<long double>(numeric_limits<size_t>::max()))
        { return false; }

        sample = static_cast<size_t>(value);
        return true;
    };

    // Build the measure navigation table, including
    // repeated occurrences of written measures.
    for (const Measure& measure : song.measures)
    {
        if (!isfinite(measure.lengthBeats) || measure.lengthBeats < 0.0)
        { return false; }

        Measure_Cue cue;
        cue.performedIndex = result.measures.size();
        cue.measureNumber = measure.measureNumber;
        cue.sourceIndex = measure.sourceIndex;

        size_t measureEnd = 0;

        if (!beatToSample(measure.startBeat, cue.startSample) ||
            !beatToSample(measure.startBeat + measure.lengthBeats, measureEnd))
        { return false; }

        result.totalSamples = max(result.totalSamples, measureEnd);
        result.measures.push_back(cue);
    }

    // Every waveform currently has a 0.18-second
    // release, regardless of the selected model.
    const size_t releaseSamples = static_cast<size_t>( ceil(0.18 * DEFAULT_SAMPLE_RATE) );

    // Group notes by their source part, staff and voice.
    vector<vector<Synthed_Note>> groupedNotes;

    for (const Synthed_Note& note : synthNotes)
    {
        // Include each note's full release tail.
        const size_t maxSize = numeric_limits<size_t>::max();

        if (note.durationSample > maxSize - releaseSamples)
        { return false; }

        const size_t noteLength = note.durationSample + releaseSamples;

        if (note.startSample > maxSize - noteLength)
        { return false; }

        result.totalSamples = max(result.totalSamples, note.startSample + noteLength);
        size_t channelIndex = result.channels.size();

        for (size_t i = 0; i < result.channels.size(); ++i)
        {
            const Channel_Key& key = result.channels[i].key;

            if (key.partID == note.partID && key.staff == note.staff &&
                key.voice == note.voice)
            {
                channelIndex = i;
                break;
            }
        }

        if (channelIndex == result.channels.size())
        {
            if (result.channels.size() >= limits.maxChannels)
            { return false; }

            Rendered_Channel channel;
            channel.key.partID = note.partID;
            channel.key.staff = note.staff;
            channel.key.voice = note.voice;

            result.channels.push_back(std::move(channel));
            groupedNotes.emplace_back();
        }

        groupedNotes[channelIndex].push_back(note);
    }

    // Validate the final synchronized audio size before
    // allocating the individual channel sample buffers.
    if (result.totalSamples > limits.maxTotalSamples ||
    result.channels.size() > limits.maxChannels)
    { return false; }

    if (!result.channels.empty() && result.totalSamples > 0)
    {
        // Division first prevents multiplication overflow.
        if (result.totalSamples > limits.maxAudioBytes / sizeof(double))
        { return false; }

        const uint64_t bytesPerChannel = static_cast<uint64_t>(result.totalSamples) * sizeof(double);

        if (result.channels.size() > limits.maxAudioBytes / bytesPerChannel)
        { return false; }
    }

    // Render each channel against the same timeline.
    // No channel-specific normalization is applied.
    for (size_t i = 0; i < result.channels.size(); ++i)
    {
        if ( !Mix_Note_Waves(groupedNotes[i], result.channels[i].samples,
                result.totalSamples, model) )
        { return false; }
    }

    output = std::move(result);
    return true;
}
