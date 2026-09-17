# ESPHome / ESP32 – Lessons Learned (Waveshare ESP32-S3-Touch-LCD-2.8 Portierung)

> **Hinweis zu den Einträgen unten:** Die meisten stammen aus der Recherche-/
> Portierungsphase (noch nicht am Gerät verifiziert, entsprechend gekennzeichnet). Der
> erste Eintrag ist dagegen das Ergebnis einer echten, mehrstufigen Fehlersuche über
> zahlreiche Boot-Log-Iterationen am realen Gerät (16.09.2026), fortgesetzt in separaten
> Touch-Diagnose-Dateien (`Test-Versions/touch-test-01..04.yaml`, siehe Runde 5 unten).

## GELÖST (16.09.2026): CST328-Touch startete nicht — vier Runden, zwei echte Ursachen gleichzeitig

Diese Fehlersuche lief über vier Runden mit jeweils einer nur teilweise richtigen
Zwischen-Diagnose — komplett dokumentiert, weil der Weg dorthin selbst die Lektion ist.
Kurzfassung des Ergebnisses vorweg: **es gab nicht eine, sondern zwei echte Ursachen,
die beide gleichzeitig behoben werden mussten** — die I2C-Adresse dieses konkreten
Board-Exemplars weicht von Waveshares eigenem Referenzwert ab, UND die eingebaute
ESPHome-Komponente prüft eine Firmware-Kennung, die auf diesem Exemplar ebenfalls
anders ausfällt (aber gültig ist).

**Runde 1 — Symptom (erster Boot-Log):**
```
[E][cst328.touchscreen:058]: continue_setup_(58): [error 2] Failed to enter debug/info mode
[E][component:143]:   touchscreen is marked FAILED: unspecified
```
Damals verdächtigt: falsche Pins (siehe der inzwischen überholte "Diskrepanz-Hinweis"
weiter unten in dieser Datei — Pins waren nie das Problem).

**Runde 2 — zweiter Boot-Log, nach nochmaligem Flashen:**
```
[C][i2c:119]: Found device at address 0x58
[C][cst328.touchscreen:106]:   Address: 0x1A
[C][cst328.touchscreen:109]:   Chip ID: 0x0000, Project ID: 0x0000
```
**Falsche Zwischen-Diagnose:** "Adresse falsch, Komponente sucht bei 0x1A, Chip antwortet
aber bei 0x58" → `address: 0x58` in der YAML ergänzt. Wirkte zunächst plausibel (I2C-Scan
fand ja tatsächlich nur 0x58), war aber falsch.

**Runde 3 — dritter Boot-Log, mit `address: 0x58`:**
```
[C][cst328.touchscreen:106]:   Address: 0x58
[E][cst328.touchscreen:064]: Error: Firmware CRC mismatch, expected 0xCACA but got 0x7C20
[E][component:143]:   touchscreen is marked FAILED: unspecified
```
Jetzt antwortete der Chip zwar unter der (vermeintlich richtigen) Adresse, aber mit einer
falschen "Firmware-CRC". An dieser Stelle wurde testweise sogar ein **lokaler
Komponenten-Patch** vorbereitet (Kopie von `esphome/components/cst328/` mit der
CRC-Prüfung als reine Warnung statt Abbruchbedingung, in `components/cst328/` im
Projektordner) — dieser Patch wurde **wieder verworfen**, siehe unten.

**Zwischenstand nach Waveshares Referenzcode (Runde 3→4):** Waveshares offizielles
Arduino-Demo für dieses Board (`ESP32-S3-Touch-LCD-2.8-Demo.zip` von
`files.waveshare.com`, Datei `Arduino/examples/LVGL_Arduino/Touch_CST328.cpp`) zeigt:
- Die Adresse ist dort `0x1A` (Komponenten-Standard).
- Vor jedem I2C-Zugriff führt der Hersteller-Code aktiv diese Reset-Sequenz auf TP_RST
  (GPIO2) aus:
  ```c
  digitalWrite(RST, HIGH); delay(50);
  digitalWrite(RST, LOW);  delay(5);
  digitalWrite(RST, HIGH); delay(50);
  ```
