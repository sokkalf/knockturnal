#include <Arduino.h>

void setup() {
    pinMode(0, OUTPUT);
}

void loop() {
    static bool state = false;
    digitalWrite(0, state);
    state = !state;
    delay(500);
}

