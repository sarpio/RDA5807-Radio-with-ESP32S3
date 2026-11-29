// Test zapisu do RDA5807M: tryb swobodny (0x11) vs sekwencyjny (0x10)
#include <Arduino.h>
#include <Wire.h>
#include "config.h"

static uint16_t rd(uint8_t reg) {
    Wire.beginTransmission(0x11);
    Wire.write(reg);
    Wire.endTransmission(false);
    if (Wire.requestFrom((uint8_t)0x11, (uint8_t)2) != 2) return 0xDEAD;
    uint16_t v = Wire.read() << 8;
    return v | Wire.read();
}

void setup() {
    Serial.begin(115200);
    delay(1500);
    Wire.begin(PIN_RADIO_SDA, PIN_RADIO_SCL, 100000);  // magistrala radia
}

void loop() {
    static uint32_t n = 0;
    Serial.printf("[%lu] skan:", (unsigned long)n++);
    for (uint8_t a = 1; a < 127; ++a) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) Serial.printf(" 0x%02X", a);
    }
    Serial.println();

    // 1) zapis swobodny: reg05 = 0x8881
    Wire.beginTransmission(0x11);
    Wire.write(0x05); Wire.write(0x88); Wire.write(0x81);
    uint8_t e1 = Wire.endTransmission();
    Serial.printf("  0x11 zapis reg05=8881: kod=%u, odczyt 05=%04X\n", e1, rd(0x05));

    // 2) zapis sekwencyjny: 02=C001, 03=0000, 04=0400, 05=8884
    Wire.beginTransmission(0x10);
    const uint8_t seq[] = {0xC0, 0x01, 0x00, 0x00, 0x04, 0x00, 0x88, 0x84};
    Wire.write(seq, sizeof(seq));
    uint8_t e2 = Wire.endTransmission();
    Serial.printf("  0x10 zapis 02..05:     kod=%u, odczyt 02=%04X 05=%04X\n", e2, rd(0x02), rd(0x05));
    delay(3000);
}
