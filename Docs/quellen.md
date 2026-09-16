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
  Basis-Konfiguration, `reset_pin` (siehe Bug-Hinweis unten). **Achtung:** das dort abgedruckte
  "Sample config for the Waveshare ESP32-S3 Touch LCD 2.8 board" (i2c sda=GPIO6/scl=GPIO7,
  interrupt=GPIO8, reset=GPIO17) **widerspricht** der Waveshare-Wiki-Schaltplantabelle
  (TP_SDA=GPIO1, TP_SCL=GPIO3, TP_INT=GPIO4, TP_RST=GPIO2) — siehe Diskrepanz-Hinweis unten.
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
- Websuche zu bekannten CST328-Problemen: mehrfach bestätigter Hinweis, dass der Touch-Chip
  **nicht startet, wenn `reset_pin` im ESPHome-`touchscreen:`-Block gesetzt ist** — deshalb in der
  YAML bewusst weggelassen (siehe hardware-specs.md).
- Ausgeschlossen/verworfen bei der Recherche (falsches Board, nicht verwendet):
  [FatihErtugral/esp32s3-waveshare-2.8-touch-lcd](https://github.com/FatihErtugral/esp32s3-waveshare-2.8-touch-lcd)
  (Ziel-Hardware dort: 2.8B/2.8C-Variante mit ST7701-RGB-Panel 480×640 und GT911-Touch — andere
  Platine als die hier verbaute 240×320-ST7789/CST328-Basisversion).
