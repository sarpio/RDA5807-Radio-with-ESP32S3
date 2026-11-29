#include "RDA5807.h"

namespace {
constexpr uint8_t I2C_ADDR = 0x11;  // tryb dostępu swobodnego

// REG 0x02
constexpr uint16_t R02_DHIZ       = 1u << 15;
constexpr uint16_t R02_DMUTE      = 1u << 14;  // 1 = dźwięk włączony
constexpr uint16_t R02_MONO       = 1u << 13;
constexpr uint16_t R02_BASS       = 1u << 12;
constexpr uint16_t R02_SEEKUP     = 1u << 9;
constexpr uint16_t R02_SEEK       = 1u << 8;
constexpr uint16_t R02_SKMODE     = 1u << 7;   // 1 = stop na granicy pasma
constexpr uint16_t R02_RDS_EN     = 1u << 3;
constexpr uint16_t R02_NEW_METHOD = 1u << 2;
constexpr uint16_t R02_SOFT_RESET = 1u << 1;
constexpr uint16_t R02_ENABLE     = 1u << 0;
// REG 0x03
constexpr uint16_t R03_TUNE       = 1u << 4;
// SPACE[1:0]: 00 = 100 kHz, 01 = 200 kHz, 10 = 50 kHz, 11 = 25 kHz
constexpr uint16_t R03_SPACE      = 0b10;      // 50 kHz – musi pasować do STEP
// REG 0x04
constexpr uint16_t R04_DE         = 1u << 11;  // 1 = 50 us
constexpr uint16_t R04_SOFTMUTE   = 1u << 9;
// REG 0x07: TH_SOFRBLEND=10000, SOFTBLEND_EN=1
constexpr uint16_t R07_VALUE      = 0x4002;
// REG 0x0A
constexpr uint16_t R0A_RDSR       = 1u << 15;
constexpr uint16_t R0A_STC        = 1u << 14;
constexpr uint16_t R0A_SF         = 1u << 13;

// Znak RDS (tablica EBU G0, IEC 62106 zał. E) -> kod Unicode.
// Znaki spoza zakresu czcionki (alfa, pi, euro, strzałki) zastąpione ASCII.
const uint16_t RDS_HI[128] = {
    // 0x80: á à é è í ì ó ò ú ù Ñ Ç Ş ß ¡ Ĳ
    0xE1, 0xE0, 0xE9, 0xE8, 0xED, 0xEC, 0xF3, 0xF2, 0xFA, 0xF9, 0xD1, 0xC7, 0x15E, 0xDF, 0xA1, 0x132,
    // 0x90: â ä ê ë î ï ô ö û ü ñ ç ş ğ ı ĳ
    0xE2, 0xE4, 0xEA, 0xEB, 0xEE, 0xEF, 0xF4, 0xF6, 0xFB, 0xFC, 0xF1, 0xE7, 0x15F, 0x11F, 0x131, 0x133,
    // 0xA0: ª α © ‰ Ğ ě ň ő π € £ $ ← ↑ → ↓
    0xAA, 'a', 0xA9, '%', 0x11E, 0x11B, 0x148, 0x151, 'p', 'E', 0xA3, '$', '<', '^', '>', 'v',
    // 0xB0: º ¹ ² ³ ± İ ń ű µ ¿ ÷ ° ¼ ½ ¾ §
    0xBA, 0xB9, 0xB2, 0xB3, 0xB1, 0x130, 0x144, 0x171, 0xB5, 0xBF, 0xF7, 0xB0, 0xBC, 0xBD, 0xBE, 0xA7,
    // 0xC0: Á À É È Í Ì Ó Ò Ú Ù Ř Č Š Ž Đ Ŀ
    0xC1, 0xC0, 0xC9, 0xC8, 0xCD, 0xCC, 0xD3, 0xD2, 0xDA, 0xD9, 0x158, 0x10C, 0x160, 0x17D, 0x110, 0x13F,
    // 0xD0: Â Ä Ê Ë Î Ï Ô Ö Û Ü ř č š ž đ ŀ
    0xC2, 0xC4, 0xCA, 0xCB, 0xCE, 0xCF, 0xD4, 0xD6, 0xDB, 0xDC, 0x159, 0x10D, 0x161, 0x17E, 0x111, 0x140,
    // 0xE0: Ã Å Æ Œ ŷ Ý Õ Ø Þ Ŋ Ŕ Ć Ś Ź Ŧ ð
    0xC3, 0xC5, 0xC6, 0x152, 0x177, 0xDD, 0xD5, 0xD8, 0xDE, 0x14A, 0x154, 0x106, 0x15A, 0x179, 0x166, 0xF0,
    // 0xF0: ã å æ œ ŵ ý õ ø þ ŋ ŕ ć ś ź ŧ (0xFF nieużywany)
    0xE3, 0xE5, 0xE6, 0x153, 0x175, 0xFD, 0xF5, 0xF8, 0xFE, 0x14B, 0x155, 0x107, 0x15B, 0x17A, 0x167, ' ',
};

uint16_t rdsToUnicode(uint8_t c) {
    if (c >= 0x20 && c <= 0x7E) return c;
    if (c >= 0x80) return RDS_HI[c - 0x80];
    return ' ';
}

// Dopisuje znak w UTF-8 (kody < 0x800), pilnując miejsca na '\0'
void putUtf8(char *out, uint8_t &len, uint8_t cap, uint16_t cp) {
    if (cp < 0x80) {
        if (len + 1 < cap) out[len++] = char(cp);
    } else if (len + 2 < cap) {
        out[len++] = char(0xC0 | (cp >> 6));
        out[len++] = char(0x80 | (cp & 0x3F));
    }
}

// Surowy tekst RDS -> UTF-8 bez spacji na brzegach i bez podwójnych spacji
void rdsToUtf8(const uint8_t *raw, uint8_t n, char *out, uint8_t cap) {
    uint8_t len = 0;
    bool space = true;
    for (uint8_t i = 0; i < n && raw[i] != 0x0D; ++i) {
        uint16_t cp = rdsToUnicode(raw[i]);
        if (cp == ' ') {
            if (space) continue;
            space = true;
        } else {
            space = false;
        }
        putUtf8(out, len, cap, cp);
    }
    while (len > 0 && out[len - 1] == ' ') --len;
    out[len] = '\0';
}

// Wypisuje kody spoza ASCII – do rozpoznania, jak stacja koduje polskie litery
void logNonAscii(const char *what, const uint8_t *raw, uint8_t n) {
    bool any = false;
    for (uint8_t i = 0; i < n && raw[i] != 0x0D; ++i) {
        if (raw[i] >= 0x20 && raw[i] <= 0x7E) continue;
        if (!any) Serial.printf("RDS %s, kody spoza ASCII:", what);
        any = true;
        Serial.printf(" [%u]=%02X", i, raw[i]);
    }
    if (any) Serial.println();
}
}  // namespace

