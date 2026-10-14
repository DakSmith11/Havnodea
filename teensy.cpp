#include <Arduino.h>

// -------------------- PIN ASSIGNMENTS --------------------

const int SOPRANO_SWITCH_PIN = 2;


// -------------------- CONTROLLER STATES --------------------

int currentMeasure = 0;

bool sopranoEnabled = false;
bool altoEnabled = false;
bool tenorEnabled = false;
bool bassEnabled = false;

bool isPlaying = false;

// Keeps track of the previous physical Soprano switch position
int lastSopranoReading = HIGH;


// -------------------- VOICE COMMANDS --------------------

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


// These toggle functions are kept for now.
// Alto, Tenor, and Bass are still being simulated/tested in software.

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


// -------------------- PLAYBACK --------------------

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


// -------------------- MEASURE SELECTION --------------------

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


// -------------------- SETUP --------------------

void setup()
{
    Serial.begin(9600);

    // Physical Soprano switch
    pinMode(SOPRANO_SWITCH_PIN, INPUT_PULLUP);

    // Read the physical switch position when the Teensy starts
    lastSopranoReading = digitalRead(SOPRANO_SWITCH_PIN);

    // LOW means the switch is connected to GND
    sopranoEnabled = (lastSopranoReading == LOW);

    Serial.println("Havnodea controller started!");

    // Tell the PC the initial physical position of the Soprano switch
    sendVoiceCommand("S", sopranoEnabled);
}


// -------------------- MAIN LOOP --------------------

void loop()
{
    int reading = digitalRead(SOPRANO_SWITCH_PIN);

    if (reading == LOW)
    {
        Serial.println("PIN 2 = LOW");
    }
    else
    {
        Serial.println("PIN 2 = HIGH");
    }

    delay(500);
}