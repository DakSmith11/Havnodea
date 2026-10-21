#include <iostream>
#include <string>
#include "audio.h"
#include "tinyxml2.h"

using namespace std;
using namespace tinyxml2;

// Audio test functions
void audioHello() // XH
{
    cout << "Audio is connected!" << endl;
}
void audioPlay(string audioFile) // XH
{
    cout << "Playing audio file: " << audioFile << endl;
}