void RDA5807::writeReg(uint8_t reg, uint16_t val) {
    _wire->beginTransmission(I2C_ADDR);
    _wire->write(reg);
    _wire->write(uint8_t(val >> 8));
    _wire->write(uint8_t(val & 0xFF));
    _wire->endTransmission();
}

uint16_t RDA5807::readReg(uint8_t reg) {
    _wire->beginTransmission(I2C_ADDR);
    _wire->write(reg);
    _wire->endTransmission(false);
    if (_wire->requestFrom(I2C_ADDR, (uint8_t)2) != 2) return 0;
    uint16_t hi = _wire->read();
    return (hi << 8) | _wire->read();
}

bool RDA5807::begin(TwoWire &wire, bool deemphasis50us) {
    _wire = &wire;
    _wire->beginTransmission(I2C_ADDR);
    if (_wire->endTransmission() != 0) return false;

    writeReg(0x02, R02_SOFT_RESET | R02_ENABLE);
    delay(50);
    _reg02 = R02_DHIZ | R02_DMUTE | R02_RDS_EN | R02_NEW_METHOD | R02_ENABLE;
    writeReg(0x02, _reg02);
    delay(100);  // stabilizacja kwarcu 32.768 kHz

    writeReg(0x04, R04_SOFTMUTE | (deemphasis50us ? R04_DE : 0));
    // INT_MODE=1, SEEKTH=8, LNA_PORT_SEL=10, LNA_ICSEL=00, VOLUME=8
    _reg05 = 0x8880 | 8;
    writeReg(0x05, _reg05);
    writeReg(0x07, R07_VALUE);
    return true;
}