- Die "Firmware-CRC"-Prüfung von ESPHome liest exakt dieselbe Speicherstelle
  (Register `0xD1FC`, Byte-Offset 2-3 = absolute Adresse `0xD1FE`), an der auch
  Waveshares Code denselben `0xCACA`-Wert als Bereitschafts-Marker erwartet — die
  ESPHome-Prüfung selbst war also korrekt implementiert, keine Fehlkonstruktion.

Daraus entstand die **Zwischen-Diagnose:** "der fehlende Reset ist die alleinige
Ursache" → `address: 0x58` wieder entfernt, `reset_pin: GPIO2` ergänzt, lokalen
Komponenten-Patch versuchsweise wieder verworfen. Plausibel, aber wie sich zeigte
unvollständig.

**Runde 4 — vierter Boot-Log, mit `reset_pin: GPIO2` und OHNE `address:`:**
```
[C][i2c:119]: Found device at address 0x58
[C][cst328.touchscreen:106]:   Address: 0x1A
[C][cst328.touchscreen:131]:   Reset Pin: GPIO2
[E][cst328.touchscreen:058]: continue_setup_(58): [error 2] Failed to enter debug/info mode
```
`[error 2]` ist im ESPHome-I2C-Quellcode (`i2c_bus.h`) `ERROR_NOT_ACKNOWLEDGED` — trotz
korrekt ausgeführter Reset-Sequenz kam auf Adresse `0x1A` weiterhin **kein ACK**. Der
I2C-Scan fand — wie in JEDEM der vier Boot-Logs, unabhängig von Reset/Adress-Konfiguration
— ausschließlich `0x58`.

**Endgültige Ursache (aus der Gesamtschau aller vier Logs):** Dieses konkrete
Board-Exemplar hat tatsächlich die I2C-Adresse `0x58`, nicht `0x1A` wie in Waveshares
eigenem Demo — vermutlich eine Hardware-Revision oder Adress-Strap-Abweichung
gegenüber der Einheit, mit der Waveshare sein Demo getestet hat. Adresse `0x1A` (egal ob
mit oder ohne Reset) antwortet auf diesem Exemplar schlicht nie. Unter der tatsächlichen
Adresse `0x58` (Runde 3) hatte der Chip bereits ECHT geantwortet (ACK, plausible
Register), nur die Firmware-CRC-Prüfung schlug fehl (`0x7C20` statt `0xCACA`) — ebenfalls
vermutlich eine Firmware-/Hardware-Revisionsabweichung, kein Kommunikationsfehler.

**Es waren also zwei unabhängige Anpassungen nötig, nicht eine:**
1. `address: 0x58` (die tatsächliche Adresse dieses Exemplars)
2. Der lokale Komponenten-Patch, der die CRC-Prüfung auf eine Warnung herabstuft (dieses
   Exemplar hat einfach eine andere, aber gültige Firmware-Kennung)

`reset_pin: GPIO2` wurde trotzdem BEIBEHALTEN (schadet nicht, entspricht der
Herstellerempfehlung) — war aber nachweislich NICHT die Ursache, da Runde 4 den Fehler
mit gesetztem Reset reproduzierte.

**Endgültiger Fix:**
```yaml
touchscreen:
  platform: cst328
  reset_pin: GPIO2   # Herstellerempfehlung, aber allein NICHT ausreichend
  address: 0x58      # die tatsaechliche Adresse dieses Board-Exemplars
```
plus der lokale Komponenten-Patch in `components/cst328/` (CRC-Prüfung als Warnung statt
Abbruch), eingebunden über `external_components:` am Anfang von
`smart-wecker-lcd28.yaml`. Siehe `components/README.md` für Details zum Patch selbst.

