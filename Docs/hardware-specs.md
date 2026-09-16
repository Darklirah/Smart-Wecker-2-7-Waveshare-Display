# Hardware-Recherche: Waveshare ESP32-S3-Touch-LCD-2.8 (V1, ST7789/CST328)

Stand: 16.09.2026. Alle Angaben mit Quelle (siehe `quellen.md`), nichts geraten — bis auf die
Stellen, die unten ausdrücklich als "ungetestete Annahme" markiert sind.

## Kernspezifikationen

| Merkmal | Wert | Quelle |
|---|---|---|
| Modul | ESP32-S3R8 | Waveshare Wiki |
| SRAM | 512 KB (intern) | Waveshare Wiki |
| ROM | 384 KB | Waveshare Wiki |
| Flash | 16 MB | Waveshare Wiki |
| PSRAM | 8 MB (Octal) | Waveshare Wiki |
| CPU | Xtensa LX7 Dual-Core, bis 240 MHz | Waveshare Wiki |
| Funk | Wi-Fi 2.4 GHz (802.11 b/g/n), Bluetooth 5 (LE) | Waveshare Wiki |
| Display | 2.8", **240×320** (physisch Hochformat), 262K Farben, **ST7789**, 4-Draht-SPI | Waveshare Wiki |
| Touch | Kapazitiv, 5-Punkt, **CST328** (V1) bzw. CST3530 (V2), I2C, mit Interrupt | Waveshare Wiki / Docs |
| Sonstige Onboard-Chips (ungenutzt in diesem Projekt) | QMI8658 (IMU), PCF85063 (RTC), PCM5101 (I2S-Audio-DAC) + Verstärker + 8Ω/2W-Lautsprecher, TF-Kartenslot | Waveshare Wiki |

