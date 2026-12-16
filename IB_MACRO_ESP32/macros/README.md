# Inbetriebnahme-Makros

Die Makros werden mit `python tools/run_macros.py COM5` gestartet. Sie senden Befehle
über USB an den ESP32; Motor-Makros fragen Gas und Laufzeit ab und senden am Ende
automatisch `x`. Ein Makro ersetzt niemals den Hardware-Not-Aus.

| Auswahl | Makro | Zweck |
|---|---|---|
| 1 | Sensoren / IMU | I2C-Scan, Hall-Impulse, AS5600-Nullpunkt und IMU-Roll/Rollrate |
| 2 | Servos | kleine Gimbalbewegung mit AS5600-Winkelkontrolle |
| 3 | Motor vorne | Motor A1 einzeln |
| 4 | Motor hinten | Motor A2 einzeln |
| 5 | Beide Motoren | gemeinsamer kurzer Niedriggas-Test |
| 6 | Gesamtablauf | 1–5 nacheinander, mit separater Freigabe pro Schritt |

`01_imu.md` bis `05_motoren.md` enthalten die jeweiligen manuellen Prüfpunkte.
Der Simulator liegt separat unter `sim/` und greift nicht auf echte Hardware zu.
