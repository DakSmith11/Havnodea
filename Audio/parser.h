#ifndef PARSER_H
#define PARSER_H

#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <unordered_set>
#include "tinyxml2.h"

using namespace std;
using namespace tinyxml2;

// Structs representing the data extracted from MusicXML
struct XML_Note
{
    double startBeat = 0.0; // in beats
    double durationBeats = 0.0; // in beats
    
    int pitch = 0; // MIDI pitch value (0-127)
    int voice = 1; 

    string partID = ""; // Optional: Part ID for the note
    int staff = 1; // Optional: Staff number for the note

    bool tieStart = false; // Indicates if the note is the start of a tie
    bool tieStop = false; // Indicates if the note is the end of a tie
};
struct XML_Measure
{
    int measureNumber = 0;
    size_t sourceIndex = 0; // Index of the measure in the score's measures vector
    double startBeat = 0.0; // in beats
    double lengthBeats = 0.0; // in beats

    bool repeatForward = false; // Indicates if the measure has a repeat forward sign
    bool repeatBackward = false; // Indicates if the measure has a repeat backward sign
    int endingNumber = 0; // Indicates the ending number for the measure (0 if not applicable)

    vector<XML_Note> notes;
};
struct XML_Score
{
    double tempo = 120.0; // Stored for Synth

    vector<XML_Measure> measures;
};


// MusicXML processing functions
int StepToSemitone(string stepValue); // Function to convert step value to semitone offset - XH
int Get_Midi_Pitch(XMLElement* pitch); // Function to convert step value, octave, and alter to MIDI pitch value - XH
int Get_Note_Voice(XMLElement* noteElement); // Function to extract the voice number from a note element - XH
double Get_Note_Beats(XMLElement* element, int divisionsValue); // Function to extract the duration of a note in beats - XH
bool Build_Performed_Score(const XML_Score& score, const vector<size_t>& playBackOrder, XML_Score& performedScore); // Function to build the performed score based on repeats and endings - XH
bool Read_Repeat_Flags(XMLElement* measureElement, XML_Measure& measure, int& activeEnding); // Function to read repeat flags from a measure element - XH
void Add_Measure_to_Score(XML_Score& score, const XML_Measure& measure);
void Add_Note_to_Measure(XML_Measure& measure, const XML_Note& note);
void Process_Note(XMLElement* noteElement, XML_Measure& measure, double& currentBeat, double& previousNoteStartBeat, int divisionsValue, const string& partID);
void Process_Backup(XMLElement* backupElement, double& currentBeat, int divisionsValue);
void Process_Forward(XMLElement* forwardElement, double& currentBeat, int divisionsValue);
void Read_Tie_Flags(XMLElement* noteElement, bool& tieStart, bool& tieStop);
void Merge_Ties(XML_Score& score); // Function to merge tied notes in the score - XH
vector<size_t>  Build_Playback_Order(const XML_Score& score); // Function to build the playback order of the score based on repeats and endings - XH
XML_Measure Mxml_Measure_to_Struct(int measureNumber, double startBeat); // Function to convert measure information to struct - XH
XML_Note Mxml_Note_to_Struct(double startBeat, double durationBeats, int pitch, int voice); // Function to convert note information to struct - XH
XML_Measure* Find_Measure(XML_Score& score, int measureNumber);


// MusicXML Parser functions
bool Mxml_Reader(string xmlFile, XML_Score& score);

#endif