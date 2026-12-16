# PPHB Funktionsmuster – ESP32-Firmware

Wippe mit zwei Kreiselmodulen. C++ (Arduino) auf dem ESP32, Python auf dem Laptop, App im Browser.
Pins wie in der Aufbauanleitung, Schritt 8, mit Hall-Sensor Littelfuse 55100-3H-02-A und AS5600.
**Stand 15.12.2026:** App im Browser (eigenes WLAN), Befehle `mod` und `scan`, Hall-Sensor an 5 V, Mitte je Servo (`SERVO_TRIM_US`), Rollrate passend zur Rollachse (`IMU_ROLL_GYRO`, `IMU_RATE_SIGN`).
Getestet: baut ohne Warnung mit Arduino-ESP32 2.0.17 (das nimmt PlatformIO mit `espressif32` 6.x). Auf Hardware noch nicht getestet.

Die ausführliche Anleitung Schritt für Schritt steht im Doc «Inbetriebnahme und Programmierung ESP32 – Funktionsmuster PPHB»:
https://claude.ai/artifact/EWmacjmPuCgitqH4oLxt4K

## In VS Code öffnen
1. VS Code und Git installieren. In VS Code links «Erweiterungen», nach **PlatformIO IDE** suchen, installieren, VS Code neu laden.
2. Datei › Ordner öffnen › `pphb-esp32` (der Ordner mit `platformio.ini`). Beim ersten Mal lädt PlatformIO Compiler und Bibliotheken (einige Minuten).
3. ESP32 per USB anschliessen. Unten in der Statusleiste: **✓** bauen (Ctrl+Alt+B), **→** hochladen (Ctrl+Alt+U), **Stecker** serieller Monitor (Ctrl+Alt+S, 460800 Baud).
4. Wird der ESP32 nicht erkannt: USB-Treiber CP210x oder CH340 installieren (steht auf dem Chip neben dem USB-Stecker).
5. Hängt der Upload bei «Connecting…»: Taste BOOT halten, bis «Writing at …» erscheint.

Board: ESP32-DevKit mit **ESP32-WROOM-32** (`board = esp32dev`). Ein WROVER-Modul passt nicht: Dort belegt der PSRAM GPIO 16/17 (HX711).

## Anschliessen
| Teil | Draht / Pin | ESP32 |
|---|---|---|
| Hall vorne (55100-3H) | rot / schwarz / blau | **5V** / GND / GPIO 34 |
| Hall hinten (55100-3H) | rot / schwarz / blau | **5V** / GND / GPIO 35 |
| Pull-up je Hall | 4,7 kΩ von GPIO 34 bzw. 35 nach **3V3** | GPIO 34/35 haben keinen eigenen Pull-up |
| AS5600 vorne | VCC / GND / SDA / SCL | 3V3 / GND / GPIO 21 / GPIO 22 (zusammen mit BNO055) |
| AS5600 hinten | VCC / GND / SDA / SCL | 3V3 / GND / GPIO 32 / GPIO 33 |
| AS5600 DIR | fest an GND, nicht offen lassen | – |
| BNO055 | VCC / GND / SDA / SCL | 3V3 / GND / GPIO 21 / GPIO 22, Adresse 0x28 (ADR an GND) |
| HX711 | VCC / GND / DT / SCK | 3V3 / GND / GPIO 16 / GPIO 17, RATE auf VCC (80 Hz) |
| Regler A1 / A2 | Signal | GPIO 18 / 19 |
| Servo S1 / S2 | Signal | GPIO 25 / 26, Versorgung vom XL4015 (6,3 V) |
| Akkuspannung | Teiler 33 kΩ / 10 kΩ | GPIO 36 |
| LED | über 330 Ω nach GND | GPIO 4 |

