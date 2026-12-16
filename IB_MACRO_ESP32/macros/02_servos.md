# Makro 2 – Servos und Gimbal

**Vorbedingung:** Rotoren gegen Bewegung sichern, ESC-Signalleitungen abziehen. Servoausgänge
und Servo-Versorgung prüfen. Hände aus dem Gestänge halten.

1. Makro-Auswahl `2`; die Freigabe `SERVO` bestätigen.
2. Das Makro sendet `x`, dann Gimbal `0°`, `+5°`, `-5°`, `0°` und abschliessend `x`.
3. Prüfen, dass sich beide Servos gegenläufig bewegen, nicht an Anschläge laufen und in der Mitte
   mechanisch spannungsfrei stehen.
4. Im Log die gemessenen AS5600-Winkel `d1` und `d2` kontrollieren; beide sollen dem
   Sollwinkel folgen und mit der mechanischen Bewegung übereinstimmen.
5. Werte bei Bedarf in `include/config.h` anpassen: `SERVO_TRIM_US`, `SERVO_DIR`,
   `SERVO_US_PER_DEG` und `DELTA_MAX_DEG`.

Bei fehlendem AS5600-Signal stoppt die Firmware im aktiven Betrieb mit Fehler.
