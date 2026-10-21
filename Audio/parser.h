#ifndef PARSER_H
#define PARSER_H

#include <iostream>
#include <string>
#include <vector>
#include "tinyxml2.h"

using namespace std;
using namespace tinyxml2;

// Structs representing the data extracted from MusicXML
struct XML_Note
{
    double startBeat; // in beats
    double durationBeats; // in beats
    int pitch; // MIDI pitch value (0-127)
    int voice; 
};
struct XML_Measure
{
    int measureNumber;
    double startBeat; // in beats

    vector<XML_Note> notes;
};
struct XML_Score
{
    double tempo; // Stored for Synth

    vector<XML_Measure> measures;
};


// MusicXML processing functions
int StepToSemitone(string stepValue); // Function to convert step value to semitone offset - XH
int Get_Midi_Pitch(XMLElement* pitch); // Function to convert step value, octave, and alter to MIDI pitch value - XH
int Get_Note_Voice(XMLElement* noteElement); // Function to extract the voice number from a note element - XH
double Get_Note_Beats(XMLElement* element, int divisionsValue); // Function to extract the duration of a note in beats - XH
void Add_Measure_to_Score(XML_Score& score, const XML_Measure& measure);
void Add_Note_to_Measure(XML_Measure& measure, const XML_Note& note);
void Process_Note(XMLElement* noteElement, XML_Measure& measure, double& currentBeat, double& previousNoteStartBeat, int divisionsValue);
void Process_Backup(XMLElement* backupElement, double& currentBeat, int divisionsValue);
void Process_Forward(XMLElement* forwardElement, double& currentBeat, int divisionsValue);
XML_Measure Mxml_Measure_to_Struct(int measureNumber, double startBeat); // Function to convert measure information to struct - XH
XML_Note Mxml_Note_to_Struct(double startBeat, double durationBeats, int pitch, int voice); // Function to convert note information to struct - XH
XML_Measure* Find_Measure(XML_Score& score, int measureNumber);

// MusicXML Parser function
void Mxml_Reader(string xmlFile, XML_Score& score);

#endif