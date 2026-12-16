# Makro 1 – Sensoren, Hall und IMU

**Hardware:** ESP32 per USB, BNO055 an GPIO 21/22, beide Hall-Sensoren und beide AS5600.
Keine Motorversorgung nötig. Rotoren nur von Hand und bei ausgeschalteten ESCs bewegen.

1. Makro-Auswahl `1` starten. `scan` soll I2C 0 mit `0x28 BNO055`, `0x36 AS5600` und
   I2C 1 mit `0x36 AS5600` anzeigen.
2. `?` muss `BNO055 ok` und Gimbalwinkel zeigen. Rotoren von Hand drehen: Hall-Impulse
   müssen pro Umdrehung hochzählen.
3. Beide Gimbals waagrecht stellen und die Nullpunkt-Abfrage mit `NULL` bestätigen.
4. Während des 10-Sekunden-Logs die Wippe langsam in beide Richtungen kippen.
   Roll muss der Bewegung folgen. Rollrate muss beim Kippen dasselbe Vorzeichen wie
   die Winkeländerung haben.
5. Bei falscher Achse/Vorzeichen `IMU_ROLL_EULER`, `IMU_ROLL_GYRO`, `IMU_ROLL_SIGN` oder `IMU_RATE_SIGN`
   in `include/config.h` ändern und neu bauen.

HX711 ist derzeit nicht angeschlossen und bleibt deaktiviert.
