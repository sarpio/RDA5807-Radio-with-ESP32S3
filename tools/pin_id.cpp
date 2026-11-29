// Identyfikacja połączeń TFT: piny D0, D1, D2, D3, D8, D10 są kolejno
// przełączane – pin nr k mruga k razy (0,3 s), potem 2 s przerwy.
// Liczba mrugnięć podświetlenia wskazuje pin XIAO podłączony do BLK modułu.
#include <Arduino.h>

static const uint8_t pins[] = {D0, D1, D2, D3, D8, D10};
static const char *names[] = {"D0", "D1", "D2", "D3", "D8", "D10"};

void setup() {
    Serial.begin(115200);
    for (uint8_t p : pins) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
}

void loop() {
    for (uint8_t k = 0; k < 6; ++k) {
        Serial.printf("%s: %u mrugniec\n", names[k], k + 1);
        for (uint8_t n = 0; n <= k; ++n) {
            digitalWrite(pins[k], HIGH); delay(300);
            digitalWrite(pins[k], LOW);  delay(300);
        }
        delay(2000);
    }
    delay(3000);
}