- Der 55100-3H braucht mindestens 3,8 V, darum 5 V. Sein Ausgang ist ein offener Kollektor; der Pull-up nach 3,3 V sorgt dafür, dass der ESP32 nie mehr als 3,3 V sieht. Das ersetzt die A3144-Angabe auf der Folie «Elektrik 3 von 4».
- Ein Magnet pro Rotor mit dem **Südpol zum Sensor**, der Gegenmagnet gegenüber mit dem **Nordpol zum Sensor**. So kommt genau ein Impuls pro Umdrehung.
- Vorschlag gegen Störimpulse vom Motor: Signaldrähte verdrillen, nicht neben den Motorphasen führen, 10 nF vom Signal nach GND direkt am ESP32.
- Nur der BEC von A1 versorgt den ESP32 (Pin 5V). Bei A2 das rote Kabel isolieren. **Steckt USB, auch das rote Kabel von A1 trennen.**

## Aufbau
| Datei | Inhalt |
|---|---|
| `include/config.h` | Pins, Grenzwerte, Kalibrierwerte, WLAN – fast alles, was ihr anpasst, steht hier |
| `src/main.cpp` | Start, Regel-Task 100 Hz, Befehle von USB und App, Log-Ausgabe |
| `src/sensors.cpp` | AS5600 (2 I²C-Busse), Hall (Interrupt, ein Impuls pro Umdrehung), HX711, Akku, BNO055, I²C-Suche |
| `src/actuators.cpp` | PWM 50 Hz für Regler und Servos, Begrenzungen |
| `src/control.cpp` | Betriebsarten, Gas mit Rampe, Drehzahlregler, Gimbal-Profile, Balance-Regler, Sicherheit, Einzelmodulbetrieb |
| `src/webapp.cpp` | eigenes WLAN und Bedienseite (WiFi und WebServer aus dem Arduino-Core, keine Zusatz-Bibliothek) |
| `tools/pphb_log.py` | Laptop: Befehle senden, Messung als CSV speichern |
| `tools/plot.py` | Laptop: Messung anzeigen (Moment gemessen gegen erwartet) |

Ein Regeltakt (alle 10 ms, Kern 1): Sensoren lesen → Sicherheit prüfen → Drehzahl und Gimbal rechnen → PWM schreiben → Logzeile in eine Warteschlange. `loop()` liest Befehle (USB und App), schreibt die Logzeilen auf USB und überwacht die App-Verbindung.

## Befehle
`x` Stopp · `?` Status · `log 0/1` Messzeilen aus/ein ·
`scan` I²C-Adressen · `mod 1|2|12` nur vorne / nur hinten / beide Rotoren · `zero` · `tare` · `cal 6.54` (diese nur im Stillstand) ·
`thr 1150` Gas direkt (steigt mit 40 µs/s, höchstens 1400) · `rpm 2000` Drehzahlregler · `d 10` Gimbalwinkel ·
`step 10 1` · `ramp 20 1` · `sine 10 1 5` · `bal` (nur Wippe frei, beide Module)

## App
1. In `config.h` `WIFI_PASS` ändern (mindestens 8 Zeichen), hochladen.
2. Mit dem WLAN **PPHB-FM** verbinden. Meldet das Gerät «kein Internet»: verbunden bleiben, am Handy mobile Daten aus.
3. Im Browser **http://192.168.4.1** öffnen.
4. Haken «Freigabe erfüllt» schaltet die Fahrknöpfe frei. STOPP (oder Esc) sendet `x`.
5. Kommt der letzte Fahrbefehl aus der App und meldet sie sich 1,5 s nicht, stoppt der ESP32 alles («App-Verbindung weg»).
6. Für Messungen USB und `pphb_log.py` verwenden, die App zeigt nur an.

## Erste Inbetriebnahme (Kurzfassung, Details im Doc)
Ohne Akku, nur USB:
1. Hochladen, Monitor öffnen, EN drücken: «BNO055 ok», «Hall an», App-Hinweis. `log 0`, `?`.
2. `scan`: I2C 0 = 0x28 + 0x36, I2C 1 = 0x36.
3. Hall: Rotor von Hand eine Umdrehung, Hall-Impulse +1. Blauer Draht: ohne Magnet 3,3 V, mit Magnet unter 0,4 V.
4. Wägezelle: aufliegend `tare`, 1 kg auf 100 mm, `cal 6.54`.
5. BNO055: Wippe frei, kippen, Roll stimmt mit der Wasserwaage; `roll` und `roll_rate` gleiches Vorzeichen.