**Allgemeine Lektion (wichtiger als jeder einzelne Pin/Adress-Wert):** Bei einem
mehrdeutigen Fehlerbild lieber zuerst nach dem **tatsächlichen, vom Hersteller für
GENAU dieses Board veröffentlichten Referenzcode** suchen (hier: das offizielle
Demo-ZIP von der Wiki-Seite), statt sich von Zwischenständen aus generischen
Web-Suchergebnissen zu einer Kaskade plausibel klingender, aber falscher Fixes
verleiten zu lassen — ABER: auch ein Hersteller-Referenzcode beschreibt nur DIE VOM
HERSTELLER GETESTETE EINHEIT, nicht zwangsläufig jedes verkaufte Exemplar. Wenn nach
einer Änderung, die ein Symptom lückenlos erklärt, ein NEUES, andersartiges Symptom
auftritt (statt dass der Fehler verschwindet), ist das ein Hinweis auf **mehrere
gleichzeitig wirkende Ursachen** statt einer einzelnen — hier: eine abweichende
I2C-Adresse UND eine abweichende Firmware-Kennung, beide unabhängig von Waveshares
eigenem Demo-Exemplar.

**Runde 5 (separate reine Touch-Diagnose-Dateien, `Test-Versions/touch-test-01..04.yaml`):**
Mit funktionierendem Setup (Adresse `0x58` + CRC-Patch + `reset_pin`) reagierte der
Touchscreen im vollen Wecker-Programm trotzdem nicht. Eine minimale Diagnose-Datei mit
nur der Hardware-Sektion plus 4 sichtbaren Ecken-Tasten UND einem unabhängigen
`binary_sensor: platform: cst328` zeigte: der rohe Touch (`binary_sensor`) feuerte bei
JEDEM Antippen zuverlässig — I2C/Interrupt/Chip vollständig in Ordnung. Aber keine
einzige der 4 LVGL-Tasten löste je aus. Zusätzliches `touchscreen: on_touch:`-Logging
(loggt `touch.x/y` UND `touch.x_raw/y_raw` bei jedem Touch, unabhängig von LVGL) zeigte:
`x`/`y` waren IMMER exakt `0`/`0`, `x_raw`/`y_raw` schwankten wild zwischen ~0 und ~4095.

Ein `touchscreen: calibration:` (x_min/x_max/y_min/y_max, reine YAML-Option der
ESPHome-Basis-Touchscreen-Komponente, übersteuert die automatische
Chip-Auflösungserkennung) mit `0`/`4095` als erster Schätzwert für den vollen
12-Bit-Rohwertbereich brachte KEINE Besserung — `x`/`y` blieben weiterhin immer `0`/`0`.
Der entscheidende Hinweis kam erst, als der Nutzer **dieselbe physische Ecke mehrfach
hintereinander** antippte: `x_raw`/`y_raw` waren jedes Mal komplett unterschiedlich
(400/1744, dann 592/1120, dann 1457/489, ...) — für ein und dieselbe Antippstelle ist das
kein Kalibrierungsproblem mehr, sondern klar erkennbar korrupte/verrauschte
Register-Daten.

**Ursache (durch Code-Vergleich mit Waveshares `Touch_CST328.cpp` gefunden):** Die
eingebaute `cst328`-Komponente liest Finger-Zähler UND XY-Koordinaten in EINEM 27-Byte-
I2C-Zugriff ab `CST_REG_TOUCH_INFORMATION` (0xD000) und schreibt danach ein "Sync-Byte"
(0xAB) zurück an GENAU DIESE Adresse — den Anfang desselben Blocks, aus dem beim
nächsten Mal wieder gelesen wird. Waveshares eigener Code liest Finger-Zähler (0xD005)
und XY-Daten (0xD000) in ZWEI GETRENNTEN Zugriffen und schreibt beim Aufräumen NUR das
Finger-Zähler-Register zurück, NIE etwas nach 0xD000. Der Verdacht: das Schreiben von
0xAB nach 0xD000 versetzt diesen Chip (anders als Waveshares Referenz-Einheit) in einen
Zustand, der die NÄCHSTE Lese-Transaktion an derselben Adresse verfälscht.

