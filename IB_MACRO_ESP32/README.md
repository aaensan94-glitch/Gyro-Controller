# PPHB – ESP32 Firmware und Inbetriebnahme

Diese Firmware ist auf den aktuellen Aufbau eingestellt: **BNO055-IMU, Littelfuse-55100-
Hall-Drehzahlsensoren, AS5600-Gimbalgeber, zwei Servos und zwei Motorregler (ESC)**.
HX711-Wägezelle bleibt ausgeschaltet. Mit fehlendem Hall- oder AS5600-Signal stoppt die
Firmware im aktiven Betrieb.

## Vor dem Anschliessen: Firmware prüfen

Der native Simulator benötigt PlatformIO und einen nativen C++-Compiler. Er kompiliert
den echten `src/control.cpp`, ersetzt aber Sensoren und PWM-Ausgänge durch Simulationen.
Er benötigt weder ESP32 noch angeschlossene Hardware.

Im PowerShell-Terminal aus dem Repository-Hauptordner:

```powershell
.\IB_MACRO_ESP32\tools\simulate.ps1
```

Oder zuerst in den Firmware-Ordner wechseln:

```powershell
cd .\IB_MACRO_ESP32
.\tools\simulate.ps1
```

Die Simulation prüft Start-Stopp, Modulwahl, Gasrampe und -begrenzung, Servoweg,
Unterspannungsreaktion sowie Fehlerreaktionen für fehlendes AS5600-Signal und Überdrehzahl.
Zum manuellen Ausprobieren der Befehle:

```powershell
.\IB_MACRO_ESP32\tools\simulate.ps1 --interactive
```

Im Simulator sind z. B. `thr 1150`, `d 10`, `mod 1`, `tick 100` und `status` verfügbar.
Die Simulation prüft nicht die echten ESP32-Pins, WLAN, BNO055-Treiber, ESC-Kalibrierung,
elektrische Störungen oder mechanische Sicherheit.

Danach lässt sich die ESP32-Firmware getrennt bauen:

```powershell
pio run -e esp32dev
```

Öffne in VS Code den Ordner `IB_MACRO_ESP32` (dort liegt `platformio.ini`). **Erst nach
erfolgreichem Build** hochladen; Hardwaretests beginnen mit der Inbetriebnahme-Checkliste.

## Inbetriebnahme-Makros

Mit USB und Python/PySerial (einmalig `pip install pyserial`):

```powershell
python tools/run_macros.py COM5
```

Das Menü bietet Sensor/IMU, Servos, Motor vorne, Motor hinten, beide Motoren und den
Gesamtablauf. Motor-Makros fragen Gas und Laufzeit ab, begrenzen sie auf 1000–1400 µs
und 1–10 Sekunden und senden danach `x`. Abbruch mit Ctrl+C sendet ebenfalls `x`.

Die einzelnen Prüfschritte stehen in [macros/](macros/README.md), insbesondere `01_imu.md`,
`02_servos.md`, `03_motoren.md` und `06_gesamt.md`. Vor jedem Motorlauf sind
geschlossene Schutzhaube, freier Gefahrenbereich und geprüfter, erreichbarer Hardware-
Not-Aus zwingend. Der Software-STOPP ersetzt den Hardware-Not-Aus nicht.

## Steuerung

| Befehl | Wirkung |
|---|---|
| `x` | Motoren stoppen, Fehler quittieren |
| `mod 1` / `mod 2` / `mod 12` | vorderes / hinteres / beide Module auswählen (nur im Stillstand) |
| `thr 1100` | direkten Gas-PWM-Sollwert setzen; firmwareseitig begrenzt und hochgerampt |
| `rpm 1000` | Drehzahl mit Hall-Rückmeldung regeln |
| `d 10` | Gimbal-Sollwinkel auf +10° setzen |
| `step 10 1` | +10° für 1 s, dann zurück |
| `ramp 20 1` | von -20° nach +20° |
| `sine 10 1 5` | 10° Sinus, 1 Hz, 5 Perioden |
| `?` | Status und Messwerte |
| `zero` | Gimbal-Nullpunkt im Stillstand speichern |
| `scan` | I2C-Geräte auf beiden Sensorbussen suchen |
| `log 0` / `log 1` | Messzeilen ausschalten / einschalten |
| `bal` | Balance-Regelung; nur mit beiden Modulen und freier, abgesicherter Wippe |

`rpm` nutzt die Hall-Sensoren; `bal` benötigt beide laufenden Module, IMU und AS5600-
Gimbalrückmeldung. Balance zunächst nur in einer mechanisch gesicherten Prüfstandsanordnung
testen. `thr` bleibt auf `THR_OPEN_MAX` begrenzt.

## App im Browser

`USE_WIFI` und die Zugangsdaten stehen in `include/config.h`. Der ESP32 spannt ein eigenes
WLAN auf; danach im Browser `http://192.168.4.1` öffnen. Die App-Bedienung wird erst nach
Setzen der Freigabe-Checkbox aktiviert. Der App-Timeout stoppt App-gesteuerte Motoren bei
Verbindungsverlust. Den Not-Aus trotzdem immer in Reichweite halten.

## Wo Parameter eingestellt werden

Alle aktiven Geräte- und Sicherheitswerte stehen in [include/config.h](include/config.h):

- Sensoren aktivieren: `USE_HALL=true`, `USE_AS5600=true`, `USE_HX711=false` (aktuelle Konfiguration).
- Motor: `THR_MIN_US`, `THR_OPEN_MAX`, `THR_RAMP_US`, `RPM_LIMIT`.
- Servo/Gimbal: `SERVO_TRIM_US`, `SERVO_DIR`, `SERVO_US_PER_DEG`, `DELTA_MAX_DEG`.
- IMU-Ausrichtung: `IMU_ROLL_EULER`, `IMU_ROLL_GYRO`, `IMU_ROLL_SIGN`, `IMU_RATE_SIGN`.
- WLAN: `USE_WIFI`, `WIFI_SSID`, `WIFI_PASS`.

Nach einer Parameteränderung Firmware neu bauen und hochladen. Im Simulator wird die
gleiche `config.h` verwendet.

## Logger

```powershell
pip install pyserial pandas matplotlib
python tools/pphb_log.py COM5
python tools/plot.py messung_20261216_101500.csv
```

Windows: den richtigen COM-Port im Geräte-Manager nachsehen. Logger oder seriellen Monitor
nicht gleichzeitig öffnen. Die CSV-Dateien liegen im Arbeitsordner, aus dem der Logger läuft.

## Pinübersicht

| Funktion | ESP32 |
|---|---|
| ESC A1 / A2 | GPIO 18 / 19 |
| Servo S1 / S2 | GPIO 25 / 26 |
| BNO055 + AS5600 vorne SDA / SCL | GPIO 21 / 22 |
| AS5600 hinten SDA / SCL | GPIO 32 / 33 |
| Hall vorne / hinten | GPIO 34 / 35 |
| Akku-Spannungsteiler | GPIO 36 |
| Status-LED | GPIO 4 |

Hall 55100 mit 5 V versorgen und je Signalleitung einen 4,7-kΩ-Pull-up nach 3,3 V verwenden
(ESP32 GPIO 34/35 haben keinen internen Pull-up). AS5600 an 3,3 V; dessen DIR-Pin fest auf
GND legen. Die beiden AS5600 sitzen auf getrennten I2C-Bussen. Servo- und Motornetzteil,
gemeinsame Masse, Logikpegel und Not-Aus vor Anschluss anhand des konkreten Aufbaus prüfen.
Keine Motoren oder Servos allein über den USB-Port versorgen.
