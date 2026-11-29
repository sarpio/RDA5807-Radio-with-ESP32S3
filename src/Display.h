#pragma once
#include <Arduino.h>

// Wyświetlacz TFT ST7789P3 76x284 pracujący poziomo (284x76).
// Cała klatka rysowana jest w buforze RAM (GFXcanvas16, ~43 kB) i wysyłana
// w jednym kawałku, tylko gdy coś się zmieni – bez migotania.

enum class UiMode : uint8_t { Tune, Volume, Seek };

struct UiState {
    uint32_t freqKhz;
    uint8_t  rssi;
    uint8_t  volume;  // 0 = mute, 1..16
    UiMode   mode;
    bool     stereo;
    bool     forceMono;
    bool     seeking;
    bool     hasName;
    char     name[17];  // nazwa stacji (UTF-8)
    char     text[129]; // RadioText (UTF-8), "" = brak
};

namespace Display {
bool begin();
void show(const UiState &s);                       // rysuje tylko przy zmianie stanu
void message(const char *line1, const char *line2); // komunikat (np. błąd)
}
