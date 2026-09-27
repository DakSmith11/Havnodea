#include <Arduino.h>

void setup()
{
    Serial.begin(9600);
    Serial.println("Havnodea Teensy 4.1 started!");
}

void loop()
{
    Serial.println("SOPRANO:ON");
    delay(1000);

    Serial.println("SOPRANO:OFF");
    delay(1000);
}