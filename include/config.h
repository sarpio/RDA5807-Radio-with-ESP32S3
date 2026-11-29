#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Piny XIAO ESP32S3 (zgodnie ze schematem)
// ---------------------------------------------------------------------------
// RDA5807M: I2C (Wire1) z pull-upami 2x 4,7 kOhm do 3V3
#define PIN_RADIO_SDA D4 // GPIO5  -> SDA RDA5807 (1)
#define PIN_RADIO_SCL D5 // GPIO6  -> SCL RDA5807 (2)

// TFT ST7789P3 76x284: sprzętowe SPI (bez MISO – D9 zajmuje enkoder)
#define PIN_TFT_SCK D8   // GPIO7  -> SCL
#define PIN_TFT_MOSI D10 // GPIO9  -> SDA
#define PIN_TFT_RST D3   // GPIO4  -> RST
#define PIN_TFT_DC D2    // GPIO3  -> DC
#define PIN_TFT_CS D1    // GPIO2  -> CS
#define PIN_TFT_BL D0    // GPIO1  -> BL (podświetlenie)

#define PIN_ENC_CLK D9 // GPIO8  -> S1 enkodera
#define PIN_ENC_DT D7  // GPIO44 -> S2 enkodera
#define PIN_ENC_SW D6  // GPIO43 -> Key enkodera

#define I2C_CLOCK_HZ 100000

// Wyświetlacz
#define TFT_WIDTH 76 // rozmiar natywny (pion)
#define TFT_HEIGHT 284
#define TFT_ROTATION 1 // 1 lub 3 = poziomo (obrót o 180 st.)
#define TFT_INVERT 0   // zmień na 1, jeśli kolory są w negatywie (białe tło)
#define TFT_SPI_HZ 40000000
#define TFT_BL_BRIGHTNESS 25 // 0..255 (PWM na BL)
#define TFT_BL_ACTIVE_LOW 1  // 1 = podświetlenie świeci przy LOW (ten moduł)

// Enkoder
#define ENC_STEPS_PER_DETENT 4 // KY-040: 4 zbocza na jeden "klik"
#define ENC_REVERSE 1          // 1 = odwróć kierunek
#define ENC_FAST_MS 35   // klik szybciej niż co tyle ms = szybkie strojenie
#define ENC_FAST_MULT 20 // szybkie strojenie: x20 kroków 50 kHz = 1 MHz
#define BTN_DEBOUNCE_MS 30
#define BTN_LONG_MS 800

// Radio
#define DEFAULT_FREQ_KHZ 98800
#define DEFAULT_VOLUME 8   // 0 = wyciszenie, 1..16
#define DEEMPHASIS_50US 1  // Europa: 50 us, USA: 0 (75 us)
#define SAVE_DELAY_MS 3000 // zapis do NVS po tylu ms od ostatniej zmiany
