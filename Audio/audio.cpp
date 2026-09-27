#include <iostream>
#include <string>
#include "audio.h"
#include "tinyxml2.h"

using namespace std;
using namespace tinyxml2;

void audioHello()
{
    cout << "Audio is connected!" << endl;
}

void audioPlay(string audioFile)
{
    cout << "Playing audio file: " << audioFile << endl;
}

void Mxml_reader(string xmlFile)
{
    cout << "Reading XML file: " << xmlFile << endl;

    XMLDocument doc;

    XMLError eResult = doc.LoadFile(xmlFile.c_str());

    
}

void Mxml_Convert_to_Struct(double startTime, double duration, double pitch)
{
    XMLNotes note;
    note.startTime = startTime;
    note.duration = duration;
    note.pitch = pitch;

    cout << "Converted to struct: " << endl;
    cout << "Start Time: " << note.startTime << endl;
    cout << "Duration: " << note.duration << endl;
    cout << "Pitch: " << note.pitch << endl;
}