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
| Touch | Kapazitiv, 5-Punkt, **CST328** (V1) bzw. **CST3530** (V2, Adresse `0x58`), I2C, mit Interrupt. **Das vorliegende Exemplar ist sehr wahrscheinlich V2**, siehe [Touch-Diagnose-Status.md](Touch-Diagnose-Status.md) | Waveshare Wiki / Docs / Waveshare-Treiber `esp_lcd_touch_cst3530` |
| Sonstige Onboard-Chips | PCM5101 (I2S-Audio-DAC) + Verstärker + 8Ω/2W-Lautsprecher (genutzt für den Weckton); ungenutzt: QMI8658 (IMU), PCF85063 (RTC), TF-Kartenslot | Waveshare Wiki |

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

> **Überholt am 17.09.2026:** Die Angaben unten zu Adresse `0x1A`, CST328-Firmware-CRC und
> Reset als Ursache stammen aus der Zeit, als das Board noch für V1 (CST328) gehalten wurde.
> Tatsächlich ist es V2 mit **CST3530 an Adresse `0x58`**, eingebunden über die lokale
> Komponente `components/cst3530/`. Die Pins (SDA GPIO1, SCL GPIO3, RST GPIO2, INT GPIO4)
> stimmen weiterhin. Siehe [Touch-Diagnose-Status.md](Touch-Diagnose-Status.md).

| TP-Pin | ESP32-S3 | ESPHome-Rolle |
|---|---|---|
| TP_SDA | GPIO1 | `i2c: sda` |
| TP_SCL | GPIO3 | `i2c: scl` |
| TP_INT | GPIO4 | `touchscreen: interrupt_pin` |
| TP_RST | GPIO2 | `touchscreen: reset_pin` — **muss aktiv angesteuert werden**, siehe unten |
| I2C-Adresse | `0x1A` (Komponenten-Standard, nichts extra setzen) | bestätigt per Waveshare-Originaldemo, siehe unten |

**Endgültig geklärt (16.09.2026) per Waveshares eigenem Arduino-Demo für dieses Board**
(`ESP32-S3-Touch-LCD-2.8-Demo.zip`, Datei `Touch_CST328.cpp`/`.h`, direkt von
`files.waveshare.com` geladen und ausgewertet): Pins UND Adresse waren von Anfang an
richtig (GPIO1/2/3/4, Adresse `0x1A`) — der eigentliche Fehler war das **Weglassen des
Reset-Pins**. Waveshares eigener, nachweislich funktionierender Code führt vor jedem
I2C-Zugriff aktiv diese Sequenz auf TP_RST (GPIO2) aus:
```c
digitalWrite(RST, HIGH); delay(50);
digitalWrite(RST, LOW);  delay(5);
digitalWrite(RST, HIGH); delay(50);
```
Ohne diesen Reset blieb der Chip in einem undefinierten Zustand: der I2C-Scan fand ihn
unter einer falschen Adresse (`0x58` statt `0x1A`), und der von ESPHome gelesene
"Firmware-CRC"-Wert (Register `0xD1FC`, Byte-Offset 2-3 = absolute Adresse `0xD1FE`) war
Datenmüll (`0x7C20` statt des von Waveshares eigenem Code an EXAKT derselben
Speicherstelle erwarteten `0xCACA`-Bereitschafts-Markers). Mit gesetztem `reset_pin:
GPIO2` nutzt der ESPHome-`cst328`-Treiber intern eine sehr ähnliche Reset-Sequenz
(HIGH → LOW 5ms → HIGH, danach 300ms warten) automatisch selbst — kein lokaler
Komponenten-Patch nötig.

**Korrigiert:** Ein zuvor in dieser Datei dokumentierter "Bug-Hinweis" (mehrere generische
Web-Quellen behaupteten, `reset_pin` bringe den `cst328`-Treiber zum Nicht-Starten) hat
sich für DIESES Board als Fehlspur erwiesen — vermutlich bezog sich das auf andere
Boards/Verdrahtungen. Lektion: bei einem Widerspruch zwischen generischen
Web-/Forenquellen und dem tatsächlichen, vom Hersteller für exakt dieses Board
veröffentlichten Referenzcode gewinnt der Referenzcode. Siehe
[Docs/ESPHome-Lessons-Learned.md](ESPHome-Lessons-Learned.md) für die volle Herleitung
inkl. der zwischenzeitlich (und wieder verworfenen) Idee eines lokalen
Komponenten-Patches.

