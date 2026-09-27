#ifndef AUDIO_H
#define AUDIO_H

#include <iostream>
#include <string>

using namespace std;
using namespace tinyxml2;

struct XMLNotes
{
    double startTime;
    double duration;
    double pitch;
    int voice;
};

void audioHello();

void audioPlay(string audioFile);

void Mxml_Reader(string xmlFile);

void Mxml_Convert_to_Struct(double startTime, double duration, double pitch);

#endif