uint32_t RDA5807::chanToFreq(uint16_t chan) const {
    return BAND_BASE + uint32_t(chan) * STEP;
}

void RDA5807::setFrequency(uint32_t khz) {
    if (_seeking) abortSeek();
    khz = constrain(khz, FREQ_MIN, FREQ_MAX);
    khz = FREQ_MIN + ((khz - FREQ_MIN + STEP / 2) / STEP) * STEP;

    uint16_t chan = (khz - BAND_BASE) / STEP;
    // BAND = 00 (87–108 MHz)
    writeReg(0x03, uint16_t(chan << 6) | R03_TUNE | R03_SPACE);

    uint32_t t0 = millis();
    while (!(readReg(0x0A) & R0A_STC) && millis() - t0 < 250) delay(5);

    _freq = khz;
    resetRds();
}

void RDA5807::setVolume(uint8_t vol) {
    _reg05 = (_reg05 & 0xFFF0) | (vol & 0x0F);
    writeReg(0x05, _reg05);
}

void RDA5807::setMute(bool mute) {
    _reg02 = mute ? (_reg02 & ~R02_DMUTE) : (_reg02 | R02_DMUTE);
    writeReg(0x02, _reg02);
}

void RDA5807::setMono(bool mono) {
    _reg02 = mono ? (_reg02 | R02_MONO) : (_reg02 & ~R02_MONO);
    writeReg(0x02, _reg02);
}

void RDA5807::setBass(bool bass) {
    _reg02 = bass ? (_reg02 | R02_BASS) : (_reg02 & ~R02_BASS);
    writeReg(0x02, _reg02);
}

void RDA5807::startSeek(bool up) {
    _reg02 = (_reg02 | R02_SEEK | R02_SKMODE);
    _reg02 = up ? (_reg02 | R02_SEEKUP) : (_reg02 & ~R02_SEEKUP);
    writeReg(0x02, _reg02);
    _seeking = true;
    resetRds();
}

bool RDA5807::pollSeek(bool &found) {
    if (!_seeking) return false;
    uint16_t r0a = readReg(0x0A);
    _r0a = r0a;
    _freq = chanToFreq(r0a & 0x03FF);  // bieżąca częstotliwość w trakcie szukania
    if (!(r0a & R0A_STC)) return false;

    _reg02 &= ~R02_SEEK;
    writeReg(0x02, _reg02);
    _seeking = false;
    found = !(r0a & R0A_SF);
    return true;
}

void RDA5807::abortSeek() {
    _reg02 &= ~R02_SEEK;
    writeReg(0x02, _reg02);
    _seeking = false;
    _freq = chanToFreq(readReg(0x0A) & 0x03FF);
}

void RDA5807::updateStatus() {
    _r0a = readReg(0x0A);
    _r0b = readReg(0x0B);
}

void RDA5807::resetRds() {
    memset(_psRaw, ' ', sizeof(_psRaw));
    memset(_psCand, 0, sizeof(_psCand));
    _ps[0] = '\0';
    _psMask = 0;
    _rt[0] = '\0';
    memset(_rtBuf, ' ', sizeof(_rtBuf));
    memset(_rtCand, 0, sizeof(_rtCand));
    _rtMask = 0;
    _rtEnd = -1;
    _rtAB = -1;
}

