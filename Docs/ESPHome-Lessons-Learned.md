# ESPHome / ESP32 – Lessons Learned (Waveshare ESP32-S3-Touch-LCD-2.8 Portierung)

> **Wichtiger Unterschied zur gleichnamigen Datei im Schwester-Projekt
> [Smart-Wecker-Waveshare](../../Smart-Wecker-Waveshare/Docs/ESPHome-Lessons-Learned.md):**
> Die dortigen Einträge stammen aus echter Fehlersuche am laufenden Gerät (Absturz-Logs,
> bestätigte Fixes). Die Einträge hier stammen aus der **Recherche- und Portierungsphase**
> dieses neuen Boards — es wurde noch **nichts geflasht**. Als "Lektion" markiert sind
> Dinge, die durch offizielle ESPHome-Dokumentation/Quellen belegt sind, aber am
> konkreten Gerät noch nicht verifiziert wurden. Bitte nach dem ersten Flashen
> ergänzen/korrigieren, sobald reale Ergebnisse vorliegen.

## `rotation:` gehört bei LVGL-Displays in die `lvgl:`-Sektion, nicht in `display:` (16.09.2026)

**Symptom (vom Nutzer direkt erkannt, vor dem ersten Flashen):** In einem ersten Entwurf
stand `rotation: 90` im `display: platform: mipi_spi`-Block. Das ist mit LVGL nicht
kompatibel bzw. wird ignoriert/führt zu Fehlverhalten.

**Ursache:** Wenn ein Display über `lvgl:` betrieben wird, verwaltet LVGL selbst die
logische Zeichenfläche (Breite/Höhe, Buffer) und muss die Rotation kennen — u.a. auch,
damit die verknüpfte `touchscreen:`-Komponente (siehe `display:`-Feld dort) die
Touch-Koordinaten korrekt auf die gedrehte Darstellung abbildet. Eine Rotation, die nur
auf Treiberebene (`display: platform: ...: rotation:`) gesetzt wird, läuft an dieser
Kopplung vorbei.

**Fix:**
```yaml
display:
  - platform: mipi_spi
    model: ST7789V
    id: waveshare_display
    # KEIN rotation: hier

lvgl:
  displays:
    - waveshare_display
  rotation: 90   # hier setzen
```

**Allgemeine Lektion:** Bei jedem ESPHome-Projekt, das ein SPI-/MIPI-Display **zusammen
mit LVGL** dreht (Hoch-/Querformat-Wechsel), die Rotation ausschließlich in der
`lvgl:`-Sektion konfigurieren, nicht in der `display:`-Sektion — auch wenn die
`display:`-Komponente selbst ein `rotation:`-Feld anbietet (das ist für den
Nicht-LVGL-Anwendungsfall, z.B. reines `lambda:`-Rendering ohne LVGL).

---

## Board-Namensverwechslung: "2.8" ≠ "2.8B" ≠ "2.8C" (16.09.2026)

**Symptom:** Mehrere Web-Suchergebnisse zu "Waveshare ESP32-S3-Touch-LCD-2.8" lieferten
widersprüchliche Hardware-Angaben — mal ST7789 + CST328 + 240×320-SPI-Panel, mal
ST7701 + GT911 + 480×480- oder 480×640-RGB-Panel.

**Ursache:** Waveshare vertreibt unter sehr ähnlichen Namen mehrere, hardware-technisch
komplett unterschiedliche Displaymodule (unterschiedlicher Display-Controller,
unterschiedliches Bus-Interface SPI vs. RGB-parallel, unterschiedlicher Touch-Chip):
die Basisversion "2.8" (Gegenstand dieses Projekts, ST7789/CST328/SPI/240×320) und die
"2.8B"/"2.8C"-Varianten (ST7701/GT911/RGB-parallel/480×480 bzw. 480×640). Eine
gefundene GitHub-Beispielkonfiguration (`FatihErtugral/esp32s3-waveshare-2.8-touch-lcd`)
zielte nachweislich auf die RGB-Variante, nicht auf das hier verbaute Board.

**Fix/Vorgehen:** Vor der Übernahme einer gefundenen Pin-Konfiguration explizit
gegenprüfen, welche Display-Controller-Chip- und Touch-Chip-Bezeichnung genannt wird
(hier: ST7789 + CST328), nicht nur den Board-Namen. Als verlässlichste Quelle hat sich
die Waveshare-Wiki-Seite mit dem Abschnitt "Internal Hardware Connection" erwiesen (hat
alle onboard-Peripherien in einer einzigen, in sich konsistenten Schaltplantabelle).

