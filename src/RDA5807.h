#pragma once
#include <Arduino.h>
#include <Wire.h>

// Minimalny sterownik RDA5807M (dostęp swobodny do rejestrów, adres I2C 0x11).
// Zakres 88–108 MHz w paśmie 0 układu (87–108 MHz, US/Europa).
class RDA5807 {
public:
    static constexpr uint32_t FREQ_MIN  = 88000;   // kHz
    static constexpr uint32_t FREQ_MAX  = 108000;  // kHz
    static constexpr uint32_t BAND_BASE = 87000;   // początek pasma 0 układu (kanał 0)
    static constexpr uint32_t STEP      = 50;      // kHz (raster 50 kHz, SPACE = 10)

    bool begin(TwoWire &wire = Wire, bool deemphasis50us = true);

    void setFrequency(uint32_t khz);
    uint32_t frequency() const { return _freq; }

    void setVolume(uint8_t vol);  // 0..15
    void setMute(bool mute);
    void setMono(bool mono);
    void setBass(bool bass);

    // Wyszukiwanie w obrębie bieżącego pasma, zatrzymuje się na granicy pasma.
    void startSeek(bool up);
    // true gdy zakończone; found = false gdy dojechano do granicy bez stacji.
    bool pollSeek(bool &found);
    void abortSeek();
    bool seeking() const { return _seeking; }

    void updateStatus();
    uint8_t rssi() const { return _r0b >> 9; }          // 0..127
    bool stereo() const { return _r0a & (1u << 10); }
    bool isStation() const { return _r0b & (1u << 8); }

    void dumpRegs(Print &out);
    void pollRds();
    // Teksty RDS w UTF-8 (z polskimi znakami), bez spacji na brzegach
    bool hasStationName() const { return _psMask == 0x0F; }
    const char *stationName() const { return _ps; }
    // RadioText (RDS grupa 2A/2B) – zwykle "Wykonawca - Tytuł"; pusty, gdy brak
    bool hasRadioText() const { return _rt[0] != '\0'; }
    const char *radioText() const { return _rt; }

private:
    void writeReg(uint8_t reg, uint16_t val);
    uint16_t readReg(uint8_t reg);
    uint32_t chanToFreq(uint16_t chan) const;
    void resetRds();
    void handleRadioText(uint16_t blockB, uint16_t blockC, uint16_t blockD);
    void publishRadioText(bool versionB);

    TwoWire *_wire = nullptr;
    uint16_t _reg02 = 0;
    uint16_t _reg05 = 0;
    uint32_t _freq = 0;
    bool     _seeking = false;
    uint16_t _r0a = 0, _r0b = 0;

    char    _ps[17] = "";    // nazwa stacji (UTF-8)
    uint8_t _psRaw[8];       // surowe bajty RDS
    uint8_t _psCand[8];
    uint8_t _psMask = 0;

    char     _rt[129] = "";   // gotowy tekst (UTF-8, do 64 znaków)
    uint8_t  _rtBuf[64];      // odbierany tekst (surowe bajty RDS)
    uint8_t  _rtCand[64];     // poprzedni odbiór segmentów – do potwierdzania
    uint16_t _rtMask = 0;     // potwierdzone segmenty 0..15
    int8_t   _rtEnd = -1;     // segment z końcem tekstu (0x0D), -1 = brak
    int8_t   _rtAB = -1;      // flaga A/B – zmiana oznacza nowy tekst
};
