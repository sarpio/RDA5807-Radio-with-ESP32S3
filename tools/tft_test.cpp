// Test samego wyświetlacza TFT ST7789P3 76x284.
// Pokazuje ramkę na krawędziach (sprawdzenie przesunięcia okna), pasy kolorów
// R/G/B (sprawdzenie inwersji i kolejności kolorów) oraz licznik.
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "config.h"

static Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

void setup() {
    Serial.begin(115200);
    delay(1500);
    Serial.println("\n=== TEST TFT ===");

    pinMode(PIN_TFT_BL, OUTPUT);
    digitalWrite(PIN_TFT_BL, TFT_BL_ACTIVE_LOW ? LOW : HIGH);

    SPI.begin(PIN_TFT_SCK, -1, PIN_TFT_MOSI, -1);
    tft.init(TFT_WIDTH, TFT_HEIGHT);
    tft.setSPISpeed(TFT_SPI_HZ);
    tft.setRotation(TFT_ROTATION);
    tft.invertDisplay(TFT_INVERT);

    const int16_t w = tft.width(), h = tft.height();
    Serial.printf("Rozmiar po obrocie: %d x %d\n", w, h);
    tft.fillScreen(ST77XX_BLACK);
    tft.drawRect(0, 0, w, h, ST77XX_WHITE);  // ramka musi być widoczna na wszystkich 4 krawędziach
    tft.fillRect(4, 4, 40, 30, ST77XX_RED);
    tft.fillRect(48, 4, 40, 30, ST77XX_GREEN);
    tft.fillRect(92, 4, 40, 30, ST77XX_BLUE);
    tft.setTextColor(ST77XX_WHITE);
    tft.setTextSize(1);
    tft.setCursor(140, 8);
    tft.print("R G B ?");
    tft.setCursor(140, 20);
    tft.print("czarne tlo = OK");
}

void loop() {
    static uint32_t n = 0;
    tft.fillRect(4, 44, 200, 24, ST77XX_BLACK);
    tft.setTextSize(3);
    tft.setTextColor(ST77XX_YELLOW);
    tft.setCursor(4, 44);
    tft.print(n++);
    delay(500);
}