void RDA5807::pollRds() {
    if (_seeking) return;
    if (!(readReg(0x0A) & R0A_RDSR)) return;

    uint16_t r0b = readReg(0x0B);
    if (r0b & (1u << 4)) return;      // ABCD_E = 1 -> tryb RBDS/E, pomijamy
    if ((r0b & 0x03) != 0) return;    // BLERB: blok B musi być bez błędów

    uint16_t blockB = readReg(0x0D);
    uint16_t blockC = readReg(0x0E);
    uint16_t blockD = readReg(0x0F);

    uint8_t groupType = blockB >> 12;
    if (groupType == 2) {             // grupa 2A/2B: RadioText (tytuł utworu itp.)
        handleRadioText(blockB, blockC, blockD);
        return;
    }
    if (groupType != 0) return;       // grupa 0A/0B: nazwa stacji (PS)

    uint8_t seg = blockB & 0x03;
    const uint8_t c[2] = {uint8_t(blockD >> 8), uint8_t(blockD & 0xFF)};

    // Akceptuj segment dopiero po dwukrotnym identycznym odbiorze
    if (_psCand[seg * 2] == c[0] && _psCand[seg * 2 + 1] == c[1] &&
        (_psRaw[seg * 2] != c[0] || _psRaw[seg * 2 + 1] != c[1] || !(_psMask & (1u << seg)))) {
        _psRaw[seg * 2]     = c[0];
        _psRaw[seg * 2 + 1] = c[1];
        _psMask |= 1u << seg;
        if (_psMask == 0x0F) {
            rdsToUtf8(_psRaw, 8, _ps, sizeof(_ps));
            logNonAscii("PS", _psRaw, 8);
        }
    }
    _psCand[seg * 2]     = c[0];
    _psCand[seg * 2 + 1] = c[1];
}

void RDA5807::handleRadioText(uint16_t blockB, uint16_t blockC, uint16_t blockD) {
    const bool versionB = blockB & (1u << 11);  // 2B: 2 znaki/segment, 2A: 4 znaki
    const int8_t ab = (blockB >> 4) & 1;
    const uint8_t seg = blockB & 0x0F;

    if (ab != _rtAB) {
        // Nowy tekst – zbieramy od zera; poprzedni zostaje na ekranie do czasu skompletowania
        _rtAB = ab;
        memset(_rtBuf, ' ', sizeof(_rtBuf));
        memset(_rtCand, 0, sizeof(_rtCand));
        _rtMask = 0;
        _rtEnd = -1;
    }

    const uint8_t n = versionB ? 2 : 4;
    uint8_t c[4];
    if (versionB) {
        c[0] = blockD >> 8; c[1] = blockD & 0xFF;
    } else {
        c[0] = blockC >> 8; c[1] = blockC & 0xFF;
        c[2] = blockD >> 8; c[3] = blockD & 0xFF;
    }

    // Segment przyjmujemy dopiero po dwóch identycznych odbiorach
    // (układ nie podaje błędów bloków C/D)
    uint8_t *cand = &_rtCand[seg * n];
    const bool confirmed = memcmp(cand, c, n) == 0;
    memcpy(cand, c, n);
    if (!confirmed) return;

    memcpy(&_rtBuf[seg * n], c, n);
    _rtMask |= 1u << seg;
    if (memchr(c, 0x0D, n)) {
        if (_rtEnd < 0 || seg < _rtEnd) _rtEnd = seg;
    } else if (seg == _rtEnd) {
        _rtEnd = -1;  // tekst się wydłużył
    }

    const uint8_t last = _rtEnd >= 0 ? _rtEnd : 15;
    const uint16_t need = last == 15 ? 0xFFFF : uint16_t((1u << (last + 1)) - 1);
    if ((_rtMask & need) == need) publishRadioText(versionB);
}

void RDA5807::publishRadioText(bool versionB) {
    const uint8_t maxLen = versionB ? 32 : 64;
    char tmp[sizeof(_rt)];
    rdsToUtf8(_rtBuf, maxLen, tmp, sizeof(tmp));
    if (strcmp(tmp, _rt) == 0) return;
    strcpy(_rt, tmp);
    logNonAscii("RT", _rtBuf, maxLen);
}

void RDA5807::dumpRegs(Print &out) {
    out.print("REG:");
    for (uint8_t r = 0x00; r <= 0x0B; ++r) out.printf(" %02X=%04X", r, readReg(r));
    out.println();
}
