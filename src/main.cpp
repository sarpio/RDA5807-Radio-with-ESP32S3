// Odbiornik FM 88–108 MHz
// XIAO ESP32S3 + RDA5807M (RRD-102 V2.0) + TFT ST7789P3 76x284 (SPI) + enkoder
//
// Obsługa:
//   obrót               – zmiana wartości w bieżącym trybie
//   krótkie naciśnięcie – tryb: STROJENIE -> GŁOŚNOŚĆ -> SZUKANIE
//   długie naciśnięcie  – przełącz wymuszone mono
//   naciśnięcie podczas szukania – przerwij szukanie

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_bt.h>

#include "config.h"
#include "Display.h"
#include "RDA5807.h"

using Mode = UiMode;

static RDA5807 radio;
static Preferences prefs;

static Mode    mode       = Mode::Tune;
static uint8_t volume     = DEFAULT_VOLUME;  // 0 = mute, 1..16
static bool    forceMono  = false;
static bool    seekUp     = true;
static uint8_t seekWraps  = 0;
static bool    saveDirty  = false;
static uint32_t lastChangeMs = 0;

// ---------------------------------------------------------------------------
// Enkoder (przerwania + maszyna stanów odporna na drgania styków)
// ---------------------------------------------------------------------------
// Krok jest zaliczany dopiero po przejściu pełnej, poprawnej sekwencji
// i powrocie do stanu spoczynkowego. Drgania jednego styku tylko przełączają
// maszynę między sąsiednimi stanami, więc nie generują fałszywych kroków.
#define ENC_DIR_CW  0x10
#define ENC_DIR_CCW 0x20

#if ENC_STEPS_PER_DETENT == 4
// Pełny cykl (4 zbocza) na klik; spoczynek = 11
enum : uint8_t { R_START, R_CW_FINAL, R_CW_BEGIN, R_CW_NEXT, R_CCW_BEGIN, R_CCW_FINAL, R_CCW_NEXT };
static const uint8_t encTable[7][4] = {
    /* R_START     */ {R_START,    R_CW_BEGIN,  R_CCW_BEGIN, R_START},
    /* R_CW_FINAL  */ {R_CW_NEXT,  R_START,     R_CW_FINAL,  R_START | ENC_DIR_CW},
    /* R_CW_BEGIN  */ {R_CW_NEXT,  R_CW_BEGIN,  R_START,     R_START},
    /* R_CW_NEXT   */ {R_CW_NEXT,  R_CW_BEGIN,  R_CW_FINAL,  R_START},
    /* R_CCW_BEGIN */ {R_CCW_NEXT, R_START,     R_CCW_BEGIN, R_START},
    /* R_CCW_FINAL */ {R_CCW_NEXT, R_CCW_FINAL, R_START,     R_START | ENC_DIR_CCW},
    /* R_CCW_NEXT  */ {R_CCW_NEXT, R_CCW_FINAL, R_CCW_BEGIN, R_START},
};
#elif ENC_STEPS_PER_DETENT == 2
// Pół cyklu (2 zbocza) na klik; spoczynek = 11 lub 00
enum : uint8_t { R_START, R_CCW_BEGIN, R_CW_BEGIN, R_START_M, R_CW_BEGIN_M, R_CCW_BEGIN_M };
static const uint8_t encTable[6][4] = {
    /* R_START       */ {R_START_M,               R_CW_BEGIN,    R_CCW_BEGIN,   R_START},
    /* R_CCW_BEGIN   */ {R_START_M | ENC_DIR_CCW, R_START,       R_CCW_BEGIN,   R_START},
    /* R_CW_BEGIN    */ {R_START_M | ENC_DIR_CW,  R_CW_BEGIN,    R_START,       R_START},
    /* R_START_M     */ {R_START_M,               R_CCW_BEGIN_M, R_CW_BEGIN_M,  R_START},
    /* R_CW_BEGIN_M  */ {R_START_M,               R_START_M,     R_CW_BEGIN_M,  R_START | ENC_DIR_CW},
    /* R_CCW_BEGIN_M */ {R_START_M,               R_CCW_BEGIN_M, R_START_M,     R_START | ENC_DIR_CCW},
};
#else
#error "ENC_STEPS_PER_DETENT musi byc 2 lub 4"
#endif

