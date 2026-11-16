#include <Arduino.h>

// -------------------- PIN ASSIGNMENTS --------------------

const int SOPRANO_SWITCH_PIN = 2;
const int ALTO_SWITCH_PIN = 3;
const int TENOR_SWITCH_PIN = 4;
const int BASS_SWITCH_PIN = 5;
const int PLAY_PAUSE_BUTTON_PIN = 6;
const int NEXT_BUTTON_PIN = 18;

// -------------------- MEASURE BUTTON PINS --------------------

// Array index represents the number being entered
const int MEASURE_BUTTON_PINS[10] = {
    16, // Number 0
    7,  // Number 1
    8,  // Number 2
    9,  // Number 3
    10, // Number 4
    11, // Number 5
    12, // Number 6
    13, // Number 7
    14, // Number 8
    15  // Number 9
};

const int SUBMIT_BUTTON_PIN = 17;

// Previous button states
int lastMeasureReadings[10];
int lastSubmitReading = HIGH;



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


void sendVoiceCommand(const char* voice, bool enabled)
{
    const char* state = enabled ? "ON" : "OFF";

    // Send command through USB
    Serial.print("VOICE:");
    Serial.print(voice);
    Serial.print(":");
    Serial.println(state);

    // Send the same command through HM-10 Bluetooth
    Serial1.print("VOICE:");
    Serial1.print(voice);
    Serial1.print(":");
    Serial1.println(state);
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
        Serial.println("PLAY");   // USB
        Serial1.println("PLAY");  // Bluetooth
    }
    else
    {
        Serial.println("PAUSE");   // USB
        Serial1.println("PAUSE");  // Bluetooth
    }
}



// -------------------- MEASURE SELECTION --------------------

// Sends a measure selection to the PC

void sendMeasureCommand(int measure)
{
    // Send through USB
    Serial.print("MEASURE:");
    Serial.println(measure);

    // Send through HM-10 Bluetooth
    Serial1.print("MEASURE:");
    Serial1.println(measure);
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
        // Send the selected measure over USB and Bluetooth
        sendMeasureCommand(currentMeasure);

        // Clear the input for the next measure
        currentMeasure = 0;
    }
}



// -------------------- SETUP --------------------

void setup()
{
    Serial.begin(9600);
    Serial1.begin(9600); // HM-10 Bluetooth communication

    pinMode(SOPRANO_SWITCH_PIN, INPUT_PULLUP);
    pinMode(ALTO_SWITCH_PIN, INPUT_PULLUP);
    pinMode(TENOR_SWITCH_PIN, INPUT_PULLUP);
    pinMode(BASS_SWITCH_PIN, INPUT_PULLUP);
    pinMode(PLAY_PAUSE_BUTTON_PIN, INPUT_PULLUP);
    pinMode(NEXT_BUTTON_PIN, INPUT_PULLUP);
    
// Initialize all ten numeric buttons
for (int digit = 0; digit < 10; digit++)
{
    pinMode(MEASURE_BUTTON_PINS[digit], INPUT_PULLUP);

    lastMeasureReadings[digit] =
        digitalRead(MEASURE_BUTTON_PINS[digit]);
}

// Initialize Submit button
pinMode(SUBMIT_BUTTON_PIN, INPUT_PULLUP);
lastSubmitReading = digitalRead(SUBMIT_BUTTON_PIN);

    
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
    
    
    
// -------------------- MEASURE NUMBER BUTTONS --------------------

for (int digit = 0; digit < 10; digit++)
{
    int currentReading =
        digitalRead(MEASURE_BUTTON_PINS[digit]);

    if (currentReading != lastMeasureReadings[digit])
    {
        delay(20); // Debounce

        currentReading =
            digitalRead(MEASURE_BUTTON_PINS[digit]);

        if (currentReading != lastMeasureReadings[digit])
        {
            lastMeasureReadings[digit] = currentReading;

            // Register only button presses
            if (currentReading == LOW)
            {
                addMeasureDigit(digit);
                
                // Display measure input via usb
                Serial.print("MEASURE INPUT: ");
                Serial.println(currentMeasure);

                // Display measure input via bluetooth
                Serial1.print("MEASURE INPUT: ");
                Serial1.println(currentMeasure);
            }
        }
    }
}

// -------------------- SUBMIT BUTTON --------------------

int currentSubmitReading = digitalRead(SUBMIT_BUTTON_PIN);

if (currentSubmitReading != lastSubmitReading)
{
    delay(20); // Debounce

    currentSubmitReading = digitalRead(SUBMIT_BUTTON_PIN);

    if (currentSubmitReading != lastSubmitReading)
    {
        lastSubmitReading = currentSubmitReading;

        if (currentSubmitReading == LOW)
        {
            submitMeasure();
        }
    }
}


    // -------------------- HM-10 BLUETOOTH TEST --------------------

    // Enter 't' in the USB Serial Monitor to test the HM-10
    if (Serial.available() > 0)
    {
        char command = Serial.read();

        if (command == 't')
        {
            Serial1.print("AT");
            Serial1.println("AT command sent to HM-10");
        }
    }

    // Display responses from the HM-10 on the USB Serial Monitor
    while (Serial1.available() > 0)
    {
        Serial.write(Serial1.read());
    }


    // ========================================
    // NEXT / SKIP BUTTON
    // ========================================

    static bool nextLastReading = HIGH;
    static bool nextStableState = HIGH;
    static unsigned long nextLastDebounceTime = 0;

    bool nextReading = digitalRead(NEXT_BUTTON_PIN);

    if (nextReading != nextLastReading)
    {
        nextLastDebounceTime = millis();
    }

    // Debounce the button
    if ((millis() - nextLastDebounceTime) > 50)
    {
        if (nextReading != nextStableState)
        {
            nextStableState = nextReading;

            // Send NEXT only when the button is pressed
            if (nextStableState == LOW)
            {
                Serial.println("NEXT");
                Serial1.println("NEXT");
            }
        }
    }

    nextLastReading = nextReading;




}
