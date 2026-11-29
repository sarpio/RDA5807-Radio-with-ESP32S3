# Odbiornik FM 88–108 MHz — XIAO ESP32S3 + RDA5807M + TFT ST7789P3 76×284

## Połączenia

### RDA5807M (RRD-102 V2.0) — magistrala `Wire1`

| RRD-102      | XIAO ESP32S3 |
|--------------|--------------|
| VCC (5)      | 3V3          |
| SDA (1)      | D4 (GPIO5)   |
| SCL (2)      | D5 (GPIO6)   |
| GND (6)      | GND          |

- Pull-upy 2× 4,7 kΩ z SDA i SCL do 3V3.
- Audio: LOUT (7) / ROUT (8) przez 2× 220 µF do jacka 3,5 mm, masa jacka do GND.
- Antena: drut ok. 75 cm do ANT (10).

### TFT ST7789P3 76×284 (SPI)

| TFT | XIAO ESP32S3 |
|-----|--------------|
| SCL | D8 (GPIO7)   |
| SDA | D10 (GPIO9)  |
| RST | D3 (GPIO4)   |
| DC  | D2 (GPIO3)   |
| CS  | D1 (GPIO2)   |
| BL  | D0 (GPIO1)   |
| VCC | 3V3          |
| GND | GND          |

- Ekran pracuje poziomo (`TFT_ROTATION` 1 lub 3). Jeśli kolory są w negatywie, ustaw `TFT_INVERT 0`.
- Test samego ekranu: `pio run -e tft_test -t upload`.

### Enkoder

| Enkoder | XIAO ESP32S3 |
|---------|--------------|
| +       | 3V3          |
| CLK     | D9 (GPIO8)   |
| DT      | D7 (GPIO44)  |
| SW      | D6 (GPIO43)  |
| GND     | GND          |

Piny zmienia się w `include/config.h`.

## Obsługa

| Akcja                   | Działanie                                     |
|-------------------------|-----------------------------------------------|
| obrót                   | strojenie co 100 kHz (szybki obrót: 1 MHz) / głośność / szukanie w górę-w dół |
| krótkie naciśnięcie     | tryb: strojenie → głośność → szukanie         |
| długie naciśnięcie      | wymuszone mono wł./wył.                       |
| naciśnięcie w trakcie szukania | przerwanie szukania                    |

Częstotliwość, głośność i mono zapisują się w NVS 3 s po ostatniej zmianie.
