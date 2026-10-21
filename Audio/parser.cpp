#include <iostream>
#include <string>
#include "parser.h"
#include "tinyxml2.h"

using namespace std;
using namespace tinyxml2;

// MusicXML processing functions
int StepToSemitone(string stepValue) // Function to convert step value to semitone offset - XH
{
    if (stepValue == "C") 
        { return 0; }
    else if (stepValue == "D") 
        { return 2; } 
    else if (stepValue == "E")
        { return 4; }
    else if (stepValue == "F")
        { return 5; }
    else if (stepValue == "G") 
        { return 7; }
    else if (stepValue == "A") 
        { return 9; }
    else if (stepValue == "B") 
        { return 11; }

    return -1;
}
int Get_Midi_Pitch(XMLElement* pitch)
{
    if (pitch == nullptr)
    {
        return 0;
    }

    XMLElement* step = pitch->FirstChildElement("step");

    XMLElement* octave = pitch->FirstChildElement("octave");

    XMLElement* alter = pitch->FirstChildElement("alter");

    string stepValue =
        step != nullptr
        ? step->GetText()
        : "C";

    int octaveValue =
        octave != nullptr
        ? octave->IntText(4)
        : 4;

    int alterValue =
        alter != nullptr
        ? alter->IntText(0)
        : 0;

    int semitone = StepToSemitone(stepValue);

    return (octaveValue + 1) * 12 + semitone + alterValue;
}
int Get_Note_Voice(XMLElement* noteElement) // Function to extract the voice number from a note element - XH
{
    if (noteElement == nullptr)
    {
        return 1;
    }

    XMLElement* voice =
        noteElement->FirstChildElement("voice");

    if (voice == nullptr)
    {
        return 1;
    }

    return voice->IntText(1);
}
double Get_Note_Beats(XMLElement* element, int divisionsValue) // Function to extract the duration of a note in beats - XH
{
    if (element == nullptr)
    {
        return 0;
    }

    XMLElement* duration = element->FirstChildElement("duration");

    if (duration == nullptr)
    {
        return 0;
    }

    int durationValue = duration->IntText(0);

    return static_cast<double>(durationValue) / divisionsValue;
}
void Add_Measure_to_Score(XML_Score& score, const XML_Measure& measure)
{
    XML_Measure* existingMeasure =
        Find_Measure(score, measure.measureNumber);

    if (existingMeasure != nullptr)
    {
        // Measure already exists.
        // Add the new measure's notes to it.
        for (const XML_Note& note : measure.notes)
        {
            Add_Note_to_Measure(*existingMeasure, note);
        }
    }
    else
    {
        // Measure doesn't exist yet.
        score.measures.push_back(measure);
    }
}
void Add_Note_to_Measure(XML_Measure& measure, const XML_Note& note) // Function to add a note to a measure - XH
{
    measure.notes.push_back(note);
}
void Process_Note(XMLElement* noteElement, XML_Measure& measure, double& currentBeat, double& previousNoteStartBeat, int divisionsValue)
{
    XMLElement* rest = noteElement->FirstChildElement("rest");
    XMLElement* chord = noteElement->FirstChildElement("chord");
    XMLElement* pitch = noteElement->FirstChildElement("pitch");

    bool isRest = (rest != nullptr);
    bool isChord = (chord != nullptr);
    double noteStartBeat;

    if (isChord)
    {
        noteStartBeat = previousNoteStartBeat;
    }
    else
    {
        noteStartBeat = currentBeat;
        previousNoteStartBeat = currentBeat;
    }

    double durationBeats = Get_Note_Beats( noteElement, divisionsValue );

    // Rests advance time
    // but do not create notes

    if (isRest)
    {
        currentBeat += durationBeats;
        return;
    }

    // A note without pitch is not something
    // we currently want to add to the score.

    if (pitch == nullptr)
    {
        return;
    }

    int pitchValue = Get_Midi_Pitch(pitch);
    int voiceValue = Get_Note_Voice(noteElement);

    XML_Note note = Mxml_Note_to_Struct( noteStartBeat, durationBeats, pitchValue, voiceValue );

    Add_Note_to_Measure( measure, note );

    if (!isChord)
    {
        currentBeat += durationBeats;
    }
}
void Process_Backup(XMLElement* backupElement, double& currentBeat, int divisionsValue)
{
    double durationBeats = Get_Note_Beats( backupElement, divisionsValue );
    
    currentBeat -= durationBeats;
}
void Process_Forward(XMLElement* forwardElement, double& currentBeat, int divisionsValue)
{
    double durationBeats = Get_Note_Beats( forwardElement, divisionsValue );
    
    currentBeat += durationBeats;
}
XML_Measure Mxml_Measure_to_Struct(int measureNumber, double startBeat) // Function to convert measure information to struct - XH
{
    XML_Measure measure;

    measure.measureNumber = measureNumber;
    measure.startBeat = startBeat;

    // Test point
    // cout << "Converted Measure to struct: " << endl;
    // cout << "Measure Number: " << measure.measureNumber << endl;

    return measure;
}
XML_Note Mxml_Note_to_Struct(double startBeat, double durationBeats, int pitch, int voice) // Function to convert note information to struct - XH
{
    XML_Note note;

    note.startBeat = startBeat;
    note.durationBeats = durationBeats;
    note.pitch = pitch;
    note.voice = voice;

    // Test point
    // cout << "Converted Note to struct: " << endl;
    // cout << "Start Time: " << note.startBeat << endl;
    // cout << "Duration: " << note.durationBeats << endl;
    // cout << "Pitch: " << note.pitch << endl;
    // cout << "Voice: " << note.voice << endl;

    return note;
}
XML_Measure* Find_Measure(XML_Score& score, int measureNumber)
{
    for (XML_Measure& measure : score.measures)
    {
        if (measure.measureNumber == measureNumber)
        {
            return &measure;
        }
    }

    return nullptr;
}