static volatile int32_t encCount = 0;
static uint8_t encState = R_START;
static portMUX_TYPE encMux = portMUX_INITIALIZER_UNLOCKED;

static void IRAM_ATTR encIsr() {
    portENTER_CRITICAL_ISR(&encMux);
    uint8_t pins = (digitalRead(PIN_ENC_DT) << 1) | digitalRead(PIN_ENC_CLK);
    encState = encTable[encState & 0x0F][pins];
    if (encState & ENC_DIR_CW) encCount = encCount + 1;
    else if (encState & ENC_DIR_CCW) encCount = encCount - 1;
    portEXIT_CRITICAL_ISR(&encMux);
}

// Zwraca liczbę "kliknięć" od ostatniego wywołania (ze znakiem).
static int32_t encReadDetents() {
    portENTER_CRITICAL(&encMux);
    int32_t det = encCount;
    encCount = 0;
    portEXIT_CRITICAL(&encMux);
    return ENC_REVERSE ? -det : det;
}

// ---------------------------------------------------------------------------
// Przycisk
// ---------------------------------------------------------------------------
enum class BtnEvent : uint8_t { None, Short, Long };

static BtnEvent pollButton() {
    static bool stable = HIGH, lastRead = HIGH, longFired = false;
    static uint32_t changeMs = 0, pressMs = 0;
    uint32_t now = millis();
    bool r = digitalRead(PIN_ENC_SW);

    if (r != lastRead) { lastRead = r; changeMs = now; }
    if (now - changeMs >= BTN_DEBOUNCE_MS && r != stable) {
        stable = r;
        if (stable == LOW) {
            pressMs = now;
            longFired = false;
        } else if (!longFired) {
            return BtnEvent::Short;
        }
    }
    if (stable == LOW && !longFired && now - pressMs >= BTN_LONG_MS) {
        longFired = true;
        return BtnEvent::Long;
    }
    return BtnEvent::None;
}

// ---------------------------------------------------------------------------
// Wyświetlacz
// ---------------------------------------------------------------------------
static void render() {
    UiState st;
    memset(&st, 0, sizeof(st));  // zerowe wypełnienie – stan porównywany przez memcmp
    st.freqKhz   = radio.frequency();
    st.rssi      = radio.rssi();
    st.volume    = volume;
    st.mode      = mode;
    st.stereo    = radio.stereo();
    st.forceMono = forceMono;
    st.seeking   = radio.seeking();
    st.hasName   = radio.hasStationName();
    if (st.hasName) {
        // nazwa RDS bez spacji na końcu
        memcpy(st.name, radio.stationName(), 8);
        for (int i = 7; i >= 0 && st.name[i] == ' '; --i) st.name[i] = 0;
    }
    if (!st.seeking) strlcpy(st.text, radio.radioText(), sizeof(st.text));

    static char lastText[65] = "";
    if (strcmp(lastText, st.text) != 0) {
        strlcpy(lastText, st.text, sizeof(lastText));
        if (st.text[0]) Serial.printf("RT: %s\n", st.text);
    }
    Display::show(st);
}

// ---------------------------------------------------------------------------
// Radio / ustawienia
// ---------------------------------------------------------------------------
static void markChanged() {
    saveDirty = true;
    lastChangeMs = millis();
}

static void applyVolume() {
    radio.setMute(volume == 0);
    if (volume > 0) radio.setVolume(volume - 1);
}

static void saveSettings() {
    prefs.putUInt("freq", radio.frequency());
    prefs.putUChar("vol", volume);
    prefs.putBool("mono", forceMono);
    saveDirty = false;
    Serial.printf("Zapisano: %.2f MHz, vol %u\n", radio.frequency() / 1000.0, volume);
}

static void startUserSeek(bool up) {
    seekUp = up;
    seekWraps = 0;
    radio.startSeek(up);
}

