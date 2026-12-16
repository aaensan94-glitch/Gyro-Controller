// config.h – Pins, Grenzwerte und Kalibrierwerte an einem Ort.
// Pins wie in der Aufbauanleitung, Schritt 8 (Elektrik 3 von 4).
#pragma once
#include <Arduino.h>

// ---------- Pins ----------
constexpr int PIN_ESC[2]   = {18, 19};   // Regler A1 (Modul vorne), A2 (Modul hinten)
constexpr int PIN_SERVO[2] = {25, 26};   // Servo S1 (Gimbal vorne), S2 (Gimbal hinten)
constexpr int PIN_SDA0 = 21, PIN_SCL0 = 22;  // I2C 0: BNO055 + AS5600 vorne
constexpr int PIN_SDA1 = 32, PIN_SCL1 = 33;  // I2C 1: AS5600 hinten
constexpr int PIN_HALL[2]  = {34, 35};   // Hall vorne, hinten (Littelfuse 55100-3H, blauer Draht). Sensor an 5 V (braucht mind. 3,8 V),
                                         // Pull-up 4,7 kΩ nach 3,3 V (34/35 haben keinen eigenen Pull-up)
constexpr int PIN_HX_DT = 16, PIN_HX_SCK = 17;
constexpr int PIN_UBAT = 36;             // Teiler 33 kΩ / 10 kΩ
constexpr int PIN_LED  = 4;

// ---------- Aufbau ----------
// Stand 11.12.2026: mit Hall-Sensor Littelfuse 55100-3H-02-A, ein Magnet (Südpol zum Sensor) pro Rotor = ein Impuls pro Umdrehung.
// false: ohne Hall-Sensor, Drehzahl wird nur gestellt und aus CAL_THR/CAL_RPM geschätzt.
constexpr bool USE_HALL = true;

// ---------- Takt ----------
constexpr int   LOOP_HZ = 100;
constexpr float DT = 1.0f / LOOP_HZ;

// ---------- Grenzwerte (Sicherheit) ----------
constexpr float RPM_LIMIT      = 2000;   // erst nach dem Hochlauf in Stufen erhöhen, höchstens 5000
constexpr float THR_RAMP_US    = 40;     // µs pro Sekunde beim Gasgeben mit «thr» (und ohne Hall auch mit «rpm»)
constexpr float RPM_RAMP       = 400;    // U/min pro Sekunde, sanftes Hochfahren
constexpr float THR_MIN_US     = 1000;   // Regler: Stopp
constexpr float THR_MAX_US     = 2000;   // Regler: Vollgas
constexpr float THR_OPEN_MAX   = 1400;   // Obergrenze für «thr» (Gas direkt, ohne Drehzahlregler). Mit Hall wacht zusätzlich RPM_LIMIT + RPM_OVER
constexpr float DELTA_MAX_DEG  = 55;     // Gimbal-Grenze im Code. Seit Bolzen Rev F kein Anschlagarm mehr; Endanschlag ±60° im Schutzgehäuse
constexpr float DELTA_RATE_MAX = 180;    // Grad pro Sekunde, Servo-Sollwert
constexpr float UBAT_MIN_V     = 10.2f;  // 3S-LiPo: 3,4 V pro Zelle
constexpr float UBAT_PRESENT_V = 6.0f;   // darunter: kein Akku (nur USB), keine Fehlermeldung
constexpr float RPM_OVER       = 300;    // Fehler, wenn Drehzahl > Sollwert-Grenze + 300
constexpr uint32_t HALL_TIMEOUT_MS = 3000; // Gas gegeben, aber kein Hall-Impuls: Fehler

// ---------- App im Browser (eigenes WLAN des ESP32) ----------
constexpr bool     USE_WIFI   = true;            // false: kein WLAN, nur USB
constexpr char     WIFI_SSID[] = "PPHB-FM";      // Name des WLAN, das der ESP32 aufspannt
constexpr char     WIFI_PASS[] = "kreisel2026";  // mindestens 8 Zeichen, vor dem ersten Einsatz ändern
constexpr uint32_t APP_TIMEOUT_MS = 1500;        // Rotor läuft über die App, App meldet sich so lange nicht: Stopp

// ---------- Mechanik (CAD Rev D) ----------
constexpr float J_ROTOR = 1.141e-3f;     // kg·m², Kranzrotor
constexpr float LEVER_M = 0.15f;         // Hebel der Wägezelle zur Rollachse