**Erster Fix-Versuch (touch-test-04.yaml, FEHLGESCHLAGEN):** zweiter lokaler Patch in
`components/cst328/touchscreen/cst328_touchscreen.cpp`, Funktion `update_touches()` —
bildete Waveshares Zugriffsmuster nach, ABER mit ZWEI gleichzeitigen Änderungen: (a) die
kombinierte 27-Byte-Lese wurde in zwei getrennte Zugriffe aufgeteilt (Finger-Zähler
separat von 0xD005, dann XY-Daten separat von 0xD000), UND (b) der Sync-Byte-Schreib-
zugriff nach 0xD000 wurde entfernt. Ergebnis am Gerät: Touch-Erkennung komplett
stillgelegt — GAR KEINE Touch-Ereignisse mehr im Log, weder roh (`binary_sensor`) noch
LVGL, unabhängig von der Antippstelle. Weil zwei Variablen gleichzeitig geändert wurden,
war unklar, welche der beiden Änderungen das verursacht hat — der Nutzer hat das
zurecht bemängelt (siehe [[feedback-debug-one-change-at-a-time]]).

**Zweiter Fix-Versuch (touch-test-05.yaml, EBENFALLS FEHLGESCHLAGEN):** die kombinierte
27-Byte-Leseweise (a) wurde WIEDER hergestellt — geändert blieb NUR NOCH (b), der
Sync-Byte-Schreibzugriff nach 0xD000 wurde entfernt, sonst nichts (endlich ein sauberer
Einzel-Variablen-Test). Ergebnis am Gerät: Touch-Erkennung war TROTZDEM komplett
stillgelegt — wieder keine Ereignisse, weder roh noch LVGL. Das widerlegt die ursprüngliche
Vermutung: der Sync-Byte-Schreibzugriff nach 0xD000 ist für dieses Board offenbar
NOTWENDIG (vermutlich um den Interrupt-Pin für die nächste Berührung zurückzusetzen),
nicht nur ein störender Nebeneffekt, wie zunächst angenommen.

**Aktueller Stand (touch-test-06.yaml):** `update_touches()` komplett zurück auf
Original-Code (Sync-Byte-Schreibzugriff bleibt drin, stellt die bestätigt funktionierende
Erkennung wieder her). Einzige Ergänzung: eine reine Diagnose-Log-Zeile (keine
Funktionsänderung), die bei jedem erkannten Touch alle 27 rohen Bytes des Datenblocks als
Hex ausgibt. Nach zwei fehlgeschlagenen Änderungsversuchen an der Zugriffsstruktur war ein
dritter blinder Versuch nicht sinnvoll — stattdessen erst mehr Rohdaten sammeln (siehe
Lektion 2 unten). Das "wild schwankende Koordinaten"-Problem ist damit NOCH NICHT gelöst,
nur die Touch-ERKENNUNG ist wieder zuverlässig. Details: `components/README.md`.

**Runde 6 (Hex-Dump-Auswertung, `touch-test-06.yaml`):** Der Nutzer tippte wiederholt
dieselbe Ecke ("1") an, das Log lieferte u.a.:
```
RAWBUF cnt=5: 42 05 D3 1D 46 95 40 49 1B 25 46 95 40 40 19 15 46 52 1E 00 2D F1 DC 30 BD 70 B5
RAWBUF cnt=3: C0 04 2A FA D2 03 E0 0B 78 49 1C 03 70 40 1C 52 1E F9 D2 10 BD D2 B2 01 E0 02 70
RAWBUF cnt=1: 08 C8 12 1F 08 C1 00 2A FA D1 70 47 70 47 00 20 01 E0 01 C1 12 1F 00 2A FB D1 70
```
Auffällig: wiederkehrende Bytepaare wie `70 47` (ARM-Thumb-Opcode für `BX LR`, eine
Funktions-Rücksprung-Instruktion), `10 B5` (`PUSH {r4,lr}`), `48 xx`/`49 xx`
(`LDR`-Befehle mit PC-relativer Adressierung) — das sind erkennbare Muster **kompilierten
ARM-Thumb-Maschinencodes**, kein Touch-Koordinatenformat. Auch `touch_cnt` selbst
schwankte unplausibel (1 bis 5, obwohl real nur eine Fingerspitze anlag).