**Allgemeine Lektion:** Bei Waveshare-Boardnamen mit Buchstaben-Suffix (B/C/…) oder ohne
Suffix IMMER den genauen Controller-Chip aus der Produktspezifikation abgleichen, bevor
eine im Netz gefundene Beispiel-YAML übernommen wird — der Boardname allein reicht nicht.

---

## Zwei offizielle Quellen widersprechen sich bei der Touch-I2C-Pinbelegung (16.09.2026)

**Symptom:** Für exakt dasselbe Board nennt die Waveshare-Wiki-Schaltplantabelle
TP_SDA=GPIO1, TP_SCL=GPIO3, TP_INT=GPIO4, TP_RST=GPIO2 — die offizielle
ESPHome-Dokumentationsseite für `cst328` druckt dagegen ein "Sample config for the
Waveshare ESP32-S3 Touch LCD 2.8 board" mit sda=GPIO6, scl=GPIO7, interrupt=GPIO8,
reset=GPIO17.

**Einschätzung (nicht abschließend verifiziert):** Die Waveshare-Wiki-Tabelle wirkt
plausibler, weil sie in sich konsistent ist (z.B. teilen sich IMU und RTC nachvollziehbar
den externen I2C-Bus GPIO10/11, die TF-Karte liegt auf eigenen, kollisionsfreien
SPI-Pins) — die ESPHome-Beispielwerte passen zu keinem anderen dokumentierten Signal
dieses Boards und könnten von einem anderen, ebenfalls CST328-basierten Waveshare-Board
kopiert/verwechselt worden sein. Diese YAML folgt deshalb der Wiki-Tabelle, mit der
ESPHome-Doku-Variante als dokumentiertem Fallback in den YAML-Kommentaren.

**Allgemeine Lektion:** Auch offizielle Hersteller- bzw. Framework-Dokumentation kann sich
für dasselbe Board widersprechen (z.B. durch unterschiedliche Hardware-Revisionen oder
schlicht Kopierfehler). Bei einem Widerspruch: die Quelle bevorzugen, die intern
konsistent mit anderen, unabhängig geprüften Signalen ist — und den Fallback klar
dokumentieren, statt sich auf eine Quelle zu verlassen. **Muss nach dem ersten Flashen
an echter Hardware verifiziert werden** (`i2c: scan: true` im Log prüfen, ob der
CST328 auf der Adresse gefunden wird).

---

## Bekannter ESPHome-Bug: CST328 startet nicht, wenn `reset_pin` gesetzt ist (16.09.2026)

**Symptom (aus mehreren unabhängigen Quellen bestätigt, nicht selbst reproduziert):** Der
`touchscreen: platform: cst328`-Treiber initialisiert den Touch-Chip nicht korrekt, sobald
im YAML ein `reset_pin:` angegeben wird — obwohl das Board elektrisch einen TP_RST-Pin
(hier: GPIO2) besitzt.

**Fix:** `reset_pin:` im `touchscreen:`-Block bewusst weglassen; der CST328 nutzt dann
seinen eigenen Power-on-Reset. Der Pin bleibt in der Software schlicht ungenutzt.

**Allgemeine Lektion:** Bei neueren/seltener genutzten ESPHome-Touch-Treibern lohnt sich
vor dem Einbau ALLER dokumentierten optionalen Pins eine kurze Suche nach bekannten
Problemen mit genau diesem Pin/Treiber — "mehr konfigurieren" ist nicht automatisch
"näher an der Hardware-Wahrheit", wenn ein Treiber-Bug das Gegenteil bewirkt.

---

## `st7789v`-Displaykomponente ist deprecated — `mipi_spi` ist der Nachfolger (16.09.2026)

**Beobachtung:** Die ESPHome-Dokumentationsseite für `display: platform: st7789v` trägt
den Hinweis "This component has been made redundant since the ST7789V is now supported
by the MIPI SPI Display Driver. This component will be removed in a future release."

**Fix/Vorgehen:** Für dieses Projekt direkt `display: platform: mipi_spi` mit
`model: ST7789V` verwendet (liefert die 240×320-Standardmaße als Treiber-Preset) statt
der veralteten `st7789v`-Komponente.

**Allgemeine Lektion:** Bei jedem neuen ESPHome-Projekt mit einem SPI-basierten Display
zuerst prüfen, ob die naheliegende, nach dem Controller-Chip benannte Komponente
(`st7789v`, `ili9341`, …) noch aktuell ist oder bereits zugunsten von `mipi_spi`
deprecated wurde — sonst baut man auf einer Komponente, die in einem künftigen
ESPHome-Release ersatzlos verschwindet.
