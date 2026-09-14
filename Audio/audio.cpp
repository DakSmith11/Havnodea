#include <iostream>
#include <string>
#include "audio.h"
using namespace std;

void audioHello()
{
    cout << "Audio is connected!" << endl;
}

void audioPlay(string audioFile)
{
    cout << "Playing audio file: " << audioFile << endl;
}