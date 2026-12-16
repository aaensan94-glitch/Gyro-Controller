# Makro 6 – Gesamtablauf

Makro-Auswahl `6` startet IMU-Prüfung, Servotest, vorderen Motor, hinteren Motor und beide
Motoren nacheinander. Vor jedem Servo- oder Motorlauf erscheint eine eigene Sicherheitsabfrage.
Bei jeder Unsicherheit mit `Ctrl+C` abbrechen; der Runner sendet `x`. Der Hardware-Not-Aus bleibt
unabhängig davon zwingend erforderlich.

Nach jedem Schritt Messwerte/Beobachtung notieren. Bei einem Fehler nicht mit dem nächsten Schritt
fortfahren, sondern ausschalten und Verkabelung, Parameter und mechanische Freigängigkeit prüfen.