// MusicXML Parser function
void Mxml_Reader(string xmlFile, XML_Score& score) // Function to read MusicXML file and extract note information - XH
{

    int divisionsValue = 1; // Default divisions value

    XMLDocument doc;

    if (doc.LoadFile(xmlFile.c_str()) != XML_SUCCESS)
    {
        cout << "Could not load MusicXML file.\n"; // Error Alert
        return;
    }

    XMLElement* root = doc.FirstChildElement("score-partwise");

    if (root == nullptr)
    {
        cout << "Invalid MusicXML file: Missing <score-partwise> root element.\n"; // Error Alert
        return;
    }

    // take tempo and divisions from the first measure of the first part
    XMLElement* firstPart = root->FirstChildElement("part");

    if (firstPart == nullptr)
    {
        cout << "Invalid MusicXML file: Missing <part> element.\n"; // Error Alert
        return;
    }

    XMLElement* firstMeasure = firstPart->FirstChildElement("measure");

    if (firstMeasure != nullptr)
    {
        XMLElement* attributes = firstMeasure->FirstChildElement("attributes");
        if (attributes != nullptr)
        {
            XMLElement* divisions = attributes->FirstChildElement("divisions");
            
            if (divisions != nullptr)
            {
                divisionsValue = divisions->IntText(1);
            }
        }
   
        for (XMLElement* direction = firstMeasure->FirstChildElement("direction"); direction != nullptr; direction = direction->NextSiblingElement("direction"))
        {
            XMLElement* sound = direction->FirstChildElement("sound");
            if (sound != nullptr)
            {
                int tempoValue = sound->IntAttribute("tempo", 0);
                if (tempoValue > 0)
                {
                    score.tempo = tempoValue;
                    break; // Found a valid tempo, no need to check further
                }
            }
        }
   
    }


    // Part processing loop

    for (XMLElement* part = root->FirstChildElement("part"); part != nullptr; part = part->NextSiblingElement("part"))
    {
        double partCurrentBeat = 0.0; // Reset current time for each part
        double prevNoteStartBeat = 0.0; // Reset previous note time for each part

        for (XMLElement* measure = part->FirstChildElement("measure"); measure != nullptr; measure = measure->NextSiblingElement("measure"))
        {

            int measureNumber = measure->IntAttribute("number"); 
            double measureStartBeat = partCurrentBeat; // Initialize measure start beat

            XML_Measure currentMeasure = Mxml_Measure_to_Struct(measureNumber, measureStartBeat);
            XMLElement* attributes = measure->FirstChildElement("attributes");
            
            if (attributes != nullptr)
            {
                XMLElement* divisions = attributes->FirstChildElement("divisions");
                
                if (divisions != nullptr)
                {
                    divisionsValue = divisions->IntText(1);
                    // Test point cout << "Updated divisions: " << divisionsValue << endl;
                }
            }

            // Process notes, backup, and forward elements within the measure

            for (XMLElement* element = measure->FirstChildElement(); element != nullptr; element = element->NextSiblingElement())
            {

                if (string(element->Name()) == "note")
                {
                    Process_Note(element, currentMeasure, partCurrentBeat, prevNoteStartBeat, divisionsValue);
                }

                else if (string(element->Name()) == "backup")
                {
                    Process_Backup(element, partCurrentBeat, divisionsValue);
                }

                else if (string(element->Name()) == "forward")
                {
                    Process_Forward(element, partCurrentBeat, divisionsValue);
                }

            }

            // Test point

            Add_Measure_to_Score(score, currentMeasure);

        }


    }
}