// ---------- Kalibrierung: bei der Inbetriebnahme prüfen ----------
constexpr float SERVO_US_CENTER  = 1500;
constexpr float SERVO_TRIM_US[2] = {0, 0};  // Mitte je Servo nachstellen, bis das Gimbal bei «d 0» waagrecht steht (µs)
constexpr float SERVO_US_PER_DEG = 11.11f;  // 180°-Servo (500–2500 µs). 270°-Servo: 7,41. Mit AS5600 prüfen!
constexpr int   SERVO_DIR[2] = {+1, -1};    // gegengleich, falls gespiegelt eingebaut – am Prüfstand prüfen
constexpr int   AS_DIR[2]    = {+1, -1};    // Vorzeichen AS5600, gleiche Richtung wie Servo-Sollwert
constexpr float UBAT_DIVIDER = (33.0f + 10.0f) / 10.0f;

// BNO055: welche Achse ist die Rollachse der Wippe? (Achsen parallel zu den Brettkanten)
// Bosch: Euler «Roll» dreht um die Sensor-Y-Achse, Euler «Pitch» um die Sensor-X-Achse.
// Darum gehören zusammen: Euler 1 mit Gyro 1, Euler 2 mit Gyro 0.
constexpr int   IMU_ROLL_EULER = 1;   // 1 = Euler y (Roll, um Sensor-Y), 2 = Euler z (Pitch, um Sensor-X)
constexpr int   IMU_ROLL_GYRO  = 1;   // 0 = Gyro x, 1 = y, 2 = z – passend zu IMU_ROLL_EULER
constexpr int   IMU_YAW_GYRO   = 2;
constexpr float IMU_ROLL_SIGN  = +1;  // Kippen zur positiven Seite gibt positiven Winkel
constexpr float IMU_RATE_SIGN  = +1;  // langsam kippen: «roll» und «roll_rate» müssen dasselbe Vorzeichen haben

// ---------- Drehzahl ohne Hall (nur bei USE_HALL = false): zwei Punkte von aussen messen (Handtachometer) ----------
// Beide Rotoren auf dem Gas CAL_THR laufen lassen, 20 s warten, Drehzahl messen und hier eintragen.
// Solange CAL_RPM = {0, 0} ist, gilt die Drehzahl als unbekannt: «rpm» und «bal» sind gesperrt.
constexpr float CAL_THR[2] = {1150, 1300};   // µs, zwei Gasstufen
constexpr float CAL_RPM[2] = {0, 0};         // U/min, gemessen – bitte eintragen
constexpr float SPIN_TAU_S = 4.0f;           // s, wie träge der Rotor dem Gas folgt (Schätzwert, am Auslauf prüfen)
inline bool rpmCalOk() { return CAL_RPM[0] > 0 && CAL_RPM[1] > CAL_RPM[0] && CAL_THR[1] > CAL_THR[0]; }
inline float rpmFromThr(float us) {          // Gerade durch die zwei Messpunkte
  if (!rpmCalOk()) return 0;
  const float r = CAL_RPM[0] + (us - CAL_THR[0]) * (CAL_RPM[1] - CAL_RPM[0]) / (CAL_THR[1] - CAL_THR[0]);
  return r > 0 ? r : 0;
}
inline float thrFromRpm(float rpm) {
  if (!rpmCalOk() || rpm <= 0) return THR_MIN_US;
  return CAL_THR[0] + (rpm - CAL_RPM[0]) * (CAL_THR[1] - CAL_THR[0]) / (CAL_RPM[1] - CAL_RPM[0]);
}

// ---------- Drehzahlregler (Gas in µs) – nur mit USE_HALL = true ----------
constexpr float RPM_FF  = 0.08f;   // µs pro U/min. Bestimmen: «thr 1300», 20 s warten, mit «?» Drehzahl n ablesen, RPM_FF = (1300 - 1000) / n
constexpr float RPM_KP  = 0.02f;   // µs pro U/min Abweichung
constexpr float RPM_KI  = 0.05f;   // µs pro (U/min · s)

// ---------- Balance-Regler (nur Wippe frei, Wägezelle ausgebaut) ----------
// Startwerte, aus eurer Simulation übernehmen und am Prüfstand vorsichtig erhöhen.
constexpr float BAL_KP    = 1.0f;   // N·m pro rad Neigung
constexpr float BAL_KD    = 0.15f;  // N·m pro rad/s
constexpr float BAL_KDSAT = 0.5f;   // 1/s, zieht den Gimbal langsam zurück zur Mitte
constexpr float BAL_SIGN  = +1;     // Vorzeichen am Prüfstand bestimmen
constexpr float BAL_RPM_MIN = 1500; // darunter kein Balance-Modus