> **Wichtig zur Orientierung:** Das Panel ist physisch **240 (breit) × 320 (hoch)**, also
> Hochformat. Dieses Projekt nutzt es per `rotation: 90°` als **Querformat 320×240**
> (Nutzerentscheidung 16.09.2026, analog zum breiten 800×480-Layout des
> Waveshare-7"-Weckers). Falls das Bild nach dem ersten Flashen auf dem Kopf steht oder
> seitenverkehrt ist: in der YAML `rotation: 90` probeweise auf `270` ändern.

## Kein IO-Expander nötig (Unterschied zum 7"-Board)

Anders als das Waveshare-7"-Board (dort: CH422G-IO-Expander für Backlight/Touch-Reset/Display-Reset)
hängen hier **alle** benötigten Signale direkt an regulären ESP32-S3-GPIOs. Kein `ch422g:`-Block,
keine indirekte Pin-Ansteuerung nötig — das vereinfacht die Konfiguration gegenüber dem
Schwester-Projekt erheblich.

## Backlight ist PWM-dimmbar (Unterschied zum 7"-Board)

`LCD_BL` hängt an einem regulären GPIO (GPIO5), nicht an einem IO-Expander-Pin. Damit ist — anders
als beim 7"-Board (dort nur Ein/Aus über CH422G) — **echtes PWM-Dimmen per `output: platform: ledc`
möglich**. In der YAML als `light: platform: monochromatic` umgesetzt statt `platform: binary`.
**Ungetestete Annahme:** GPIO5 hat keine bekannte Strapping-Funktion auf dem ESP32-S3 und sollte
sich verlustfrei per LEDC ansteuern lassen — am Gerät noch nicht verifiziert.

## LCD-Pinbelegung (SPI, aus der Waveshare-Wiki-Schaltplantabelle "Internal Hardware Connection → LCD")

| LCD-Pin | ESP32-S3 | ESPHome-Rolle |
|---|---|---|
| MISO | NC (nicht belegt) | — (reines Write-Only-SPI) |
| MOSI | GPIO45 | `spi: mosi_pin` |
| SCLK | GPIO40 | `spi: clk_pin` |
| LCD_CS | GPIO42 | `display: cs_pin` |
| LCD_DC | GPIO41 | `display: dc_pin` |
| LCD_RST | GPIO39 | `display: reset_pin` |
| LCD_BL | GPIO5 | `output: platform: ledc, pin:` |

## Touch-Pinbelegung (eigener, dedizierter I2C-Bus — NICHT der externe 12-Pin-Header-Bus!)

| TP-Pin | ESP32-S3 | ESPHome-Rolle |
|---|---|---|
| TP_SDA | GPIO1 | `i2c: sda` |
| TP_SCL | GPIO3 | `i2c: scl` |
| TP_INT | GPIO4 | `touchscreen: interrupt_pin` |
| TP_RST | GPIO2 | **bewusst NICHT in der YAML gesetzt**, siehe Bug-Hinweis unten |

**Bug-Hinweis `reset_pin` bei `platform: cst328`:** mehrere unabhängige Quellen (siehe
`quellen.md`) bestätigen, dass der ESPHome-CST328-Treiber den Touch-Chip **nicht initialisiert,
wenn `reset_pin` gesetzt ist**. TP_RST (GPIO2) bleibt daher elektrisch unbeschaltet in der
Software; der CST328 nutzt seinen eigenen Power-on-Reset. Falls Touch nach dem Flashen gar nicht
reagiert, ist das der erste Verdächtige, den man (mit `i2c: scan: true` im Log) prüfen sollte.

**Diskrepanz-Hinweis:** Die offizielle ESPHome-Dokumentationsseite für `cst328` druckt ein
"Sample config for the Waveshare ESP32-S3 Touch LCD 2.8 board" mit **abweichenden** Pins
(sda=GPIO6, scl=GPIO7, interrupt=GPIO8, reset=GPIO17). Diese Werte passen zu **keinem** anderen
Signal aus der Waveshare-Wiki-Schaltplantabelle (die dagegen in sich stimmig ist: IMU/RTC teilen
sich nachvollziehbar den externen Bus GPIO10/11, TF-Karte liegt auf eigenen, kollisionsfreien
SPI-Pins). Diese YAML folgt deshalb der Waveshare-Wiki-Tabelle (GPIO1/2/3/4). **Falls nach dem
Flashen kein Touch-Chip auf dem I2C-Bus gefunden wird**, ist der ESPHome-Doku-Wert (sda=6, scl=7,
interrupt=8) der nächste Versuch — evtl. unterscheiden sich Hardware-Revisionen.

## Display-Software-Komponente: `mipi_spi` statt `st7789v`

Die ESPHome-Komponente `display: platform: st7789v` ist als veraltet markiert ("wird in einer
zukünftigen Version entfernt"). Diese YAML nutzt stattdessen den Nachfolger `mipi_spi` mit
`model: ST7789V` (Treiber-Preset liefert die 240×320-Standardmaße automatisch).

**Ungetestete Annahmen (Erstversuch, ggf. am Gerät nachjustieren):**
- `invert_colors: true` — bei den meisten IPS-ST7789-Panels nötig, ohne diese Option sind Farben
  oft invertiert. Nicht am echten Panel verifiziert.
- `color_order: rgb` — ESPHome-Standard für `mipi_spi` ist `bgr`; falls Farben vertauscht
  erscheinen (z.B. Blau statt Rot), auf `bgr` zurückstellen oder umgekehrt testen.
- Touch-Ausrichtung nach der 90°-Rotation: die allgemeine ESPHome-Touchscreen-Doku sagt, dass die
  Auflösung/Rotation automatisch vom verknüpften `display:` übernommen wird (`touchscreen:
  display: waveshare_display`) — nicht an echter Hardware verifiziert. Falls Tippen an der
  falschen Stelle reagiert: `transform: swap_xy/mirror_x/mirror_y` im `touchscreen:`-Block
  anpassen (Kalibrier-Anleitung: ESPHome-Touchscreen-Doku, Abschnitt "Calibration").

## PSRAM-Timing-Risiko (bekanntes Muster von diesem Projekt, siehe Memory)

Auf dem Schwester-Projekt (Waveshare-7") verursachte eine zu hohe `psram: speed:`-Einstellung
einen Boot-Absturz ("MSPI Timing: flash model not verified", siehe Memory
`esphome-psram-mspi-timing-crash`). Diese YAML setzt deshalb vorsichtshalber **keine explizite
`speed:`** (nur `mode: octal`, ESP-IDF-Standardwert). Falls beim ersten Flashen genau diese
Absturzmeldung auftritt: `speed: 40MHz` (oder niedriger) ergänzen.

## Kein IO-Expander, aber ein ungenutztes Zusatzfeature: Onboard-Lautsprecher

Anders als das 7"-Board hat dieses Board einen **echten Onboard-Lautsprecher** (PCM5101
I2S-DAC + Verstärker + 8Ω/2W-Speaker, I2S-Pins: LRCK=GPIO38, DIN=GPIO47, BCK=GPIO48). Der Nutzer
hat nur um eine reine Logik-Portierung + Auflösungs-Anpassung gebeten — Audio wurde deshalb
**bewusst nicht** in diese erste Version aufgenommen (der 7"-Wecker ist rein visuell, ohne Ton,
und das wurde hier 1:1 übernommen). Ein hörbarer Alarmton wäre auf diesem Board technisch möglich
und wäre eine naheliegende spätere Erweiterung, falls gewünscht.
