#include "Display.h"

#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <SPI.h>

#include "config.h"

// Układ ekranu (poziomo, 284x76):
//   ┌──────────────────────────────────────────┐
//   │ 98.80 MHz  RMF FM             [STEREO]   │
//   ├──────────────────────────────────────────┤
//   │ Wykonawca - Tytuł utworu (przewijany) →  │
//   ├──────────────────────────────────────────┤
//   │ ▁▂▃▄▅▆▇         [Szukaj]   [Vol  8]      │
//   └──────────────────────────────────────────┘
// Bez RadioText w środku jest nazwa stacji. Aktywny tryb enkodera – na żółto.

namespace {

constexpr int16_t W = TFT_HEIGHT; // po obrocie
constexpr int16_t H = TFT_WIDTH;

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
constexpr uint16_t C_BG = rgb(0, 0, 0);
constexpr uint16_t C_TEXT = rgb(255, 255, 255);
constexpr uint16_t C_DIM = rgb(120, 120, 120);
constexpr uint16_t C_LINE = rgb(50, 50, 50);
constexpr uint16_t C_ACTIVE = rgb(255, 210, 0);
constexpr uint16_t C_GOOD = rgb(0, 200, 80);
constexpr uint16_t C_WARN = rgb(255, 140, 0);
constexpr uint16_t C_BAD = rgb(230, 40, 40);
constexpr uint16_t C_OFF = rgb(40, 40, 40);

Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
GFXcanvas16 *canvas = nullptr;
UiState last;
bool haveLast = false;

// Przewijanie długiego tytułu
constexpr int16_t SCROLL_GAP = 40;         // odstęp między powtórzeniami tekstu
constexpr int16_t SCROLL_STEP = 2;         // px na klatkę
constexpr uint32_t SCROLL_FRAME_MS = 40;   // min. odstęp klatek
constexpr uint32_t SCROLL_PAUSE_MS = 2500; // postój na początku tekstu
bool scrolling = false;
int16_t scrollX = 0;
int16_t scrollPeriod = 0;
uint32_t scrollWaitUntil = 0;
uint32_t lastScrollMs = 0;

int16_t textWidth(const char *txt) {
  int16_t x1, y1;
  uint16_t w, h;
  canvas->getTextBounds(txt, 0, 0, &x1, &y1, &w, &h);
  return int16_t(w) + x1;
}

void textAt(int16_t x, int16_t baseline, const char *txt, const GFXfont *font,
            uint16_t color) {
  canvas->setFont(font);
  canvas->setTextColor(color);
  canvas->setCursor(x, baseline);
  canvas->print(txt);
}

void textCentered(int16_t cx, int16_t baseline, const char *txt,
                  const GFXfont *font, uint16_t color) {
  canvas->setFont(font);
  textAt(cx - textWidth(txt) / 2, baseline, txt, font, color);
}

// Zaokrąglony "przycisk" z tekstem; aktywny = wypełniony na żółto
void pill(int16_t x, int16_t y, int16_t w, int16_t h, const char *txt,
          bool active, uint16_t textColor) {
  if (active) {
    canvas->fillRoundRect(x, y, w, h, 5, C_ACTIVE);
    textColor = C_BG;
  } else {
    canvas->drawRoundRect(x, y, w, h, 5, C_LINE);
  }
  textCentered(x + w / 2, y + h - 6, txt, &FreeSans9pt7b, textColor);
}

void push() { tft.drawRGBBitmap(0, 0, canvas->getBuffer(), W, H); }

void render(const UiState &s) {
  char buf[16];
  canvas->fillScreen(C_BG);
  scrolling = false;
  const bool hasText = s.text[0] != '\0';

  // --- górny pasek: częstotliwość, nazwa stacji, stereo ---
  snprintf(buf, sizeof(buf), "%lu.%02lu", (unsigned long)(s.freqKhz / 1000),
           (unsigned long)((s.freqKhz % 1000) / 10));
  int16_t x = 4;
  canvas->setFont(&FreeSansBold12pt7b);
  const int16_t fw = textWidth(buf);
  textAt(x, 20, buf, &FreeSansBold12pt7b,
         s.mode == UiMode::Tune ? C_ACTIVE : C_TEXT);
  x += fw + 4;
  canvas->setFont(&FreeSans9pt7b);
  const int16_t mw = textWidth("MHz");
  textAt(x, 20, "MHz", &FreeSans9pt7b, C_DIM);
  x += mw + 10;

  // Nazwa stacji u góry tylko wtedy, gdy środek zajmuje tytuł
  if (s.hasName && hasText)
    textAt(x, 20, s.name, &FreeSansBold9pt7b, C_TEXT);

  const int16_t bx = 230, by = 4, bw = 50, bh = 16;
  canvas->setFont(nullptr);
  canvas->setTextSize(1);
  if (s.forceMono) {
    canvas->fillRoundRect(bx, by, bw, bh, 4, C_WARN);
    canvas->setTextColor(C_BG);
    canvas->setCursor(bx + (bw - 24) / 2, by + 4);
    canvas->print("MONO");
  } else if (s.stereo) {
    canvas->fillRoundRect(bx, by, bw, bh, 4, C_GOOD);
    canvas->setTextColor(C_BG);
    canvas->setCursor(bx + (bw - 36) / 2, by + 4);
    canvas->print("STEREO");
  } else {
    canvas->drawRoundRect(bx, by, bw, bh, 4, C_LINE);
    canvas->setTextColor(C_DIM);
    canvas->setCursor(bx + (bw - 24) / 2, by + 4);
    canvas->print("MONO");
  }

  canvas->drawFastHLine(0, 25, W, C_LINE);
  canvas->drawFastHLine(0, 51, W, C_LINE);

  // --- środek: tytuł utworu / nazwa stacji / szukanie ---
  const int16_t midBase = 45;
  if (s.seeking) {
    textCentered(W / 2, midBase, "Szukanie...", &FreeSansBold12pt7b, C_ACTIVE);
  } else if (hasText) {
    canvas->setFont(&FreeSans12pt7b);
    const int16_t tw = textWidth(s.text);
    if (tw <= W - 8) {
      textCentered(W / 2, midBase, s.text, &FreeSans12pt7b, C_TEXT);
    } else {
      // Za długi – przewijanie w pętli (dwie kopie tekstu jedna za drugą)
      scrolling = true;
      scrollPeriod = tw + SCROLL_GAP;
      textAt(4 - scrollX, midBase, s.text, &FreeSans12pt7b, C_TEXT);
      textAt(4 - scrollX + scrollPeriod, midBase, s.text, &FreeSans12pt7b,
             C_TEXT);
    }
  } else if (s.hasName) {
    textCentered(W / 2, midBase, s.name, &FreeSansBold12pt7b, C_TEXT);
  } else {
    textCentered(W / 2, midBase - 2, "brak RDS", &FreeSans9pt7b, C_DIM);
  }

  // --- dół: siła sygnału (7 słupków), tryby ---
  const uint8_t bars = min<uint8_t>(7, (s.rssi + 5) / 10); // RSSI ~65+ = pełny
  const uint16_t barColor = bars >= 4 ? C_GOOD : (bars >= 2 ? C_WARN : C_BAD);
  for (uint8_t i = 0; i < 7; ++i) {
    int16_t h = 4 + i * 2;
    canvas->fillRect(4 + i * 7, 73 - h, 5, h, i < bars ? barColor : C_OFF);
  }

  pill(140, 55, 66, 19, "Szukaj", s.mode == UiMode::Seek, C_DIM);
  if (s.volume == 0) {
    pill(212, 55, 68, 19, "Mute", s.mode == UiMode::Volume, C_BAD);
  } else {
    snprintf(buf, sizeof(buf), "Vol %u", s.volume);
    pill(212, 55, 68, 19, buf, s.mode == UiMode::Volume, C_TEXT);
  }

  push();
}

} // namespace

