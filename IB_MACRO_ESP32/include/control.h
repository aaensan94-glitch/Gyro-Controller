// control.h – Betriebsarten, Sollwerte und der Regeltakt
#pragma once
#include "sensors.h"

enum class Mode : uint8_t { IDLE, RUN, PROFILE, BALANCE, FAULT };
enum class Profile : uint8_t { NONE, STEP, RAMP, SINE };

struct Setpoints {               // kommt von den Befehlen (main.cpp)
  bool  useThrottle = true;      // true: Gas direkt (thr), false: Drehzahlregler (rpm)
  float thrUs  = 1000;
  float rpm    = 0;
  float deltaDeg = 0;            // Gimbal-Sollwert im Modus RUN
  Profile prof = Profile::NONE;
  float profA = 0, profB = 0, profC = 0;   // Amplitude, Dauer/Frequenz, Perioden
};

struct LogRow {
  uint32_t t;
  uint8_t mode;
  float rpmSet, rpm1, rpm2, thr1, thr2;
  float dSet, d1, d2;
  float forceN, tMeas, tExp;
  float roll, rollRate, yawRate, ubat;
};

void ctrlInit();
void ctrlCommand(const Setpoints &sp, Mode m);  // neuer Sollwert aus den Befehlen
void ctrlStop();                                 // sofort sicher, Fehler quittieren
void ctrlStep(const Meas &m, LogRow &row);       // ein Regeltakt (100 Hz)
Mode ctrlMode();
const char *ctrlFault();
const float *ctrlRpm();                          // Drehzahl vorne, hinten: gemessen oder geschätzt
void ctrlAbort(const char *why);                 // von aussen: sofort Fehler mit Grund (z. B. App weg)
void ctrlSetActive(uint8_t mask);                // welche Module Gas bekommen: 1 vorne, 2 hinten, 3 beide
uint8_t ctrlActive();
bool ctrlRunning();                              // Rotoren bekommen Gas (Modus RUN, PROFILE, BALANCE)
