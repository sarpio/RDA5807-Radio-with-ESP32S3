# Odbiornik FM 88–108 MHz — XIAO ESP32S3 + RDA5807M + TFT ST7789P3 76×284

Radio FM z RDS (nazwa stacji i RadioText – tytuł utworu, z polskimi znakami),
sterowane jednym enkoderem z przyciskiem.

## Schemat

```
                                   3V3
                                    │
                             ┌──────┴──────┐
                            ┌┴┐           ┌┴┐
                     4,7 kΩ │ │    4,7 kΩ │ │
                            └┬┘           └┬┘
                             │             │
 ┌──────────────────┐        │             │     ┌─────────────────────┐
 │   XIAO ESP32S3   │        │             │     │  RDA5807M (RRD-102) │
 │                  │        │             │     │                     │
 │       D4 (GPIO5) ├────────●─────────────┼─────┤ SDA (1)             │
 │       D5 (GPIO6) ├──────────────────────●─────┤ SCL (2)             │
 │                  │                            │             VCC (5) ├──┬─────┬── 3V3
 │                  │                            │                     │  │     │
 │                  │                            │                     │ ═╪═   ═╪═
 │                  │                            │                     │ 100nF 10µF
 │                  │                            │                     │  │     │
 │                  │                            │             GND (6) ├──┴─────┴── GND
 │                  │                            │                     │
 │                  │                            │             ANT (10)├── drut ~75 cm
 │                  │                            │  LOUT (7)  ROUT (8) │
 │                  │                            └─────┬─────────┬─────┘
 │                  │                                ═╪═ 220µF ═╪═ 220µF
 │                  │                                  │  (+ do   │
 │                  │                                  │  RDA)    │
 │                  │                                  L  jack    R    masa jacka ── GND
 │                  │                                    3,5 mm
 │                  │
 │                  │      47 Ω                  ┌─────────────────────┐
 │       D8 (GPIO7) ├──────/\/\/\────────────────┤ SCL                 │
 │      D10 (GPIO9) ├──────/\/\/\────────────────┤ SDA                 │
 │                  │      47 Ω                  │                     │
 │       D3 (GPIO4) ├────────────────────────────┤ RST   TFT ST7789P3  │
 │       D2 (GPIO3) ├────────────────────────────┤ DC      76×284      │
 │       D1 (GPIO2) ├────────────────────────────┤ CS                  │
 │       D0 (GPIO1) ├────────────────────────────┤ BL                  │
 │                  │                            │                 VCC ├──┬─────┬── 3V3
 │                  │                            │                     │ ═╪═   ═╪═
 │                  │                            │                     │ 100nF 10µF
 │                  │                            │                 GND ├──┴─────┴── GND
 │                  │                            └─────────────────────┘
 │                  │
 │                  │                            ┌─────────────────────┐
 │       D9 (GPIO8) ├────────────────────────────┤ CLK                 │
 │      D7 (GPIO44) ├────────────────────────────┤ DT    Enkoder       │
 │      D6 (GPIO43) ├────────────────────────────┤ SW    (KY-040)      │
 │                  │                            │                   + ├── 3V3
 │              3V3 ├── 3V3 (zasila wszystkie    │                 GND ├── GND
 │              GND ├── GND  moduły)             │                     │
 └──────────────────┘                            └─────────────────────┘
```

● = połączenie przewodów; ┼ bez kropki = przewody się tylko krzyżują.
═╪═ = kondensator; /\/\/\ lub prostokąt = rezystor.

Elementy dodatkowe:

| Element | Gdzie | Po co |
|---------|-------|-------|
| 2× 4,7 kΩ | SDA i SCL RDA5807M → 3V3 | pull-upy magistrali I2C (moduł ich nie ma) |
| 2× 47 Ω | szeregowo w SCL (D8) i SDA (D10) TFT, blisko XIAO | tłumią dzwonienie zboczy SPI 40 MHz i zakłócenia przenikające do radia |
| 100 nF + 10 µF | VCC–GND RDA5807M, jak najbliżej modułu | filtr zasilania – mniej szumu w odbiorze |
| 100 nF + 10 µF | VCC–GND TFT, jak najbliżej złącza | tłumi skoki prądu przy zapisie ekranu i PWM podświetlenia |
| 2× 220 µF | LOUT/ROUT → jack (plus od strony RDA) | separacja składowej stałej wyjścia audio |

## Połączenia

### RDA5807M (RRD-102 V2.0) — magistrala `Wire1`

| RRD-102      | XIAO ESP32S3 |
|--------------|--------------|
| VCC (5)      | 3V3          |
| SDA (1)      | D4 (GPIO5)   |
| SCL (2)      | D5 (GPIO6)   |
| GND (6)      | GND          |