**Pin-Diskrepanz zur ESPHome-eigenen `cst328`-Dokumentation (geklärt):** Die offizielle
ESPHome-Dokumentationsseite für `cst328` druckt ein "Sample config for the Waveshare
ESP32-S3 Touch LCD 2.8 board" mit abweichenden Pins (sda=GPIO6, scl=GPIO7,
interrupt=GPIO8, reset=GPIO17). Diese Werte passen zu keinem anderen Signal der
Waveshare-Hardware und werden durch Waveshares eigenes Demo widerlegt — die Wiki-Pins
(GPIO1/2/3/4) sind korrekt, die ESPHome-Doku-Werte offenbar falsch/von einem anderen
Board übernommen.

## Taster und LEDs (laut Schaltplan `ESP32-S3-Touch-LCD-2.8.pdf`, geprüft 17.09.2026)

| Bauteil | Anschluss | Nutzung |
|---|---|---|
| Key1 "PWR" (Akku-Taste) | Netz `Key_BAT` = **GPIO6**, 10k Pull-up auf 3V3, gedrückt = LOW (über Schottky-Diode D2). Schaltet im Akkubetrieb zusätzlich den P-MOSFET Q1 ein | beendet den Alarm (`binary_sensor` `pwr_button`) |
| Key2 "BOOT" | GPIO0, 10k Pull-up, gedrückt = LOW | ungenutzt: GPIO0 ist ein Strapping-Pin (gedrückt beim Neustart → Download-Modus) |
| Key3 "RESET" | CHIP_PU (EN) | Hardware-Reset, nicht per Software lesbar |
| `BAT_Control` | GPIO7 | hält im reinen Akkubetrieb die Versorgung; bei USB-Betrieb nicht nötig, ungenutzt |
| `BAT_ADC` | GPIO8 (Spannungsteiler 200k/100k) | ungenutzt |
| LED1 (rot) | Status-Ausgang des Ladereglers ETA6098 | fest verdrahtet, nicht abschaltbar |
| LED2 (rot) | USB-Versorgung (Typ-C-Bereich) | fest verdrahtet, nicht abschaltbar |

## Display-Software-Komponente: `mipi_spi` statt `st7789v`

Die ESPHome-Komponente `display: platform: st7789v` ist als veraltet markiert ("wird in einer
zukünftigen Version entfernt"). Diese YAML nutzt stattdessen den Nachfolger `mipi_spi` mit
`model: ST7789V` (Treiber-Preset liefert die 240×320-Standardmaße automatisch).

**Ungetestete Annahmen (Erstversuch, ggf. am Gerät nachjustieren):**
- `invert_colors: true` — bei den meisten IPS-ST7789-Panels nötig. Schwarz/Weiß/Grau erscheinen
  am Gerät korrekt, die Einstellung passt also.
- **Korrigiert 17.09.2026:** `color_order: rgb` war falsch. Gelb (`0xFFD600`) wurde als Cyan
  angezeigt, Rot und Blau waren also vertauscht (grüne und graue Elemente fielen deshalb nicht
  auf). Jetzt `color_order: bgr` (ESPHome-Standard), am Gerät bestätigt: alle Farben stimmen.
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

## Onboard-Lautsprecher (genutzt seit 17.09.2026, am Gerät noch nicht getestet)

PCM5101 I2S-DAC + Verstärker APA2068 + 8Ω/2W-Lautsprecher, I2S-Pins: LRCK=GPIO38, DIN=GPIO47,
BCK=GPIO48, kein MCLK. Laut Schaltplan sind `XSMT` (Soft-Mute) fest auf 3V3 und `FMT` auf GND
gelegt, der Verstärker hat ebenfalls keinen GPIO-gesteuerten Mute/Shutdown — es sind also keine
Steuer-Pins nötig. In der YAML: `i2s_audio` + `speaker: platform: i2s_audio` (extern, stereo,
44,1 kHz) + `media_player: platform: speaker`.
