#include "Display.h"

#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <U8g2_for_Adafruit_GFX.h>

#include "config.h"

// Układ ekranu (poziomo, 284x76):
//   ┌──────────────────────────────────────────┐
//   │ 98.80 MHz  RMF FM          [STEREO]  █ │
//   ├──────────────────────────────────────┤ █ │
//   │ Wykonawca - Tytuł utworu (przewij.) →│ █ │
//   ├──────────────────────────────────────┤ ▒ │
//   │ ▁▂▃▄▅▆▇              [Strojenie]     │ ▒ │
//   └──────────────────────────────────────────┘
// Po prawej pionowa skala głośności (16 kroków). Przycisk na dole pokazuje
// bieżący tryb enkodera. Bez RadioText w środku jest nazwa stacji.

namespace {

constexpr int16_t W = TFT_HEIGHT; // po obrocie
constexpr int16_t H = TFT_WIDTH;
constexpr int16_t CW = W - 22; // szerokość treści; prawy pasek = skala głośności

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
constexpr uint16_t C_FREQ = rgb(255, 40, 40); // częstotliwość
constexpr uint16_t C_TUNE = rgb(0, 100, 255); // napis STEREO
constexpr uint16_t C_OFF = rgb(40, 40, 40);

Adafruit_ST7789 tft(&SPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);
GFXcanvas16 *canvas = nullptr;
uint16_t *shown = nullptr; // kopia tego, co jest na ekranie – do wysyłania tylko zmian
bool shownValid = false;
U8G2_FOR_ADAFRUIT_GFX u8f; // teksty RDS w UTF-8 (czcionki z polskimi znakami)

// Czcionki Helvetica "_te" – zawierają Latin Extended (ą ć ę ł ń ó ś ź ż)
const uint8_t *const F_RDS_BIG = u8g2_font_helvR14_te;   // tytuł / nazwa na środku
const uint8_t *const F_RDS_SMALL = u8g2_font_helvR12_te; // nazwa stacji u góry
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

// Tekst UTF-8 (RDS) – x = lewa krawędź, baseline = linia bazowa
int16_t utf8Width(const char *txt, const uint8_t *font) {
  u8f.setFont(font);
  return u8f.getUTF8Width(txt);
}

void utf8At(int16_t x, int16_t baseline, const char *txt, const uint8_t *font,
            uint16_t color) {
  u8f.setFont(font);
  u8f.setForegroundColor(color);
  u8f.drawUTF8(x, baseline, txt);
}

void utf8Centered(int16_t cx, int16_t baseline, const char *txt,
                  const uint8_t *font, uint16_t color) {
  utf8At(cx - utf8Width(txt, font) / 2, baseline, txt, font, color);
}

// Wysyła do ekranu tylko prostokąt obejmujący zmienione piksele.
// Mniej transmisji SPI = mniej zakłóceń przenikających do radia.
void push() {
  uint16_t *buf = canvas->getBuffer();
  int16_t x0 = 0, y0 = 0, x1 = W - 1, y1 = H - 1;
  if (shownValid) {
    x0 = W; y0 = H; x1 = -1; y1 = -1;
    for (int16_t y = 0; y < H; ++y) {
      const uint16_t *a = buf + y * W, *b = shown + y * W;
      if (memcmp(a, b, W * sizeof(uint16_t)) == 0)
        continue;
      if (y < y0) y0 = y;
      y1 = y;
      int16_t l = 0, r = W - 1;
      while (a[l] == b[l]) ++l;
      while (a[r] == b[r]) --r;
      if (l < x0) x0 = l;
      if (r > x1) x1 = r;
    }
    if (y1 < 0)
      return; // nic się nie zmieniło
  }
  const int16_t w = x1 - x0 + 1;
  tft.startWrite();
  tft.setAddrWindow(x0, y0, w, y1 - y0 + 1);
  for (int16_t y = y0; y <= y1; ++y)
    tft.writePixels(buf + y * W + x0, w);
  tft.endWrite();
  for (int16_t y = y0; y <= y1; ++y)
    memcpy(shown + y * W + x0, buf + y * W + x0, w * sizeof(uint16_t));
  shownValid = true;
}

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
  textAt(x, 20, buf, &FreeSansBold12pt7b, C_FREQ);
  x += fw + 4;
  canvas->setFont(&FreeSans9pt7b);
  const int16_t mw = textWidth("MHz");
  textAt(x, 20, "MHz", &FreeSans9pt7b, C_DIM);
  x += mw + 10;