namespace Display {

bool begin() {
  // Podświetlenie (PWM)
  pinMode(PIN_TFT_BL, OUTPUT);
  analogWrite(PIN_TFT_BL,
              TFT_BL_ACTIVE_LOW ? 255 - TFT_BL_BRIGHTNESS : TFT_BL_BRIGHTNESS);

  // SPI bez MISO, żeby nie zająć D9 (enkoder). Biblioteka wywoła potem
  // SPI.begin() bez argumentów – na ESP32 jest to wtedy ignorowane.
  SPI.begin(PIN_TFT_SCK, -1, PIN_TFT_MOSI, -1);

  // init(76, 284) ustawia przesunięcie okna 82/18 w pamięci 240x320 sterownika
  tft.init(TFT_WIDTH, TFT_HEIGHT);
  tft.setSPISpeed(TFT_SPI_HZ);
  tft.setRotation(TFT_ROTATION);
  tft.invertDisplay(TFT_INVERT);
  tft.fillScreen(C_BG);

  canvas = new GFXcanvas16(W, H);
  if (!canvas || !canvas->getBuffer()) {
    Serial.println("Brak pamieci na bufor ekranu");
    return false;
  }
  canvas->setTextWrap(false);
  return true;
}

void show(const UiState &s) {
  if (!canvas)
    return;
  const uint32_t now = millis();

  if (haveLast && memcmp(&s, &last, sizeof(UiState)) == 0) {
    // Stan bez zmian – ewentualnie przesuń przewijany tytuł
    if (!scrolling || int32_t(now - scrollWaitUntil) < 0 ||
        now - lastScrollMs < SCROLL_FRAME_MS)
      return;
    lastScrollMs = now;
    scrollX += SCROLL_STEP;
    if (scrollX >= scrollPeriod) {
      scrollX = 0;
      scrollWaitUntil = now + SCROLL_PAUSE_MS;
    }
    render(last);
    return;
  }

  // Nowy tytuł – przewijanie od początku
  if (!haveLast || strcmp(s.text, last.text) != 0) {
    scrollX = 0;
    scrollWaitUntil = now + SCROLL_PAUSE_MS;
  }
  last = s;
  haveLast = true;
  render(s);
}

void message(const char *line1, const char *line2) {
  if (!canvas)
    return;
  haveLast = false;
  scrolling = false;
  canvas->fillScreen(C_BG);
  textCentered(W / 2, 32, line1, &FreeSansBold12pt7b, C_BAD);
  textCentered(W / 2, 60, line2, &FreeSans9pt7b, C_TEXT);
  push();
}

} // namespace Display
