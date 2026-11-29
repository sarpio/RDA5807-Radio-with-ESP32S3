// Test enkodera: wypisuje każdą zmianę stanu pinów S1 (CLK), S2 (DT), Key.
// Pozwala sprawdzić: czy piny reagują, ile zmian przypada na jeden klik,
// jaki jest stan spoczynkowy i czy linie "pływają" bez dotykania enkodera.
#include <Arduino.h>
#include "config.h"

void setup() {
    Serial.begin(115200);
    delay(1500);
    Serial.println("\n=== TEST ENKODERA ===");

    // Najpierw bez wewnętrznych pull-upów: czy moduł sam podciąga linie?
    pinMode(PIN_ENC_CLK, INPUT);
    pinMode(PIN_ENC_DT, INPUT);
    pinMode(PIN_ENC_SW, INPUT);
    delay(5);
    Serial.printf("Bez pull-up:  S1=%d S2=%d Key=%d  (1 1 1 = modul ma wlasne rezystory)\n",
                  digitalRead(PIN_ENC_CLK), digitalRead(PIN_ENC_DT), digitalRead(PIN_ENC_SW));

    pinMode(PIN_ENC_CLK, INPUT_PULLUP);
    pinMode(PIN_ENC_DT, INPUT_PULLUP);
    pinMode(PIN_ENC_SW, INPUT_PULLUP);
    delay(5);
    Serial.printf("Z pull-up:    S1=%d S2=%d Key=%d\n",
                  digitalRead(PIN_ENC_CLK), digitalRead(PIN_ENC_DT), digitalRead(PIN_ENC_SW));
    Serial.println("Krec powoli, klik po kliku. Format: czas_ms  S1 S2 Key  (liczba zmian)");
}

void loop() {
    static uint8_t last = 0xFF;
    static uint32_t changes = 0, lastChangeMs = 0;
    uint8_t s = (digitalRead(PIN_ENC_CLK) << 2) | (digitalRead(PIN_ENC_DT) << 1) |
                digitalRead(PIN_ENC_SW);
    uint32_t now = millis();

    if (s != last) {
        // Przerwa > 300 ms = prawdopodobnie nowy klik
        if (now - lastChangeMs > 300 && last != 0xFF) Serial.println("---");
        changes++;
        Serial.printf("%8lu  %d  %d  %d   (%lu)\n", (unsigned long)now, (s >> 2) & 1,
                      (s >> 1) & 1, s & 1, (unsigned long)changes);
        last = s;
        lastChangeMs = now;
    }
}