  // Nazwa stacji u góry tylko wtedy, gdy środek zajmuje tytuł
  const int16_t bx = CW - 54; // lewa krawędź napisu STEREO/MONO
  if (s.hasName && hasText) {
    utf8At(x, 20, s.name, F_RDS_SMALL, C_TEXT);
    // Za długa nazwa jest obcinana przed znacznikiem STEREO/MONO
    canvas->fillRect(bx - 4, 0, CW - bx + 4, 25, C_BG);
  }
  // STEREO (niebieski) / MONO (czerwony) – sam napis, bez tła
  {
    const char *st = (s.stereo && !s.forceMono) ? "STEREO" : "MONO";
    const uint16_t col = (s.stereo && !s.forceMono) ? C_TUNE : C_BAD;
    utf8At(CW - 4 - utf8Width(st, u8g2_font_helvB10_tr), 18, st,
           u8g2_font_helvB10_tr, col);
  }

  canvas->drawFastHLine(0, 25, CW, C_LINE);
  canvas->drawFastHLine(0, 51, CW, C_LINE);

  // --- środek: tytuł utworu / nazwa stacji / szukanie ---
  const int16_t midBase = 45;
  if (s.seeking) {
    textCentered(CW / 2, midBase, "Searching...", &FreeSans12pt7b, C_ACTIVE);
  } else if (hasText) {
    const int16_t tw = utf8Width(s.text, F_RDS_BIG);
    if (tw <= CW - 8) {
      utf8Centered(CW / 2, midBase, s.text, F_RDS_BIG, C_TEXT);
    } else {
      // Za długi – przewijanie w pętli (dwie kopie tekstu jedna za drugą)
      scrolling = true;
      scrollPeriod = tw + SCROLL_GAP;
      utf8At(4 - scrollX, midBase, s.text, F_RDS_BIG, C_TEXT);
      utf8At(4 - scrollX + scrollPeriod, midBase, s.text, F_RDS_BIG, C_TEXT);
    }
  } else if (s.hasName) {
    utf8Centered(CW / 2, midBase, s.name, F_RDS_BIG, C_TEXT);
  } else {
    textCentered(CW / 2, midBase - 2, "no RDS", &FreeSans9pt7b, C_DIM);
  }

  // --- dół: siła sygnału (7 słupków), tryby ---
  const uint8_t bars = min<uint8_t>(7, (s.rssi + 5) / 10); // RSSI ~65+ = pełny
  const uint16_t barColor = bars >= 4 ? C_GOOD : (bars >= 2 ? C_WARN : C_BAD);
  for (uint8_t i = 0; i < 7; ++i) {
    int16_t h = 4 + i * 2;
    canvas->fillRect(4 + i * 7, 73 - h, 5, h, i < bars ? barColor : C_OFF);
  }

  // Bieżący tryb enkodera
  const char *modeName = s.mode == UiMode::Tune     ? "Tune"
                         : s.mode == UiMode::Volume ? "Volume"
                                                    : "Search";
  textCentered(168 + 90 / 2, 68, modeName, &FreeSans9pt7b, C_WARN); // pomarańczowy, bez tła

  // --- prawa krawędź: pionowa skala głośności (16 segmentów) ---
  canvas->fillRect(CW, 0, W - CW, H, C_BG); // obcina przewijany tekst
  const int16_t vx = CW + 7, vw = 10, vBottom = 72, vStep = 4;
  const uint16_t vOn = s.mode == UiMode::Volume ? C_ACTIVE : C_TEXT;
  for (uint8_t i = 0; i < 16; ++i) {
    const int16_t y = vBottom - (i + 1) * vStep + 1;
    canvas->fillRect(vx, y, vw, vStep - 1, i < s.volume ? vOn : C_OFF);
  }
  if (s.volume == 0) // wyciszenie: czerwona ramka wokół pustej skali
    canvas->drawRect(vx - 2, vBottom - 16 * vStep - 1, vw + 4, 16 * vStep + 3,
                     C_BAD);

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

  // Słabsze wyjścia na liniach ekranu (~5 mA zamiast ~20 mA): łagodniejsze
  // zbocza = mniej harmonicznych w paśmie FM (trzaski przy rysowaniu)
  for (gpio_num_t p : {gpio_num_t(PIN_TFT_SCK), gpio_num_t(PIN_TFT_MOSI),
                       gpio_num_t(PIN_TFT_CS), gpio_num_t(PIN_TFT_DC)})
    gpio_set_drive_capability(p, GPIO_DRIVE_CAP_0);

  canvas = new GFXcanvas16(W, H);
  shown = (uint16_t *)malloc(W * H * sizeof(uint16_t));
  if (!canvas || !canvas->getBuffer() || !shown) {
    Serial.println("Brak pamieci na bufor ekranu");
    return false;
  }
  canvas->setTextWrap(false);
  u8f.begin(*canvas);
  u8f.setFontMode(1); // przezroczyste tło
  u8f.setFontDirection(0);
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
