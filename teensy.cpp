#include <Arduino.h>

// -------------------- PIN ASSIGNMENTS --------------------

const int SOPRANO_SWITCH_PIN = 2;
const int ALTO_SWITCH_PIN = 3;
const int TENOR_SWITCH_PIN = 4;
const int BASS_SWITCH_PIN = 5;
const int PLAY_PAUSE_BUTTON_PIN = 6;


// -------------------- CONTROLLER STATES --------------------

int currentMeasure = 0;

bool sopranoEnabled = false;
bool altoEnabled = false;
bool tenorEnabled = false;
bool bassEnabled = false;

bool isPlaying = false;

// Keeps track of the previous physical Soprano switch position
int lastSopranoReading = HIGH;
int lastAltoReading = HIGH;
int lastTenorReading = HIGH;
int lastBassReading = HIGH;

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

    pinMode(SOPRANO_SWITCH_PIN, INPUT_PULLUP);
    pinMode(ALTO_SWITCH_PIN, INPUT_PULLUP);
    pinMode(TENOR_SWITCH_PIN, INPUT_PULLUP);
    pinMode(BASS_SWITCH_PIN, INPUT_PULLUP);
    pinMode(PLAY_PAUSE_BUTTON_PIN, INPUT_PULLUP);
    lastSopranoReading = digitalRead(SOPRANO_SWITCH_PIN);
    lastAltoReading = digitalRead(ALTO_SWITCH_PIN);
    lastTenorReading = digitalRead(TENOR_SWITCH_PIN);
    lastBassReading = digitalRead(BASS_SWITCH_PIN);

    sopranoEnabled = (lastSopranoReading == LOW);
    altoEnabled = (lastAltoReading == LOW);
    tenorEnabled = (lastTenorReading == LOW);
    bassEnabled = (lastBassReading == LOW);

    Serial.println("Havnodea controller started!");

    sendVoiceCommand("S", sopranoEnabled);
    sendVoiceCommand("A", altoEnabled);
    sendVoiceCommand("T", tenorEnabled);
    sendVoiceCommand("B", bassEnabled);
}


// -------------------- MAIN LOOP --------------------


void loop()
{
    // SOPRANO
    int currentSopranoReading = digitalRead(SOPRANO_SWITCH_PIN);

    if (currentSopranoReading != lastSopranoReading)
    {
        delay(20);

        currentSopranoReading = digitalRead(SOPRANO_SWITCH_PIN);

        if (currentSopranoReading != lastSopranoReading)
        {
            lastSopranoReading = currentSopranoReading;
            sopranoEnabled = (currentSopranoReading == LOW);

            sendVoiceCommand("S", sopranoEnabled);
        }
    }

    // ALTO
    int currentAltoReading = digitalRead(ALTO_SWITCH_PIN);

    if (currentAltoReading != lastAltoReading)
    {
        delay(20);

        currentAltoReading = digitalRead(ALTO_SWITCH_PIN);

        if (currentAltoReading != lastAltoReading)
        {
            lastAltoReading = currentAltoReading;
            altoEnabled = (currentAltoReading == LOW);

            sendVoiceCommand("A", altoEnabled);
        }
    }

    // TENOR
    int currentTenorReading = digitalRead(TENOR_SWITCH_PIN);

    if (currentTenorReading != lastTenorReading)
    {
        delay(20);

        currentTenorReading = digitalRead(TENOR_SWITCH_PIN);

        if (currentTenorReading != lastTenorReading)
        {
            lastTenorReading = currentTenorReading;
            tenorEnabled = (currentTenorReading == LOW);

            sendVoiceCommand("T", tenorEnabled);
        }
    }

    // BASS
    int currentBassReading = digitalRead(BASS_SWITCH_PIN);

    if (currentBassReading != lastBassReading)
    {
        delay(20);

        currentBassReading = digitalRead(BASS_SWITCH_PIN);

        if (currentBassReading != lastBassReading)
        {
            lastBassReading = currentBassReading;
            bassEnabled = (currentBassReading == LOW);

            sendVoiceCommand("B", bassEnabled);
        }
    }
    
    
    // PLAY/PAUSE BUTTON
    static int lastPlayReading = HIGH;

    int currentPlayReading = digitalRead(PLAY_PAUSE_BUTTON_PIN);

    if (currentPlayReading != lastPlayReading)
    {
        delay(20); // Debounce

        currentPlayReading = digitalRead(PLAY_PAUSE_BUTTON_PIN);

        if (currentPlayReading != lastPlayReading)
        {
            lastPlayReading = currentPlayReading;

            // Only toggle when the button is PRESSED
            if (currentPlayReading == LOW)
            {
                togglePlayback();
            }
        }
    }


}
