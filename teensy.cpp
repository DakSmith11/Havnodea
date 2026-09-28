#include <Arduino.h>

// Sends a voice ON/OFF command to the PC
void sendVoiceCommand(const char* voice, bool enabled)
{
    Serial.print("VOICE:");
    Serial.print(voice);
    Serial.print(":");

    if (enabled)
    {
        Serial.println("ON");
    }
    else
    {
        Serial.println("OFF");
    }
}

int currentMeasure = 0;
bool sopranoEnabled = false;
bool altoEnabled = false;
bool tenorEnabled = false;
bool bassEnabled = false;
bool isPlaying = false;

void toggleSoprano()
{
    sopranoEnabled = !sopranoEnabled;
    sendVoiceCommand("S", sopranoEnabled);
}

void toggleAlto()
{
    altoEnabled = !altoEnabled;
    sendVoiceCommand("A", altoEnabled);
}

void toggleTenor()
{
    tenorEnabled = !tenorEnabled;
    sendVoiceCommand("T", tenorEnabled);
}

void toggleBass()
{
    bassEnabled = !bassEnabled;
    sendVoiceCommand("B", bassEnabled);
}

void togglePlayback()
{
    isPlaying = !isPlaying;

    if (isPlaying)
    {
        Serial.println("PLAY");
    }
    else
    {
        Serial.println("PAUSE");
    }
}
// Sends a measure selection to the PC
void sendMeasureCommand(int measure)
{
    Serial.print("MEASURE:");
    Serial.println(measure);
}

void addMeasureDigit(int digit)
{
    if (digit >= 0 && digit <= 9)
    {
        currentMeasure = (currentMeasure * 10) + digit;
    }

}

void submitMeasure()
{
    if (currentMeasure > 0)
    {
        sendMeasureCommand(currentMeasure);
        currentMeasure = 0;
    }
}

void setup()
{
    Serial.begin(9600);

    Serial.println("Havnodea controller started!");
}

void loop()
{
    togglePlayback();
    delay(2000);
}