static void handleSeekWrap() {
    bool found;
    if (!radio.pollSeek(found)) return;

    // Układ szuka w paśmie 87–108 MHz; wynik poniżej 88 MHz traktujemy jak brak stacji
    bool inRange = radio.frequency() >= RDA5807::FREQ_MIN;
    if ((!found || !inRange) && seekWraps < 1) {
        // Dojechano do końca pasma – zawiń na drugi koniec i szukaj dalej
        seekWraps++;
        radio.setFrequency(seekUp ? RDA5807::FREQ_MIN : RDA5807::FREQ_MAX);
        radio.startSeek(seekUp);
        return;
    }
    if (!inRange) {
        radio.setFrequency(RDA5807::FREQ_MIN);
        found = false;
    }
    Serial.printf("Szukanie: %.2f MHz %s\n", radio.frequency() / 1000.0,
                  found ? "(stacja)" : "(brak)");
    markChanged();
}

// Diagnostyka magistrali radia: stan linii (bez pull-upów wewnętrznych) + skan
static void i2cDiag() {
    Wire1.end();
    pinMode(PIN_RADIO_SDA, INPUT);
    pinMode(PIN_RADIO_SCL, INPUT);
    delay(2);
    Serial.printf("  SDA=%d SCL=%d (powinno byc 1 1 – pull-upy do 3V3)\n",
                  digitalRead(PIN_RADIO_SDA), digitalRead(PIN_RADIO_SCL));
    pinMode(PIN_RADIO_SDA, INPUT_PULLUP);
    pinMode(PIN_RADIO_SCL, INPUT_PULLUP);
    delay(2);
    Serial.printf("  z wewn. pull-up: SDA=%d SCL=%d (0 = linia zwarta/sciagana do GND)\n",
                  digitalRead(PIN_RADIO_SDA), digitalRead(PIN_RADIO_SCL));
    Wire1.begin(PIN_RADIO_SDA, PIN_RADIO_SCL, I2C_CLOCK_HZ);
    Serial.print("  Skan I2C radia:");
    uint8_t n = 0;
    for (uint8_t a = 1; a < 127; ++a) {
        Wire1.beginTransmission(a);
        if (Wire1.endTransmission() == 0) { Serial.printf(" 0x%02X", a); ++n; }
    }
    Serial.println(n ? "" : " brak urzadzen");
}

void setup() {
    Serial.begin(115200);
    // Bez czekania na komputer: gdy nikt nie czyta portu USB, wydruki nie mogą
    // blokować pętli (inaczej giną krótkie naciśnięcia przycisku)
    Serial.setTxTimeoutMs(0);
    delay(1500);  // czas na otwarcie portu USB CDC
    Serial.println("\n=== Radio FM start ===");

    // WiFi i Bluetooth wyłączone, żeby nie zakłócały odbioru
    WiFi.mode(WIFI_OFF);
    btStop();
    esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);

    pinMode(PIN_ENC_CLK, INPUT_PULLUP);
    pinMode(PIN_ENC_DT, INPUT_PULLUP);
    pinMode(PIN_ENC_SW, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), encIsr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), encIsr, CHANGE);

    // TFT na SPI, RDA5807M na magistrali I2C Wire1
    if (!Display::begin()) Serial.println("Blad inicjalizacji TFT");
    Wire1.begin(PIN_RADIO_SDA, PIN_RADIO_SCL, I2C_CLOCK_HZ);

    while (!radio.begin(Wire1, DEEMPHASIS_50US)) {
        Serial.println("Brak RDA5807M na I2C (0x11)");
        i2cDiag();
        Display::message("Brak RDA5807M", "Sprawdz I2C (D4/D5)");
        delay(1000);
    }

    prefs.begin("radio", false);
    uint32_t freq = prefs.getUInt("freq", DEFAULT_FREQ_KHZ);
    if (freq < RDA5807::FREQ_MIN || freq > RDA5807::FREQ_MAX) freq = DEFAULT_FREQ_KHZ;
    volume = min<uint8_t>(16, prefs.getUChar("vol", DEFAULT_VOLUME));
    forceMono = prefs.getBool("mono", false);

    radio.setMono(forceMono);
    applyVolume();
    radio.setFrequency(freq);
    radio.updateStatus();
    Serial.printf("Start: %.2f MHz, vol %u\n", freq / 1000.0, volume);
    render();
}

