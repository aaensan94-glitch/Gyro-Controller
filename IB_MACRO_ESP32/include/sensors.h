// sensors.h – alle Messwerte in einer Struktur
#pragma once
#include <stdint.h>

struct Meas {
  float rpm[2];        // Hall vorne, hinten (ohne Hall: 0, die Schätzung macht control.cpp)
  float delta[2];      // Gimbalwinkel AS5600 in Grad (0 = waagrecht)
  bool  deltaOk[2];
  float forceN;        // Wägezelle, nach Tara, in N
  bool  forceNew;      // neuer HX711-Wert in diesem Takt
  float rollDeg;       // Neigung der Wippe (BNO055)
  float rollRateDps;   // Rollrate in Grad/s
  float yawRateDps;    // Gierrate in Grad/s
  bool  imuOk;
  float ubat;          // Akkuspannung in V
};

bool sensInit();            // false, wenn BNO055 fehlt (der Rest läuft trotzdem)
void sensRead(Meas &m);     // einmal pro Takt aufrufen
void sensZeroGimbal();      // aktuelle Lage = 0° (Gimbal waagrecht halten)
void sensTare();            // Wägezelle auf 0 N (Rotoren stehen)
bool sensCalForce(float newtons);  // bekannte Kraft anliegen lassen, Skalierung rechnen
uint32_t sensHallCount(int i);     // Hall-Impulse seit dem Start (vorne 0, hinten 1)
class Print;
void sensScan(Print &out);         // I2C-Adressen auf beiden Bussen auflisten (nur im Stillstand)