**Hypothese:** Viele kapazitive Touch-Controller-ICs (auch aus der Hynitron-CST-Familie)
enthalten einen eingebetteten ARM-Kern, der die eigentliche Touch-Verarbeitung als
Firmware ausführt; der "Debug-Info-Modus" (den `continue_setup_()` einmalig beim Setup
aktiviert, um Chip-ID/CRC/Auflösung auszulesen) blendet dabei vermutlich ein Speicher-
fenster auf INTERNE Firmware-/RAM-Adressen dieses ARM-Kerns in den I2C-Registerbereich
ein. Wenn der abschließende Rücksprung in den "Normal-Modus" (Register `CST_WM_NORMAL`,
0xD109) auf diesem Chip-Exemplar nicht wie erwartet greift, bleibt der gesamte
`0xD000`-Adressbereich dauerhaft auf dieses Debug-Fenster gemappt — jeder "Touch-Datenlese-
Zugriff" liest dann tatsächlich einen Schnappschuss des gerade laufenden internen
Programms (daher die Ähnlichkeit zu echtem Maschinencode UND die Unvorhersehbarkeit von
Aufruf zu Aufruf, weil der interne Kern zwischen zwei Lesezugriffen weiterläuft).

**Test (`touch-test-07.yaml`, WIDERLEGT):** GENAU EINE Zeile ergänzt (keine entfernt) —
der Normal-Modus-Befehl wurde zusätzlich vor JEDEM einzelnen Touch-Lesevorgang erneut
gesendet. Ergebnis: die RAWBUF-Hex-Ausgabe war **byte-für-byte identisch** mit dem
vorherigen Log (touch-test-06) — inklusive der exakten Reihenfolge über mehrere
Antipp-Ereignisse hinweg, obwohl es ein komplett neuer Boot mit anders getimten
Berührungen war. Echte Touch- oder auch nur live veränderliche RAM-Daten können
unmöglich über zwei unabhängige Sitzungen hinweg exakt reproduzierbar sein — das ist ein
zwingender Beweis, dass hier **statischer, unveränderlicher Speicher** (z.B. internes
Flash/ROM) gelesen wird, nicht Touch-Daten. Die Debug-Modus-Hypothese wurde damit NICHT
bestätigt (der zusätzliche Normal-Modus-Reset änderte nichts), aber die Grundannahme
"wir lesen aus Versehen internen Firmware-Speicher" hat sich weiter erhärtet.

**Richtungswechsel — vermutlich der falsche Chip (GT911 statt CST328):** Der Nutzer fand
eine für "ESP32-S3-Touch-LCD-2.8" kommentierte Fremd-YAML, die `touchscreen: platform:
gt911` verwendet — eine komplett andere, in ESPHome nativ unterstützte Touch-Chip-
Familie —, mit identischen Pins (SDA=GPIO1, SCL=GPIO3, INT=GPIO4, RST=GPIO2), nur
anderer Adresse (0x51 dort vs. unser konsistent gefundenes 0x58). Plausible Erklärung:
manche Fertigungschargen dieses Boards verbauen einen GT911 statt des von Waveshares
eigener Doku genannten CST328/CST3530 — das würde ALLE bisherigen Symptome erklären
(falsche Adresse, falsche "Firmware-CRC", unsinnige Chip-/Projekt-ID, Maschinencode-
artige "Touch-Daten": schlicht das komplett falsche Protokoll gegen einen anderen
Chip angewendet). **Test (`touch-test-08.yaml`):** `platform: gt911` statt `cst328`,
Adresse 0x58, sonst identische Pins — KEIN lokaler Komponenten-Patch mehr nötig, `gt911`
ist eine unveränderte ESPHome-Standardkomponente.

