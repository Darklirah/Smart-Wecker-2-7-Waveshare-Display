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

Dieses Board hat **keine Audioausgabe genutzt**, obwohl es technisch einen Lautsprecher +
I2S-DAC besitzt (siehe [Hardware](#hardware)) — der Wecker weckt bewusst 1:1 wie beim
Original rein visuell: ein großes, blinkendes rotes "ALARM"-Label plus zwei große
Touchflächen zum Stoppen bzw. 9 Minuten Schlummern.

**Hinweis — ungetestet:** Diese Konfiguration wurde **nicht kompiliert oder geflasht**.
Anders als beim Schwester-Projekt gab es hier keine schrittweise Bisektion am echten
Gerät. Pin-Belegung, Display-/Touch-Parameter und alle LVGL-Koordinaten sind ein erster,
sorgfältig recherchierter Entwurf (Quellen: [Docs/quellen.md](Docs/quellen.md)) — siehe
[Offene Punkte / Annahmen](#offene-punkte--ungetestete-annahmen) unten, bevor du das
erste Mal flashst.

## Hardware

| Merkmal | Wert |
|---|---|
| Board | Waveshare ESP32-S3-Touch-LCD-2.8 (**V1**, ST7789-Display + CST328-Touch — nicht die "2.8B"/"2.8C"-Varianten mit ST7701-RGB-Panel) |
| Chip | ESP32-S3R8, Dual-Core Xtensa LX7, bis 240 MHz |
| Flash | 16 MB |
| PSRAM | 8 MB Octal (Geschwindigkeit bewusst nicht explizit gesetzt, siehe Lessons-Learned) |
| Display | 2.8", physisch 240×320 (Hochformat), hier per `rotation: 90` als 320×240-Querformat genutzt, ST7789, 4-Draht-SPI, 262K Farben |
| Touch | Kapazitiv, 5-Punkt, CST328 (I2C, eigener dedizierter Bus, mit Interrupt-Pin) |
| Backlight | **PWM-dimmbar** (Unterschied zum 7"-Board, dort nur Ein/Aus) |
| Audio | Vorhanden, aber ungenutzt — PCM5101 I2S-DAC + Verstärker + 8Ω/2W-Lautsprecher (siehe [Docs/hardware-specs.md](Docs/hardware-specs.md)) |
| Physischer Taster | Keiner — dafür zwei große Touchflächen (130×140px) auf der Alarm-Seite |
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
- **Einstellungsseite:** Stunden-Roller + zwei Minuten-Ziffern-Roller (Zehner/Einer,
  jede Minute frei wählbar, Endlos-Scroll), Hauptschalter mit dynamischem
  "Wecker aktiv/inaktiv"-Label (grün/grau), 7 Wochentag-Checkboxen in einer Reihe
  (grau = aus, grün = an), "OK"-Taste quittiert mit kurzem Aufblitzen der eingestellten Zeit
- **Alarm-Seite:** blinkendes rotes "ALARM"-Label + blinkender Hintergrund, zwei große,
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

**Vor dem ersten Flashen unbedingt lesen:**
[Offene Punkte / ungetestete Annahmen](#offene-punkte--ungetestete-annahmen) — insbesondere
zur Touch-Pinbelegung, falls der Touchscreen nach dem Flashen nicht reagiert.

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

## Offene Punkte / ungetestete Annahmen

Diese Datei wurde **nicht** am echten Gerät getestet. Vor dem ersten Flashen bzw. bei
Problemen danach, siehe dazu ausführlich
[Docs/ESPHome-Lessons-Learned.md](Docs/ESPHome-Lessons-Learned.md) und
[Docs/hardware-specs.md](Docs/hardware-specs.md):

1. **Touch reagiert gar nicht:** zwei widersprüchliche offizielle Quellen für die
   Touch-I2C-Pins (siehe Lessons-Learned Punkt 1) — Alternative in den Kommentaren der
   YAML notiert.
2. **Bild steht auf dem Kopf / ist seitenverkehrt:** `lvgl: rotation: 90` in
   `smart-wecker-lcd28.yaml` probeweise auf `270` ändern.
3. **Touch trifft die falsche Stelle:** `transform:` im `touchscreen:`-Block anpassen
   (swap_xy/mirror_x/mirror_y), siehe Lessons-Learned Punkt 4.
4. **Farben wirken invertiert oder vertauscht:** `invert_colors:` bzw. `color_order:`
   in der `display:`-Sektion umschalten.
5. **Boot-Absturz "MSPI Timing: flash model not verified":** `psram: speed: 40MHz`
   ergänzen (siehe Memory/Lessons-Learned aus dem Schwester-Projekt).
6. **LVGL-Layout:** alle Pixel-Koordinaten sind ein Erstentwurf für 320×240 — falls
   Text abgeschnitten wird oder Touchflächen sich überlappen, direkt in den
   `lvgl: pages:`-Widgets in `smart-wecker-lcd28.yaml` nachjustieren.

## Dateien in diesem Projekt

- `smart-wecker-lcd28.yaml` — die ESPHome-Hauptkonfiguration (siehe oben)
- `secrets.yaml` — lokale Zugangsdaten (gleiche Werte wie im Schwester-Projekt)
- `Docs/hardware-specs.md` — recherchierte Pinbelegung/Spezifikationen mit Quellen
- `Docs/quellen.md` — Liste aller verwendeten Quellen
- `Docs/ESPHome-Lessons-Learned.md` — ESPHome-Fallstricke, die bei der Portierung
  entdeckt wurden (Recherche-basiert, siehe Hinweis dort — nicht am Gerät verifiziert)
