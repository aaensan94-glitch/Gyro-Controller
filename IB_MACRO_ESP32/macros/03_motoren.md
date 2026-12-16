# Makro 3–5 – Motoren einzeln und gemeinsam

**Vorbedingung für jeden Lauf:** Schutzhaube geschlossen und befestigt, Not-Aus getestet und
erreichbar, Gefahrenbereich frei. Kein Lauf ohne diese Bedingungen.

- Auswahl `3`: vorderer Motor A1 (GPIO 18), nur Modul 1.
- Auswahl `4`: hinterer Motor A2 (GPIO 19), nur Modul 2.
- Auswahl `5`: beide Module (`mod 12`).

Jeder Lauf verlangt `MOTOR` bzw. `BEIDE`, fragt Gas (Startwert 1100 µs, Begrenzung 1000–1400 µs)
und Laufzeit (1–10 s) ab und sendet am Ende `x`. Der Gasbefehl wird firmwareseitig mit
`THR_RAMP_US` hochgefahren. Bei ungewöhnlichem Geräusch, Vibration oder falscher Drehrichtung
sofort Hardware-Not-Aus betätigen.

Bei nur einem Motor Drehrichtung notieren. Die Drehzahl muss über den Hall-Sensor angezeigt
werden. Für Gegenlauf die Motorphasen am ESC nach Herstelleranleitung tauschen; nie bei
versorgtem System. Hall überwacht Drehzahl und fehlende Impulse, erkennt aber nicht die
Drehrichtung. Überdrehzahlgrenze ist `RPM_LIMIT + RPM_OVER` in `include/config.h`.
