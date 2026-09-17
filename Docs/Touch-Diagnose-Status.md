# Touch-Fehlersuche: Status & Zusammenfassung (Stand 17.09.2026)

> **Für den Wiedereinstieg:** Diese Datei zuerst lesen. Sie fasst zusammen, was
> funktioniert, was nicht, was bereits ausgeschlossen wurde und was der sinnvollste
> nächste Schritt wäre — ohne die komplette, sehr ausführliche Log-für-Log-Herleitung in
> [ESPHome-Lessons-Learned.md](ESPHome-Lessons-Learned.md) noch einmal lesen zu müssen.

## GELÖST 17.09.2026: Board ist V2 mit CST3530

**Am Gerät bestätigt mit `Test-Versions/touch-test-10.yaml`.** Boot-Log:
`CST3530 found: ID 0xCACA220E, FW 0x01010000, resolution 240x320, keys 0`
(Project ID `0x02602032`). Alle vier Ecken-Tasten lösen in LVGL korrekt aus, jeweils mit
sauberem Drücken und Loslassen:

| Taste (Querformat) | x_raw / y_raw |
|---|---|
| 1 oben links | 181 / 26 |
| 2 oben rechts | 192 / 270 |
| 4 unten links | 32 / 33 |
| 3 unten rechts | 45 / 253 |

Die Rohwerte beziehen sich auf das Hochformat 240×320 und sind in sich stimmig (Querformat-x =
`y_raw`, Querformat-y ≈ 240 − `x_raw`). Beim Festhalten bleiben sie stabil. LVGL rechnet die
90°-Rotation selbst um, `transform:` bleibt also komplett auf `false`. Polling (ohne
`interrupt_pin`) reicht aus.

Nebenbefund: Nach dem Loslassen liefert der Chip seinen letzten Rahmen dauerhaft weiter
(Status `FF`, Ereignis-Nibble 0), auch nach dem Quittieren. Der Treiber wertet das korrekt als
"losgelassen". Die `frame:`-Diagnosezeile wurde deshalb von DEBUG auf VERBOSE herabgestuft.

- Waveshare baut das Board in zwei Revisionen: *"V1 version features the ST7789 driver chip
  and CST328 capacitive touch chip. V2 version features the ST7789 driver chip and CST3530
  capacitive touch chip."* (docs.waveshare.com). Laut Suchergebnissen ist V1 seit 05.06.2026
  abgekündigt und es wird nur noch V2 ausgeliefert (auf der Seite selbst nicht gegengeprüft).
  Die Version steht auf dem Aufkleber auf der Rückseite.
- Waveshares eigener ESP-IDF-Treiber `esp_lcd_touch_cst3530` (GitHub
  `waveshareteam/Waveshare-ESP32-components`, `display/touch/esp_lcd_touch_cst3530`) legt
  `ESP_LCD_TOUCH_IO_I2C_CST3530_ADDRESS = 0x58` fest — **genau die Adresse, die unser
  I2C-Scan in jedem Boot-Log gefunden hat.** Die "abweichende" Adresse war also nie eine
  Exemplar-Abweichung, sondern der Hinweis auf den anderen Chip.
- Der CST3530 nutzt ein **anderes Protokoll**: 4-Byte-Befehlswörter (MSB zuerst) statt
  16-Bit-Registeradressen:
  - `D0 03 00 00` → 50 Bytes Chip-Info (Byte 2/3 = `CA CA`, Auflösung in Byte 28–31)
  - `D0 07 00 00` → 32 Bytes Touch-Daten (Byte 0/1 Prüfsumme, Byte 2 = `FF` bei gültigem
    Rahmen, Byte 3 = Tasten (oben) / Punkte (unten), danach 5 Bytes pro Punkt)
  - `D0 00 02 AB` → Rahmen quittieren
- Die CST328- und GT911-Treiber schicken dagegen 2-Byte-Adressen (`D0 00`, `81 4E`, …) — der
  Chip antwortet darauf mit Datenmüll. Das erklärt **alle** bisherigen Befunde: CRC `0x7C20`
  statt `0xCACA`, unsinnige Chip-ID, `x`/`y` immer 0 (weil `x_raw_max_` aus Müll gelesen
  wurde), "Maschinencode"-Rohdaten, zufällig "erkannte" Berührungen.
