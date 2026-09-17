# Lokale ESPHome-Komponenten

## `cst3530/` (neu 17.09.2026, am Gerät bestätigt mit `touch-test-10.yaml`)

Eigene Touchscreen-Komponente für den Hynitron **CST3530** (Touch-Chip der Board-Revision
V2). ESPHome 2026.9.0 hat dafür keine eingebaute Komponente. Portiert aus Waveshares
ESP-IDF-Treiber
[`esp_lcd_touch_cst3530`](https://github.com/waveshareteam/Waveshare-ESP32-components/tree/master/display/touch/esp_lcd_touch_cst3530),
abgeglichen mit `TouchDrvCST3530` aus [SensorLib](https://github.com/lewisxhe/SensorLib).
Warum das die Ursache des Touch-Problems ist: siehe
[../Docs/Touch-Diagnose-Status.md](../Docs/Touch-Diagnose-Status.md).

- Standard-Adresse `0x58`, optional `reset_pin` (30 ms LOW, danach 100 ms warten) und
  `interrupt_pin` (fallende Flanke); ohne `interrupt_pin` wird alle 50 ms gepollt.
- Setup: Info-Befehl `D0 03 00 00`, bis zu 5 Versuche; erwartet `CA CA` in Byte 2/3. Die
  Chip-Auflösung wird als Rohwert-Maximum übernommen, sofern im YAML kein `calibration:`
  steht.
- Lesen: `D0 07 00 00` (32 Bytes), Prüfsumme wird kontrolliert, danach immer
  `D0 00 02 AB` zum Quittieren.
- Nach dem Loslassen liefert der Chip seinen letzten Rahmen (Status `FF`, Ereignis 0)
  dauerhaft weiter, auch nach `D0 00 02 AB`. Der Treiber wertet das korrekt als "losgelassen".
- Die Ausgabe der Rohdaten (`frame: ...`) aus der Testphase ist entfernt; geloggt werden nur
  noch Chip-Erkennung, Lese- und Prüfsummenfehler.

Einbinden:

```yaml
external_components:
  - source:
      type: local
      path: components
    components: [cst3530]

touchscreen:
  platform: cst3530
  reset_pin: GPIO2
  address: 0x58
```

## `cst328/` (entfernt am 17.09.2026)

Früher lag hier eine lokale Kopie der ESPHome-Komponente `cst328` mit zwei Diagnose-Patches:
Die Firmware-CRC-Prüfung war zur Warnung abgestuft, dazu kam ein Hex-Dump der Rohdaten. Sie
war für `touch-test-01` bis `touch-test-07.yaml` nötig und wurde mit Runde 10 überflüssig.
Das Board hat gar keinen CST328, sondern einen CST3530, deshalb konnte keiner dieser Patches
funktionieren. Die Herleitung der einzelnen Runden steht in
[../Docs/ESPHome-Lessons-Learned.md](../Docs/ESPHome-Lessons-Learned.md).

`touch-test-01` bis `touch-test-07.yaml` lassen sich ohne diesen Ordner nicht mehr kompilieren.
Sie bleiben nur als Dokumentation der Fehlersuche erhalten.
