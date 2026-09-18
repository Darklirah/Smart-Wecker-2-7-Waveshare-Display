# Smart-Wecker – Waveshare ESP32-S3-Touch-LCD-2.8 Variante

> Dieses Projekt wurde mit Unterstützung von [Claude Code](https://claude.com/claude-code) entwickelt.

Ein smarter Wecker auf Basis eines ESP32-S3-Touch-Displays, gebaut mit
[ESPHome](https://esphome.io/) und in [Home Assistant](https://www.home-assistant.io/)
integriert. Uhrzeit, Datum, eine frei einstellbare Weckzeit mit Wochentagen und eine
Außen-/Zimmertemperatur-Anzeige laufen direkt auf dem Gerät; die Weckzeit, Wochentage
und Temperaturquelle lassen sich zusätzlich bequem aus Home Assistant heraus steuern —
ganz ohne den ESP32 dafür neu zu flashen.

**Herkunft:** Dies ist eine Portierung des Schwester-Projekts
[Smart-Wecker-Waveshare](../Smart-Wecker-Waveshare/) (Waveshare ESP32-S3-Touch-LCD-7,
800×480) auf das deutlich kleinere Waveshare ESP32-S3-Touch-LCD-2.8 (240×320-Panel,
hier per Software-Rotation als 320×240-Querformat genutzt). Die komplette Weck-Logik
(Wochentage, Weckzeit-Synchronisation, MQTT-Temperaturanzeige, die
absturzsichere `ui_ready`-Gating-Technik) wurde unverändert übernommen — neu geschrieben
wurden nur die Hardware-Sektion (komplett anderes Display/Touch-Interface, siehe unten)
und das LVGL-Layout für die kleinere Auflösung.

Anders als das Original weckt dieses Board auch **hörbar** über den Onboard-Lautsprecher:
gelb blinkender Hintergrund mit großem "ALARM"-Schriftzug, dazu ein Piepton oder eine in Home
Assistant gewählte MP3, plus zwei große Touchflächen zum Stoppen bzw. 9 Minuten Schlummern.

**Hinweis — Stand 18.09.2026:** `smart-wecker-lcd28.yaml` läuft auf dem Gerät. WLAN, MQTT,
NTP, Display, Rotation und Touch (lokale Komponente `cst3530`) funktionieren; Layout und
Farben (`color_order: bgr`) sind am Gerät bestätigt, ebenso der Ein/Aus-Schalter für die
Temperaturanzeige (18.09.2026). Siehe
[Stand: Touch gelöst](#stand-touch-gelöst-17092026).

## Hardware

| Merkmal | Wert |
|---|---|
| Board | Waveshare ESP32-S3-Touch-LCD-2.8 (**V2**, ST7789-Display + CST3530-Touch — nicht die "2.8B"/"2.8C"-Varianten mit ST7701-RGB-Panel; V1 hätte CST328) |
| Chip | ESP32-S3R8, Dual-Core Xtensa LX7, bis 240 MHz |
| Flash | 16 MB |
| PSRAM | 8 MB Octal (Geschwindigkeit bewusst nicht explizit gesetzt, siehe Lessons-Learned) |
| Display | 2.8", physisch 240×320 (Hochformat), hier per `rotation: 90` als 320×240-Querformat genutzt, ST7789, 4-Draht-SPI, 262K Farben |
| Touch | Kapazitiv, 5-Punkt, CST3530 (I2C-Adresse `0x58`, eigener dedizierter Bus; Interrupt-Pin vorhanden, genutzt wird Polling) |
| Backlight | **PWM-dimmbar** (Unterschied zum 7"-Board, dort nur Ein/Aus) |
| Audio | PCM5101 I2S-DAC + Verstärker + 8Ω/2W-Lautsprecher, genutzt für den Weckton (siehe [Docs/hardware-specs.md](Docs/hardware-specs.md)) |
| Physische Taster | PWR (Key1, GPIO6) beendet den Alarm; BOOT (GPIO0) und RESET werden nicht genutzt. Dazu zwei große Touchflächen (130×140px) auf der Alarm-Seite |
| Funk | Wi-Fi 2.4 GHz, Bluetooth 5 (LE, ungenutzt) |

Ausführliche Pinbelegung, Quellen und Recherche-Details (inkl. eines dokumentierten
Widerspruchs zwischen zwei offiziellen Quellen zur Touch-Pinbelegung):
[Docs/hardware-specs.md](Docs/hardware-specs.md), [Docs/quellen.md](Docs/quellen.md).

## Funktionsumfang

Identisch zum Schwester-Projekt, nur mit angepasstem Layout für 320×240:

- **Uhrzeit-Seite:** große Uhrzeit + Datum, Außen-/Zimmertemperatur oben links (per
  MQTT, Quelle frei aus HA wählbar), blinkendes "Synchronisiere Zeit" bis zur ersten
  erfolgreichen Zeitsynchronisation, NTP-Status-Punkt, Statuszeile unten
  ("Wecker: HH:MM - Wochentage")
- **Temperaturanzeige ein/aus:** der Schalter "Wecker Temperaturanzeige"
  (`switch.arbeitszimmer_smart_wecker_lcd_2_8_wecker_temperaturanzeige`, im Dashboard
  unter "Weitere Einstellungen") blendet die Temperaturzeile komplett ein oder aus.
  Standard ist "an"; fehlt dann ein Messwert, steht an seiner Stelle "n/v"
- **Bildschirmhelligkeit:** vertikaler Slider links auf der Einstellungsseite (5–100 %,
  bleibt über Neustarts erhalten). In Home Assistant erscheint dazu per MQTT-Discovery die
  Entität "Bildschirmhelligkeit" (`number.smart_wecker_lcd_2_8_bildschirmhelligkeit`) am
  separaten Gerät "Smart-Wecker-LCD-2.8 (MQTT)" (Topics `smart-wecker-lcd28/helligkeit`
  und `.../helligkeit/set`). Slider, HA-Entität und die ESPHome-Entität "LCD Backlight"
  bleiben gegenseitig synchron. Zum Entfernen der MQTT-Entität eine leere, retained
  Nachricht an `homeassistant/number/smart-wecker-lcd28/helligkeit/config` senden.
- **Einstellungsseite:** Stunden-Roller + zwei Minuten-Ziffern-Roller (Zehner/Einer,
  jede Minute frei wählbar, Endlos-Scroll), Hauptschalter mit dynamischem
  "Wecker aktiv/inaktiv"-Label (grün/grau), 7 Wochentag-Checkboxen in einer Reihe
  (grau = aus, grün = an), "OK"-Taste quittiert mit kurzem Aufblitzen der eingestellten Zeit
- **Weckton (am Gerät noch nicht getestet):** beim Alarm über den Onboard-Lautsprecher, bis der
  Alarm per STOP/SNOOZE-Fläche oder PWR-Taste endet. Standard ist ein eingebetteter Piepton
  (`sounds/wecker-beep.wav`). Alternativ eine MP3 aus Home Assistant: in
  "Wecker 2,8 Weckton" wählen und "Wecker 2,8 Weckton übernehmen" drücken — der ESP lädt die
  Datei (max. 3 MB) in seinen PSRAM, spielt sie beim Alarm mit 3 s Pause wiederholt ab und
  meldet das Ergebnis im Sensor "Weckton" (z.B. "MP3 geladen (512 KB)"). Nach einem Neustart
  lädt er sie automatisch neu (retained MQTT-Nachricht); ist sie nicht geladen oder nicht
  abspielbar, ertönt der Piepton. Lautstärke über die Entität "Wecker Lautsprecher" oder den
  vertikalen Slider rechts auf der Einstellungsseite (Lautsprechersymbol; nach dem Loslassen
  ertönt zur Kontrolle einmal der Piepton). Slider und HA bleiben synchron.
- **Alarm-Seite:** Hintergrund blinkt gelb, "ALARM" dabei in Schwarz; zwei große,
  nebeneinanderliegende Touchflächen (SNOOZE 9 Min / STOP)
- **Home-Assistant-Entitäten:** native Zeit-Entität "Weckzeit", Schalter
  "Wecker aktiv" + 7 Wochentag-Schalter, alle persistent über Neustarts hinweg
  (sofort auf Flash geschrieben)
- **Zeitquelle:** primär über die native Home-Assistant-API, NTP als Fallback

## Einrichtung

### 1. `secrets.yaml`

Liegt bereits in diesem Ordner, mit denselben Werten wie im Schwester-Projekt
`Smart-Wecker-Waveshare` (gleiches WLAN, gleicher MQTT-Broker — beide Geräte hängen im
selben Heimnetz). Falls du dieses Board an ein anderes Netz/HA-Instanz anschließen
willst, hier anpassen:

| Schlüssel | Bedeutung |
|---|---|
| `wifi_ssid` / `wifi_password` | WLAN-Zugangsdaten |
| `OTA_Secret` | Passwort für Over-The-Air-Firmware-Updates |
| `api_encryption_key` | Verschlüsselungscode für die native ESPHome-API |
| `MQTT-Broker` / `MQTT-user` / `MQTT-Passwort` | Zugangsdaten für den MQTT-Broker (Temperaturanzeige) |

### 2. Kompilieren & Flashen

Über die ESPHome-Oberfläche (z.B. das ESPHome-Add-on in Home Assistant, oder die
`esphome`-CLI): `smart-wecker-lcd28.yaml` auswählen, kompilieren, per USB flashen.

Wichtig: Die Ordner `components/` (mit `cst3530/` darin) und `sounds/` (mit
`wecker-beep.wav`) müssen neben der YAML im ESPHome-Konfigurationsverzeichnis liegen, sonst
findet ESPHome die Touch-Komponente bzw. den Piepton nicht.

### Wecktöne (MP3 oder WAV) in Home Assistant bereitstellen

1. MP3- oder WAV-Dateien nach `/config/www/wecker/` kopieren (z.B. per Studio Code Server,
   File editor oder Samba). MP3 ist empfohlen: in die 3 MB passen ca. 3 Minuten MP3 (128 kbit/s),
   aber nur ca. 17 Sekunden WAV in CD-Qualität.
2. Die Auswahl "Wecker 2,8 Weckton" aktualisiert sich automatisch: die Integration
   **Folder Watcher** (`/config/www/wecker`, Muster `*.mp3/*.MP3/*.wav/*.WAV`) meldet neue,
   gelöschte und umbenannte Dateien, die Automation "Wecker 2,8": Weckton-Liste aus www/wecker
   aktualisieren" pflegt daraus die Optionen und speichert die Liste retained auf
   `smart-wecker-lcd28/weckton/liste`; "…nach Neustart wiederherstellen" setzt sie nach einem
   HA-Neustart zurück (set_options überlebt keinen Neustart). Dateien, die vor dem
   17.09.2026 18:10 schon im Ordner lagen, einmal neu kopieren oder umbenennen.
3. Datei wählen und "Wecker 2,8 Weckton übernehmen" drücken. Die Automation
   "Wecker 2,8": Weckton übernehmen" hängt den Dateinamen an die Adresse aus dem Helfer
   "Wecker 2,8 MP3-Adresse" (Standard `http://192.168.1.56:8123/local/wecker/`) und schickt
   die URL retained an `smart-wecker-lcd28/weckton` (bei "Piepton": `beep`). Der ESP erkennt
   das Format an der Dateiendung.

Alles zusammen ist im HA-Dashboard **Smart-Wecker-2** bedienbar (Hauptansicht wie beim
7"-Wecker, Weckton/Lautstärke/Helligkeit/Temperatur unter "Weitere Einstellungen").

### 3. Gerät in Home Assistant hinzufügen

Nach dem ersten Boot meldet sich das Gerät per mDNS bei Home Assistant
(Einstellungen → Geräte & Dienste → "Entdeckt"). Beim Hinzufügen wird der
Verschlüsselungscode aus `secrets.yaml` (`api_encryption_key`) abgefragt. Danach
erscheinen automatisch alle Entitäten des Geräts (Weckzeit, Wecker aktiv, die 7
Wochentage, LCD Backlight, …).

### 4. Home-Assistant-Helfer für die Temperaturanzeige

Falls im selben Haushalt bereits der Waveshare-7"-Wecker läuft, sind die benötigten
Helfer und die MQTT-Weiterleitungs-Automatisierung **bereits vorhanden** (siehe
[Smart-Wecker-Waveshare-Projektstatus](../Smart-Wecker-Waveshare/README.md#4-home-assistant-helfer-für-die-temperaturanzeige-anlegen))
— dieses Gerät abonniert dieselben retained MQTT-Topics
(`smartwecker/aussentemperatur` / `.../zimmertemperatur`) und braucht keine zweite
Automatisierung. Falls dieses Board eigenständig (ohne den 7"-Wecker) betrieben wird,
müssen die zwei Text-Helfer und die Automatisierung analog neu angelegt werden — siehe
die verlinkte Anleitung.

## Stand: Touch gelöst (17.09.2026)

Das Board ist die **Revision V2 mit dem Touch-Chip CST3530**, nicht V1 mit CST328. Der
CST3530 nutzt die Adresse `0x58` und ein eigenes Befehlsprotokoll. Deshalb lieferten die
Treiber für CST328 und GT911 in neun Testrunden nur Datenmüll. Die neue lokale Komponente
`components/cst3530/` (portiert aus Waveshares eigenem Treiber) funktioniert im Testprogramm
`touch-test-10.yaml`: Der Chip wird erkannt, die Koordinaten sind stabil, und alle vier
Ecken-Tasten lösen in LVGL korrekt aus. Die Touch-Sektion ist in `smart-wecker-lcd28.yaml`
übernommen und läuft dort.

Details, Messwerte und Herleitung: [Docs/Touch-Diagnose-Status.md](Docs/Touch-Diagnose-Status.md).
Die Log-für-Log-Herleitung der früheren Runden steht in
[Docs/ESPHome-Lessons-Learned.md](Docs/ESPHome-Lessons-Learned.md).

**Ebenfalls bestätigt:** kein PSRAM-Boot-Absturz trotz fehlender `speed:`-Angabe, die
90°-Rotation greift (`Rotation type: hardware via display driver`) und wird von LVGL auch
auf die Touch-Koordinaten angewendet (kein `transform:` nötig), Pins GPIO1/3/2 für den Touch
sind richtig.

## Bilder

Aufnahmen vom ersten Testbetrieb am 17.09.2026, 17:07 Uhr — **noch vor der Farbkorrektur**
(`color_order: rgb` statt `bgr`): Rot erscheint darauf blau (Zurück-Taste, STOP-Taste) und der
Alarm-Hintergrund cyan statt gelb; Lautstärke-Slider und Weckton gab es noch nicht.

| Uhrzeit-Seite | Einstellungsseite | Alarm-Seite |
|---|---|---|
| <img src="Bilder/20260917_170726.jpg" width="260"> | <img src="Bilder/20260917_170738.jpg" width="260"> | <img src="Bilder/20260917_170811.jpg" width="260"> |

Videos vom Testbetrieb: [17:08](Bilder/20260917_170825.mp4), [17:13](Bilder/20260917_171300.mp4),
[17:55](Bilder/20260917_175502.mp4), [18:21](Bilder/20260917_182156.mp4) (nach Farbkorrektur und
mit Audio).

Das zugehörige Home-Assistant-Dashboard **Smart-Wecker-2**:

| Hauptansicht "Wecker" | "Weitere Einstellungen" | Weckton-Auswahl |
|---|---|---|
| <img src="Bilder/Dashboard_01.jpg" width="260"> | <img src="Bilder/Dashboard_02.jpg" width="260"> | <img src="Bilder/Dashboard_03.jpg" width="260"> |

Die Temperatur-Kachel heißt auf diesen Aufnahmen noch "Temperaturzeile ausblenden falls
leer" — inzwischen ist es der Ein/Aus-Schalter "Temperaturanzeige" (siehe
[Funktionsumfang](#funktionsumfang)).

## Dateien in diesem Projekt

- `smart-wecker-lcd28.yaml` — die ESPHome-Hauptkonfiguration (siehe oben), Touch über
  die lokale Komponente `cst3530`
- `secrets.yaml` — lokale Zugangsdaten (gleiche Werte wie im Schwester-Projekt), per
  `.gitignore` nicht im Repository
- `sounds/wecker-beep.wav` — eingebetteter Piepton (3 kurze Töne, 2,7 kHz), wird beim
  Kompilieren in die Firmware übernommen
- `Bilder/` — Fotos und Videos vom Testbetrieb sowie Screenshots des HA-Dashboards,
  siehe [Bilder](#bilder)
- `Docs/Touch-Diagnose-Status.md` — Ursache und Lösung des Touch-Problems (CST3530),
  Messwerte aus `touch-test-10`, Übersicht aller Testrunden
- `Docs/hardware-specs.md` — recherchierte Pinbelegung/Spezifikationen mit Quellen
- `Docs/quellen.md` — Liste aller verwendeten Quellen
- `Docs/ESPHome-Lessons-Learned.md` — vollständige, Log-für-Log-Herleitung aller
  ESPHome-Fallstricke inkl. der neunteiligen Touch-Fehlersuche
- `Test-Versions/touch-test-01..10.yaml` — die einzelnen Diagnose-Schritte der
  Touch-Fehlersuche, chronologisch nummeriert (Übersicht in Touch-Diagnose-Status.md).
  `touch-test-10` ist die funktionierende Version; 01–07 lassen sich nicht mehr kompilieren,
  weil `components/cst328/` entfernt wurde
- `components/cst3530/` — lokale ESPHome-Komponente für den Touch-Chip CST3530, siehe
  `components/README.md`