- **Die I2C-Signal-Hypothese (unten) ist damit sehr unwahrscheinlich:** Die RAWBUF-Daten in
  Runde 06/07 waren über zwei Boots hinweg byte-identisch. Elektrische Störungen erzeugen nie
  zweimal dieselbe Bytefolge; eine deterministische Antwort auf einen falschen Befehl schon.
  Den Test "I2C-Takt senken" deshalb nicht mehr vorziehen.

**Lösung:** neue lokale ESPHome-Komponente `components/cst3530/` (Portierung von Waveshares
Treiber, siehe `components/README.md`). `touch-test-10.yaml` ändert gegenüber Runde 09 nur
`platform: gt911` → `platform: cst3530`.

## Kurzfassung (Stand 16.09.2026, vor dem CST3530-Befund)

**Alles außer dem Touchscreen funktioniert.** WLAN, MQTT-Anbindung, Display (320×240
Querformat, korrekt gedreht), PWM-Backlight und die komplette Wecker-Logik
(Weckzeit/Wochentage/Rollers/Alarm) sind fertig implementiert und einsatzbereit — siehe
`smart-wecker-lcd28.yaml`. Der Touchscreen liefert nach neun Testrunden (zwei komplett
verschiedene Chip-Protokolle durchprobiert) weiterhin keine brauchbaren Koordinaten.

**Touch-Erkennung ("wird irgendwo berührt?") funktioniert zuverlässig — Touch-Koordinaten
("wo genau?") sind bei BEIDEN getesteten Protokollen (CST328 und GT911) Datenmüll.**
Das ist der entscheidende, verbleibende Befund: weil das Problem protokoll-übergreifend
auftritt, ist die wahrscheinlichste Ursache nicht mehr "falscher Chip/falsches
Protokoll" (das war die Arbeitshypothese über weite Strecken der Fehlersuche), sondern
etwas, das BEIDEN Versuchen gemeinsam ist — am plausibelsten: ein elektrisches
Signalproblem auf dem I2C-Bus, das speziell Mehr-Byte-Übertragungen (Koordinatendaten)
verfälscht, während einfache Ein-Byte-Prüfungen (Berührung ja/nein) noch "zufällig genug"
durchkommen, um als Treffer erkannt zu werden.

## Was bereits ausgeschlossen wurde

| Verdacht | Ergebnis |
|---|---|
| Falsche Pins (SDA/SCL/INT/RST) | Ausgeschlossen — GPIO1/3/4/2 bestätigt korrekt für beide Protokolle, I2C-Scan findet zuverlässig ein Gerät |
| Falsche I2C-Adresse | Adresse ist `0x58` (nicht `0x1A` wie im CST328-Standard/Waveshare-Demo, nicht `0x51` wie in einer fremden GT911-Beispiel-YAML) — mit `0x58` antwortet der Chip bei beiden Protokollen sauber (ACK, plausible Status-Bytes) |
| CST328-Firmware-CRC-Prüfung | Lokal gepatcht (Warnung statt Abbruch) — half beim Setup, aber nicht beim eigentlichen Koordinatenproblem |
| CST328 Sync-Byte-Schreibzugriff nach 0xD000 | Zwei einzeln getestete Entfernungsversuche haben die Touch-**Erkennung** komplett stillgelegt — dieser Schreibzugriff ist für dieses Board notwendig, nicht die Ursache der Datenmüll-Werte |
| CST328 "Debug-Modus haengt fest"-Theorie | Widerlegt — ein zusätzlicher Normal-Modus-Reset vor jedem Lesevorgang änderte nichts, Ergebnis war byte-identisch zum vorherigen Log |
| GT911 Interrupt-Pin (steigende Flanke haengt fest) | **Bestätigt und behoben** — ohne `interrupt_pin:` (reines Pollen) kommen jetzt laufend Ereignisse an, statt nur einem einzigen pro Boot-Sitzung |
| `calibration:`-Override (CST328) | Keine Wirkung — bestätigt, dass es sich nicht um ein reines Skalierungsproblem handelt |

## Was noch NICHT ausprobiert wurde (nächste sinnvolle Schritte)

1. **I2C-Takt senken** (`i2c: frequency: 10kHz` statt Standard 50kHz) — einzeiliger,
   risikoarmer Test. Wenn sich die Koordinatenwerte dadurch stabilisieren/plausibler
   werden: bestätigt ein Signalqualitätsproblem (z.B. zu lange/ungeschirmte Leitungen,
   fehlende oder zu schwache Pull-up-Widerstände, Übersprechen von der benachbarten
   SPI-Display-Verkabelung).