- Pull-upy 2× 4,7 kΩ z SDA i SCL do 3V3.
- Na zasilaniu: 100 nF + 10 µF między VCC a GND, przy samym module.
- Audio: LOUT (7) / ROUT (8) przez 2× 220 µF do jacka 3,5 mm, masa jacka do GND.
- Antena: drut ok. 75 cm do ANT (10).
- Test magistrali: `pio run -e i2c_test -t upload`.

### TFT ST7789P3 76×284 (SPI)

| TFT | XIAO ESP32S3           |
|-----|------------------------|
| SCL | D8 (GPIO7) przez 47 Ω  |
| SDA | D10 (GPIO9) przez 47 Ω |
| RST | D3 (GPIO4)             |
| DC  | D2 (GPIO3)             |
| CS  | D1 (GPIO2)             |
| BL  | D0 (GPIO1)             |
| VCC | 3V3                    |
| GND | GND                    |

- Na zasilaniu: 100 nF + 10 µF między VCC a GND, przy złączu ekranu.
- SPI bez MISO (D9 zajmuje enkoder).
- Ekran pracuje poziomo (`TFT_ROTATION` 1 lub 3). Jeśli kolory są w negatywie
  (białe tło), zmień `TFT_INVERT` (obecnie `0`).
- Podświetlenie sterowane PWM: jasność `TFT_BL_BRIGHTNESS` (0–255);
  ten moduł świeci przy stanie niskim (`TFT_BL_ACTIVE_LOW 1`).
- Test samego ekranu: `pio run -e tft_test -t upload`.

### Enkoder

| Enkoder | XIAO ESP32S3 |
|---------|--------------|
| +       | 3V3          |
| CLK     | D9 (GPIO8)   |
| DT      | D7 (GPIO44)  |
| SW      | D6 (GPIO43)  |
| GND     | GND          |

- Kierunek obrotu odwraca `ENC_REVERSE` (dotyczy wszystkich trybów).
- Test enkodera: `pio run -e enc_test -t upload && pio device monitor`.

Piny i ustawienia zmienia się w `include/config.h`.

## Ekran

```
┌──────────────────────────────────────┬───┐
│ 98.80 MHz  RMF FM          [STEREO]  │ █ │
├──────────────────────────────────────┤ █ │
│ Wykonawca - Tytuł utworu (przewij.) →│ █ │
├──────────────────────────────────────┤ ▒ │
│ ▁▂▃▄▅▆▇              [Tune]          │ ▒ │
└──────────────────────────────────────┴───┘
```

- Góra: częstotliwość (czerwona), nazwa stacji RDS,
  STEREO (niebieski napis) / MONO (czerwony napis, także przy wymuszonym mono).
- Środek: RadioText (tytuł utworu) – długi tekst przewija się w pętli.
  Gdy stacja nie nadaje RadioText, wyświetlana jest nazwa stacji.
- Dół: siła sygnału i bieżący tryb enkodera (Tune / Volume / Search – pomarańczowy napis).
- Prawa krawędź: pionowa skala głośności (16 kroków; czerwona ramka = wyciszenie).

Teksty RDS są dekodowane z tablicy znaków EBU do UTF-8 i rysowane czcionką
Helvetica z polskimi literami (biblioteka U8g2_for_Adafruit_GFX). Tablica EBU
nie zawiera liter ą ę ł ż Ń – ich kodowanie zależy od stacji. Znaki spoza ASCII
są wypisywane na port szeregowy (`RDS RT, kody spoza ASCII: ...`), co pozwala
dopisać je do tablicy `RDS_HI` w `src/RDA5807.cpp`.

## Obsługa

| Akcja                          | Działanie                                     |
|--------------------------------|-----------------------------------------------|
| obrót                          | strojenie co 50 kHz (szybki obrót: 1 MHz) / głośność / szukanie w górę-w dół |
| krótkie naciśnięcie            | tryb: strojenie → głośność → szukanie         |
| długie naciśnięcie (> 0,8 s)   | wymuszone mono wł./wył.                       |
| naciśnięcie w trakcie szukania | przerwanie szukania                           |

Częstotliwość, głośność i mono zapisują się w NVS 3 s po ostatniej zmianie.

## Port szeregowy

`pio device monitor` (115200) pokazuje częstotliwość, RSSI, stereo, RDS,
odebrane teksty (`RT: ...`) i zdarzenia przycisku. Wydruki nie blokują programu,
gdy port nie jest otwarty (`Serial.setTxTimeoutMs(0)`).
