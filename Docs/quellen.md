# Quellen (Waveshare ESP32-S3-Touch-LCD-2.8 Projekt)

- [Waveshare Wiki – ESP32-S3-Touch-LCD-2.8](https://www.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8) —
  **Hauptquelle für alle Pin-Zuordnungen** (Abschnitt "Internal Hardware Connection"): LCD-SPI-Pins,
  Touch-I2C-Pins, TF-Karte, IMU, RTC, Lautsprecher. Enthält die einzige gefundene vollständige,
  interne Schaltplan-Tabelle für dieses Board.
- [Waveshare Docs – ESP32-S3-Touch-LCD-2.8](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2.8) —
  neuere/leichtere Doku-Seite, bestätigt Auflösung (240×320), Display-Controller (ST7789),
  Touch-Controller (V1: CST328, V2: CST3530), Flash/PSRAM-Größen. Bestätigt außerdem, dass der
  externe 12-Pin-Header-I2C-Bus (GPIO10 SCL / GPIO11 SDA) NICHT der gleiche Bus wie der interne
  Touch-I2C-Bus ist (siehe Diskrepanz-Hinweis unten).
- [ESPHome-Doku: CST328 Touch Screen Controller](https://esphome.io/components/touchscreen/cst328/) —
  Basis-Konfiguration, `reset_pin`. **Achtung:** das dort abgedruckte "Sample config for
  the Waveshare ESP32-S3 Touch LCD 2.8 board" (i2c sda=GPIO6/scl=GPIO7, interrupt=GPIO8,
  reset=GPIO17) **widerspricht** der Waveshare-Wiki-Schaltplantabelle (TP_SDA=GPIO1,
  TP_SCL=GPIO3, TP_INT=GPIO4, TP_RST=GPIO2) und wurde durch Waveshares eigenes Demo
  (siehe unten) widerlegt — die Wiki-Pins sind korrekt.
- [Waveshare ESP32-S3-Touch-LCD-2.8-Demo.zip](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8/ESP32-S3-Touch-LCD-2.8-Demo.zip) —
  **entscheidende Quelle, die den Touch-Startfehler endgültig geklärt hat** (16.09.2026).
  Enthält Waveshares eigenen, nachweislich funktionierenden Arduino-Code für dieses Board
  (`Arduino/examples/LVGL_Arduino/Touch_CST328.cpp` + `.h`, `Display_ST7789.cpp` + `.h`).
  Bestätigt Adresse `0x1A` (nicht `0x58`) UND zeigt, dass eine aktive Reset-Sequenz auf
  TP_RST (GPIO2) zwingend vor dem ersten I2C-Zugriff nötig ist — ohne Reset landet der
  Chip in einem undefinierten Zustand. Siehe hardware-specs.md für die volle Herleitung.
- [ESPHome-Doku: Touchscreen (Basis-Komponente)](https://esphome.io/components/touchscreen/) —
  `display:`-Feld ist Pflicht (verknüpft Touch mit der zugehörigen `display:`-Instanz, damit
  Auflösung/Rotation automatisch übernommen werden), `transform:`-Optionen (swap_xy/mirror_x/mirror_y)
  für den Fall einer falsch ausgerichteten Touch-Antwort, Kalibrierungs-Workflow.
- [ESPHome-Doku: ST7789V TFT LCD](https://esphome.io/components/display/st7789v/) — als veraltet
  markiert ("has been made redundant … will be removed in a future release"), deshalb NICHT
  verwendet; stattdessen der Nachfolger `mipi_spi` (siehe unten).
- [ESPHome-Doku: MIPI SPI Display Driver](https://esphome.io/components/display/mipi_spi/) —
  aktuelle, empfohlene Komponente für SPI-basierte Displays. `model: ST7789V` liefert die
  240×320-Standardmaße direkt aus dem Treiber-Preset (kein eigenes `dimensions:` nötig). Liefert
  außerdem `rotation:`, `color_order:`, `invert_colors:` als Konfigurationsoptionen.
- [GitHub PR #8011 (esphome/esphome) – CST328-Unterstützung](https://github.com/esphome/esphome/pull/8011) —
  Ursprungs-PR, der CST328 für genau dieses Board hinzugefügt hat (Autor: latonita). Enthielt in der
  über die Suche gefundenen Zusammenfassung keinen zusätzlichen, abweichenden Pin-Beleg.
- Websuche zu angeblich bekannten CST328-Problemen: mehrfach kolportierter Hinweis, der Touch-Chip
  starte nicht, wenn `reset_pin` gesetzt ist — **hat sich für dieses Board als Fehlspur erwiesen**
  (siehe Waveshare-Demo oben und hardware-specs.md). Als Lektion in
  Docs/ESPHome-Lessons-Learned.md dokumentiert: generische Web-Behauptungen ohne
  Board-Bezug sind kein Ersatz für den tatsächlichen Hersteller-Referenzcode.
- [Waveshare Docs – ESP32-S3-Touch-LCD-2.8](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2.8) (erneut
  geprüft 17.09.2026) — V1 = CST328, V2 = CST3530; Version steht auf dem Aufkleber auf der
  Rückseite. Laut Suchergebnissen ist V1 seit 05.06.2026 abgekündigt.
- [Waveshare-ESP32-components: esp_lcd_touch_cst3530](https://github.com/waveshareteam/Waveshare-ESP32-components/tree/master/display/touch/esp_lcd_touch_cst3530) —
  **Waveshares eigener CST3530-Treiber, Grundlage für `components/cst3530/`.** Adresse `0x58`,
  32-Bit-Befehlsprotokoll (Info `0xD0030000`, Lesen `0xD0070000`, Quittieren `0xD00002AB`).
- [SensorLib (lewisxhe) – TouchDrvCST3530](https://github.com/lewisxhe/SensorLib/tree/master/src/touch) —
  zweite, unabhängige Implementierung desselben Protokolls (gleiche Befehle und gleicher
  Datenaufbau), Reset-Timing 30 ms LOW / 50 ms Wartezeit.
- [ScripTerasu/cst328-touch-driver](https://github.com/ScripTerasu/cst328-touch-driver) — Rust-Treiber
  für CST328 und angeblich auch CST3530. Schreibt selbst, dass die CST3530-Unterstützung nur
  eine Annahme ist und SensorLib ein anderes Protokoll nutzt, deshalb hier nicht verwendet.
- [Schaltplan ESP32-S3-Touch-LCD-2.8](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8/ESP32-S3-Touch-LCD-2.8.pdf)
  (verlinkt unter [Resources-And-Documents](https://docs.waveshare.com/ESP32-S3-Touch-LCD-2.8/Resources-And-Documents)) —
  Quelle für Taster (PWR = GPIO6, BOOT = GPIO0), `BAT_Control` (GPIO7), `BAT_ADC` (GPIO8) und die
  fest verdrahteten LEDs.
- Ausgeschlossen/verworfen bei der Recherche (falsches Board, nicht verwendet):
  [FatihErtugral/esp32s3-waveshare-2.8-touch-lcd](https://github.com/FatihErtugral/esp32s3-waveshare-2.8-touch-lcd)
  (Ziel-Hardware dort: 2.8B/2.8C-Variante mit ST7701-RGB-Panel 480×640 und GT911-Touch — andere
  Platine als die hier verbaute 240×320-ST7789/CST328-Basisversion).