**BESTÄTIGT per Boot-Log (`touch-test-08.yaml`):** Das GT911-Setup läuft komplett sauber
durch — kein CRC-Fehler, keine unsinnige Chip-/Projekt-ID, Adresse `0x58` wird anstandslos
akzeptiert (`Switches ADDR: 0x58 DATA: 0xF8`). Das ist ein deutlich saubereres Bild als
jeder CST328-Versuch und stützt die GT911-Hypothese stark. ABER: pro Boot-Sitzung kommt
nur EIN EINZIGES `on_touch`-Ereignis an (`x=0 y=0, x_raw=0 y_raw=0`), egal wie oft/lange
danach angetippt wird — vom Nutzer bestätigt: alle 4 Ecken je 5 Sekunden gehalten, trotzdem
nur eine Log-Zeile pro Sitzung.

**Ursachenanalyse durch Lesen des ESPHome-`gt911`-Quellcodes** (`gt911_touchscreen.cpp`):
`update_touches()` liest das Touch-Status-Register und löscht es bei JEDEM Aufruf wieder
(schreibt `0x00` zurück) — strukturell korrekt, sollte den Chip für die nächste Berührung
bereit machen. Der Interrupt ist als steigende Flanke konfiguriert (aus dem beim Setup
gelesenen "Switches"-Register abgeleitet: `active HIGH` → `INTERRUPT_RISING_EDGE`). Das
Muster "genau ein Interrupt, dann nie wieder" spricht dafür, dass die INT-Leitung nach dem
ersten Auslösen dauerhaft auf HIGH hängen bleibt statt zurückzufallen — eine erneute
steigende Flanke kann dann nie wieder auftreten, unabhängig vom internen Chip-Zustand.

**Test (`touch-test-09.yaml`):** `interrupt_pin: GPIO4` komplett entfernt (reine
YAML-Änderung, kein Code-Patch) — ohne Interrupt-Pin fällt ESPHome automatisch auf
periodisches Pollen zurück, was das Interrupt-Problem umgeht. Noch nicht am Gerät
verifiziert.

**Allgemeine Lektion 1:** Wenn ein Sensor/Touch-Chip bei WIEDERHOLTEM Antippen derselben
physischen Stelle unterschiedliche Rohwerte liefert (statt nur leicht zu streuen), ist
das ein starkes Signal für korrupte/fehlinterpretierte Register-Daten (falsches
Zugriffsmuster, falsche Byte-Reihenfolge, ein unbeabsichtigter Seiteneffekt eines
Schreibzugriffs) — nicht für ein Kalibrierungs- oder Skalierungsproblem. Ein
Kalibrierungsfix (wie `calibration:` in Runde 5, Zwischenschritt) kann bei dieser
Fehlerklasse per Definition nicht helfen, weil die Eingabedaten selbst schon falsch
sind, bevor überhaupt skaliert wird — deshalb lohnt sich der direkte Vergleich der
I2C-Zugriffssequenz (nicht nur der Registeradressen) mit einem bekannt funktionierenden
Referenzcode, sobald ein Kalibrierungsversuch das Symptom nicht behebt.

**Allgemeine Lektion 2:** Bei einer Hardware-/Firmware-Fehlersuche über einen langsamen
Flash-Test-Beobachten-Zyklus IMMER nur EINE Variable pro Testversion ändern, auch wenn
zwei Änderungen beide plausibel/sinnvoll erscheinen. Ein fehlschlagender Test mit zwei
gebündelten Änderungen beantwortet keine der beiden Hypothesen und kostet am Ende MEHR
Testrunden als zwei einzeln getestete Änderungen (siehe Memory/Feedback
[[feedback-debug-one-change-at-a-time]]).

**Allgemeine Lektion 3:** Wenn zwei aufeinanderfolgende, sauber einzeln getestete
Änderungsversuche an derselben Codestelle BEIDE fehlschlagen (hier: Runde 5 UND Runde 6
scheiterten beide an der Zugriffsstruktur von `update_touches()`), ist das ein Signal,
NICHT einen dritten Änderungsversuch zu raten, sondern erst zusätzliche Rohdaten zu
sammeln (hier: ein kompletter Hex-Dump des Rohpuffers bei wiederholtem Antippen derselben
Stelle) — bevor man erneut rät, sollte man erst genug sehen, um die naechste Aenderung
tatsaechlich begruenden zu koennen.

