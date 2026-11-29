// Test podświetlenia TFT: pin BL (D0/GPIO1) HIGH przez 0,5 s, LOW przez 3 s.
// Jeśli ekran świeci tylko przy LOW, podświetlenie jest aktywne stanem niskim.
#include <Arduino.h>
#include "config.h"

void setup() {
    Serial.begin(115200);
    pinMode(PIN_TFT_BL, OUTPUT);
}

void loop() {
    static bool on = false;
    on = !on;
    digitalWrite(PIN_TFT_BL, on ? HIGH : LOW);
    Serial.printf("BL = %s\n", on ? "HIGH (3,3 V)" : "LOW (0 V)");
    delay(on ? 500 : 3000);  // HIGH krótko, LOW długo
}