Mit Akku, Rotoren stehen:
6. Not-Aus TF0, Spannungen (Schiene 11,1–12,6 V, XL4015 6,3 V, BEC 5 V, 3V3).
7. Gimbals bei `d 0` waagrecht (Servohorn, dann `SERVO_TRIM_US`), dann `zero` (nur im Stillstand, also vorher `x`).
8. `d 10`: Scheiben kippen **spiegelbildlich** («\ /»). Parallel? Zweiten Wert von `SERVO_DIR` und `AS_DIR` umdrehen. Beide Winkel 10 ± 1, sonst `AS_DIR` bzw. `SERVO_US_PER_DEG`.

Mit Rotor (Haube zu, Freigabe erfüllt):
9. `mod 1`, `thr 1100`: dreht? Richtung notieren, `x`. Dann `mod 2`. Gegenläufig, sonst zwei Motorkabel tauschen. `mod 12`.
10. `thr 1150`, 20 s, Drehzahl n: `RPM_FF = 150 / n`. Nicht über 1150 µs, solange `RPM_LIMIT` 2000 ist.
11. `rpm 1000`, `rpm 2000`, je 30 s, modulweise. Schwingt die Drehzahl: `RPM_KP` halbieren.
12. Bei 2000/min mit `pphb_log.py`: `ramp 20 1` gibt etwa 2,2 N an der Wägezelle (beide Module). Bleibt die Kraft bei 0, heben sich die Momente auf: Schritt 8 und 9 prüfen.

## Sicherheit
- Der Not-Aus bleibt Hardware (Relais K1). Die Firmware ist nur die zweite Stufe.
- Die Firmware stoppt bei: Akku unter 10,2 V, AS5600 fehlt, Drehzahl über `RPM_LIMIT` + 300 (50 ms lang), Gas gegeben aber 3 s kein Hall-Impuls, App-Verbindung weg (1,5 s). LED blinkt schnell, `x` quittiert.
- `RPM_LIMIT` steht auf 2000. Erst nach dem Hochlauf in Stufen erhöhen, höchstens 5000.
- `thr` bleibt auf 1400 begrenzt (`THR_OPEN_MAX`), auch mit Hall.
- Gimbal im Code auf ±55° begrenzt.
- Öffnet ihr den Monitor, kann der ESP32 neu starten. Die Regler sehen dann 1000 µs, also Stopp.
- Firmware nur mit gedrücktem Not-Aus hochladen.

## Am Prüfstand festlegen (`config.h`)
- `UBAT_DIVIDER`: neu = alt × U Multimeter / U angezeigt (genau bis 2,45 V am Pin, also bis rund 10,5 V Akku)
- `IMU_ROLL_EULER` mit `IMU_ROLL_GYRO` (1 mit 1 oder 2 mit 0), `IMU_ROLL_SIGN`, `IMU_RATE_SIGN`
- `SERVO_TRIM_US`, `SERVO_DIR`, `AS_DIR`, `SERVO_US_PER_DEG`
- `RPM_FF`, `RPM_KP`, `RPM_KI`, `RPM_LIMIT`
- `BAL_*`: nur für die freie Wippe, Startwerte aus eurer Simulation
- Vorzeichen von `T_exp` gegen `T_meas`: Zeigen sie entgegengesetzt, ist nur das Vorzeichen falsch, nicht die Physik.
- Ohne Hall-Sensor: `USE_HALL = false`, dann gelten `CAL_THR`, `CAL_RPM` und `SPIN_TAU_S` (Drehzahl mit Handtachometer schätzen).

## Laptop
```
pip install pyserial pandas matplotlib
python tools/pphb_log.py COM5            # Windows; macOS: /dev/cu.usbserial-…, Linux: /dev/ttyUSB0
python tools/plot.py messung_20261216_101500.csv
```