---

> **Ab hier: Recherche-Phase (vor dem ersten Flashen), noch nicht am Gerät verifiziert**
>
> Die folgenden Einträge stammen aus der Recherche-/Portierungsphase dieses Boards, vor
> dem ersten Testboot. Als "Lektion" markiert sind Dinge, die durch offizielle
> ESPHome-Dokumentation/Quellen belegt sind, aber hier noch nicht selbst reproduziert
> wurden. Bitte weiter ergänzen/korrigieren, sobald reale Ergebnisse vorliegen.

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

**BESTÄTIGT per erstem Boot-Log (16.09.2026):** Mit der Rotation in `lvgl:` meldet der
Log korrekt `LVGL: ... Rotation: 90`, `Rotation type: hardware via display driver` und
`Setting resolution to 320 x 240 (rotation 90)` — die Drehung greift wie erwartet, ohne
weitere Anpassung nötig.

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

## GELÖST (16.09.2026): Zwei offizielle Quellen widersprechen sich bei der Touch-I2C-Pinbelegung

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
dokumentieren, statt sich auf eine Quelle zu verlassen.

**BESTÄTIGT per Boot-Log (16.09.2026):** Die Waveshare-Wiki-Pins (GPIO1/GPIO3/GPIO4/GPIO2)
waren durchgehend richtig — `i2c: scan: true` fand ein Gerät auf diesem Bus. Der
eigentliche Fehler lag ganz woanders (fehlender Reset, nicht falsche Pins/Adresse) —
volle Herleitung im Eintrag ganz oben in dieser Datei ("CST328-Touch startete nicht —
fehlender Reset, nicht falsche Pins/Adresse").

---

## NICHT BESTÄTIGT (16.09.2026): angeblicher ESPHome-Bug "CST328 startet nicht, wenn `reset_pin` gesetzt ist"

**Ursprüngliche, von mehreren generischen Web-Quellen übernommene Behauptung:** Der
`touchscreen: platform: cst328`-Treiber initialisiere den Touch-Chip nicht korrekt,
sobald im YAML ein `reset_pin:` angegeben wird. Auf dieser Annahme basierend wurde
`reset_pin` in der ersten YAML-Fassung bewusst weggelassen.

**Für dieses Board nicht bestätigt:** Mit gesetztem `reset_pin: GPIO2` lief das Setup
genauso weit wie ohne — kein Hinweis auf einen Nicht-Start-Bug (siehe Runde 4 im Eintrag
ganz oben). Reset alleine hat den eigentlichen Fehler (falsche I2C-Adresse) aber auch
NICHT behoben, wie ursprünglich (in Runde 3→4) vermutet — das war die eigentlich falsche
Zwischen-Diagnose. Reset_pin bleibt trotzdem gesetzt, weil es Waveshares eigener
Herstellerempfehlung entspricht und nachweislich nicht schadet.

**Allgemeine Lektion:** Eine im Netz mehrfach wiederholte, aber nicht board-spezifisch
belegte Bug-Behauptung ("Komponente X funktioniert nicht mit Option Y") sollte nicht
unhinterfragt übernommen werden — hier hat sie sich als weder bestätigt noch wirklich
relevant erwiesen (das eigentliche Problem lag an anderer Stelle). Vor dem Weglassen
eines vom Hersteller aktiv verdrahteten, dedizierten Pins (hier: TP_RST auf einem
eigenen GPIO, kein Sharing mit anderer Funktion) eher prüfen, ob der Hersteller selbst
diesen Pin in seinem eigenen Referenzcode aktiv nutzt, statt sich auf generische
Forenaussagen zu einem gleichnamigen Treiber zu verlassen — auch wenn das Setzen des
Pins am Ende nicht die Wurzelursache war, ist es die vom Hersteller empfohlene,
risikoärmere Grundeinstellung.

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
