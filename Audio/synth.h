#ifndef SYNTH_H
#define SYNTH_H

#include <iostream>
#include <string>
#include <vector>
#include "tinyxml2.h"
#include "parser.h"

using namespace std;
using namespace tinyxml2;

struct Song
{
    double BPM; // converted from tempo
    vector<Measure> scores;
};

struct Measure
{
    int measureNumber;
    double startBeat; // in beats
    vector<Note> notes;
};

struct Note
{
    double startBeat; // in beats
    double durationBeats; // in beats
    int pitch; // MIDI pitch value (0-127)
    int voice; 
};

// Transfering functions
void XML_Note_to_Note(const XML_Note& xmlNote, Note& note);
void XML_Measure_to_Measure(const XML_Measure& xmlMeasure, Measure& measure);
void XML_Score_to_Song(const XML_Score& xmlScore, Song& song);


#endif