void loop() {
    static uint32_t lastDetentMs = 0, lastStatusMs = 0, lastRdsMs = 0, lastRenderMs = 0;
    static int8_t lastDir = 0;
    static uint8_t fastRun = 0;
    uint32_t now = millis();

    // --- przycisk ---
    switch (pollButton()) {
        case BtnEvent::Short:
            if (radio.seeking()) {
                radio.abortSeek();
                markChanged();
            } else {
                mode = Mode((uint8_t(mode) + 1) % 3);
            }
            Serial.printf("BTN: krotko -> tryb %s\n",
                          mode == Mode::Tune ? "STROJENIE" : mode == Mode::Volume ? "GLOSNOSC" : "SZUKANIE");
            break;
        case BtnEvent::Long:
            forceMono = !forceMono;
            radio.setMono(forceMono);
            markChanged();
            Serial.printf("BTN: dlugo -> mono %s\n", forceMono ? "wl." : "wyl.");
            break;
        default: break;
    }

    // --- enkoder ---
    int32_t det = encReadDetents();
    if (det != 0) {
        // Szybkie strojenie dopiero po kilku szybkich klikach w tym samym kierunku
        int8_t dir = det > 0 ? 1 : -1;
        if (dir == lastDir && (now - lastDetentMs) < ENC_FAST_MS) {
            if (fastRun < 255) fastRun++;
        } else {
            fastRun = 0;
        }
        bool fast = fastRun >= 3;
        Serial.printf("ENC: det=%ld  odstep=%lu ms%s\n", (long)det,
                      (unsigned long)(now - lastDetentMs), fast ? "  (szybko)" : "");
        lastDir = dir;
        lastDetentMs = now;
        switch (mode) {
            case Mode::Tune: {
                if (radio.seeking()) radio.abortSeek();
                int32_t step = RDA5807::STEP * (fast ? ENC_FAST_MULT : 1);
                int32_t f = int32_t(radio.frequency()) + det * step;
                // zawijanie w pełnym zakresie
                if (f > int32_t(RDA5807::FREQ_MAX)) f = RDA5807::FREQ_MIN;
                if (f < int32_t(RDA5807::FREQ_MIN)) f = RDA5807::FREQ_MAX;
                radio.setFrequency(f);
                Serial.printf("     -> %.2f MHz\n", radio.frequency() / 1000.0);
                markChanged();
                break;
            }
            case Mode::Volume:
                volume = constrain(int(volume) + det, 0, 16);
                applyVolume();
                markChanged();
                break;
            case Mode::Seek:
                if (!radio.seeking()) startUserSeek(det > 0);
                break;
        }
    }

    // --- radio ---
    if (radio.seeking()) {
        handleSeekWrap();
    } else {
        if (now - lastStatusMs >= 300) {
            lastStatusMs = now;
            radio.updateStatus();
        }
        static uint32_t lastLogMs = 0;
        if (now - lastLogMs >= 5000) {
            lastLogMs = now;
            Serial.printf("%.2f MHz  RSSI %u  %s  stacja:%s  RDS:%s  vol %u\n",
                          radio.frequency() / 1000.0, radio.rssi(),
                          radio.stereo() ? "ST" : "MO", radio.isStation() ? "tak" : "nie",
                          radio.hasStationName() ? radio.stationName() : "-", volume);
            radio.dumpRegs(Serial);
        }
        if (now - lastRdsMs >= 40) {
            lastRdsMs = now;
            radio.pollRds();
        }
    }

    if (now - lastRenderMs >= 50) {
        lastRenderMs = now;
        render();
    }

    if (saveDirty && !radio.seeking() && now - lastChangeMs >= SAVE_DELAY_MS) saveSettings();

    delay(2);
}
