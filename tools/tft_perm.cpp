// Diagnostyka TFT: programowe SPI i wszystkie 120 przypisań sygnałów
// CS, DC, RST, SCK, MOSI do pinów D1, D2, D3, D8, D10 (BL zostaje na PIN_TFT_BL).
// Każdy wariant rysuje kolorowe tło z dużym numerem i trzyma go przez 2 s.
// Numer widoczny na ekranie wskazuje poprawne przypisanie (opis w Serial).
#include <Arduino.h>
#include <algorithm>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"

static const uint8_t pins[5] = {D1, D2, D3, D8, D10};
static const char *pinNames[5] = {"D1", "D2", "D3", "D8", "D10"};

void setup() {
    Serial.begin(115200);
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, TFT_BL_ACTIVE_LOW ? LOW : HIGH);
}

void loop() {
    static const uint16_t cols[] = {ST77XX_RED, ST77XX_GREEN, ST77XX_BLUE, ST77XX_YELLOW,
                                    ST77XX_CYAN, ST77XX_MAGENTA};
    uint8_t idx[5] = {0, 1, 2, 3, 4};
    uint16_t n = 0;
    do {
        ++n;
        // idx: kolejno CS, DC, RST, SCK, MOSI
        Serial.printf("Wariant %u: CS=%s DC=%s RST=%s SCK=%s MOSI=%s\n", n, pinNames[idx[0]],
                      pinNames[idx[1]], pinNames[idx[2]], pinNames[idx[3]], pinNames[idx[4]]);
        for (uint8_t p : pins) pinMode(p, INPUT);
        Adafruit_ST7789 tft(pins[idx[0]], pins[idx[1]], pins[idx[4]], pins[idx[3]], pins[idx[2]]);
        tft.init(TFT_WIDTH, TFT_HEIGHT);
        tft.setRotation(TFT_ROTATION);
        tft.fillScreen(cols[n % 6]);
        tft.setTextColor(ST77XX_BLACK);
        tft.setTextSize(6);
        tft.setCursor(90, 18);
        tft.print(n);
        delay(2000);
    } while (std::next_permutation(idx, idx + 5));
    Serial.println("--- koniec cyklu ---");
}