2. **Physische Prüfung** (falls das Board zugänglich/offen ist): Lötstellen an TP_SDA
   (GPIO1)/TP_SCL (GPIO3) auf der Platine, ob Pull-up-Widerstände auf diesem dedizierten
   Touch-Bus überhaupt vorhanden/intakt sind.
3. **Waveshare-Support kontaktieren** mit den konkreten Befunden aus dieser Fehlersuche
   (I2C-Adresse `0x58` statt der dokumentierten `0x1A`, unter CST328-Protokoll gelesene
   Project-ID `189`, Firmware-CRC `0x7C20`/`0x2000` statt `0xCACA`) — falls es sich um
   eine bekannte Hardware-Revision oder einen Chargenwechsel handelt, könnte Waveshare
   die exakte Chip-Bezeichnung/das richtige Protokoll bestätigen.
4. **Ohne Touchscreen weiterarbeiten**: die Wecker-Logik funktioniert bereits vollständig
   über Home Assistant (Weckzeit, Wochentage, Ein/Aus — alles auch ohne Touch am Gerät
   bedienbar). Das Gerät wäre als reine Anzeige + HA-fernbedienter Wecker schon jetzt
   nutzbar, nur die "OK"/"Zurück"/Rollers-Bedienung direkt am Display fehlt.

## Testdateien (chronologisch, alle in `Test-Versions/`)

| Datei | Protokoll | Ergebnis |
|---|---|---|
| `touch-test-01.yaml` | CST328 | Setup schlägt fehl (Adresse falsch angenommen, `0x1A` statt `0x58`) |
| `touch-test-02.yaml` | CST328 | `on_touch`-Logging ergänzt; x/y immer 0/0, x_raw/y_raw 0–4095 |
| `touch-test-03.yaml` | CST328 | `calibration:` ergänzt (keine Wirkung); dieselbe Stelle liefert bei jedem Antippen andere Rohwerte |
| `touch-test-04.yaml` | CST328 | Patch-Versuch (2 Aenderungen gleichzeitig) — Erkennung komplett stillgelegt, verworfen |
| `touch-test-05.yaml` | CST328 | Patch-Versuch (nur Sync-Byte entfernt) — Erkennung ebenfalls stillgelegt, verworfen |
| `touch-test-06.yaml` | CST328 | Zurück auf Original-Code + Hex-Dump-Logging — Rohdaten sehen wie ARM-Maschinencode aus |
| `touch-test-07.yaml` | CST328 | Normal-Modus-Reset vor jedem Lesevorgang — keine Aenderung, Daten byte-identisch zu Runde 6 |
| `touch-test-08.yaml` | **GT911** (Richtungswechsel) | Setup sauber, aber nur 1 Interrupt-Ereignis pro Boot-Sitzung |
| `touch-test-09.yaml` | GT911, ohne Interrupt (Polling) | Erkennung funktioniert laufend, aber Koordinaten weiterhin Datenmüll (inkl. negativer Werte) |
| `touch-test-10.yaml` | **CST3530** (eigene Komponente), Polling | **Funktioniert:** Chip erkannt, stabile Koordinaten, alle 4 LVGL-Tasten lösen korrekt aus |

Der lokale CST328-Komponenten-Patch (`components/cst328/`) ist für den GT911-Pfad nicht
mehr relevant (GT911 ist eine unveränderte ESPHome-Standardkomponente), wurde aber nicht
gelöscht, falls doch noch einmal auf CST328 zurückgewechselt werden soll.

## Empfehlung für den Wiedereinstieg

1. ERLEDIGT 17.09.2026: Touch-Sektion aus `touch-test-10.yaml` in `smart-wecker-lcd28.yaml`
   übernommen (`external_components: [cst3530]`, `platform: cst3530`, `address: 0x58`,
   `reset_pin: GPIO2`, kein `interrupt_pin`, `transform` alles `false`). Hauptdatei ist
   geflasht, Bedienung und Anzeige funktionieren.
2. ERLEDIGT 17.09.2026: `components/cst328/` gelöscht.
3. Optional, als eigene Runde: `interrupt_pin: GPIO4` testen. Das ist nicht nötig, denn
   Polling funktioniert.
4. Die älteren Punkte oben (I2C-Takt, Hardware, Waveshare-Support) sind erledigt bzw.
   hinfällig.
