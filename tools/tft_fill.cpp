// Diagnostyka TFT: próbuje kolejno 8 wariantów połączeń (zamiana SCK/MOSI,
// zamiana CS/DC, tryb SPI 0/3) przy wolnym SPI (4 MHz). Każdy wariant
// rysuje kolorowe tło z dużym numerem 1..8 i trzyma go przez 3 s.
// Numer widoczny na ekranie wskazuje poprawny wariant (opis w Serial).
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"

void setup() {
    Serial.begin(115200);
    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, TFT_BL_ACTIVE_LOW ? LOW : HIGH);
}

void loop() {
    static const uint16_t cols[] = {ST77XX_RED,  ST77XX_GREEN,   ST77XX_BLUE,    ST77XX_WHITE,
                                    ST77XX_YELLOW, ST77XX_CYAN, ST77XX_MAGENTA, ST77XX_ORANGE};
    for (uint8_t v = 0; v < 8; ++v) {
        bool swapSpi = v & 1, swapCsDc = v & 2;
        uint8_t mode = (v & 4) ? SPI_MODE3 : SPI_MODE0;
        int sck = swapSpi ? PIN_TFT_MOSI : PIN_TFT_SCK;
        int mosi = swapSpi ? PIN_TFT_SCK : PIN_TFT_MOSI;
        int cs = swapCsDc ? PIN_TFT_DC : PIN_TFT_CS;
        int dc = swapCsDc ? PIN_TFT_CS : PIN_TFT_DC;
        Serial.printf("Wariant %u: SCK=GPIO%d MOSI=GPIO%d CS=GPIO%d DC=GPIO%d SPI_MODE%u\n", v + 1,
                      sck, mosi, cs, dc, mode == SPI_MODE3 ? 3 : 0);
        SPI.end();
        SPI.begin(sck, -1, mosi, -1);
        Adafruit_ST7789 tft(&SPI, cs, dc, PIN_TFT_RST);
        tft.init(TFT_WIDTH, TFT_HEIGHT, mode);
        tft.setSPISpeed(4000000);
        tft.setRotation(TFT_ROTATION);
        tft.fillScreen(cols[v]);
        tft.setTextColor(ST77XX_BLACK);
        tft.setTextSize(7);
        tft.setCursor(120, 12);
        tft.print(v + 1);
        delay(3000);
    }
}
