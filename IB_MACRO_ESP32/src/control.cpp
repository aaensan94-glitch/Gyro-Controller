// control.cpp – Drehzahl, Gimbal-Profile, Balance-Regler und Sicherheitsprüfungen
#include "control.h"
#include "actuators.h"
#include "config.h"

static portMUX_TYPE spMux = portMUX_INITIALIZER_UNLOCKED;
static Setpoints spCmd;                 // von main.cpp geschrieben
static volatile Mode modeCmd = Mode::IDLE;
static volatile bool newCmd = false, stopReq = false;

static Mode mode = Mode::IDLE;
static Setpoints sp;
static const char *fault = "";
static float rpmRamped = 0, integ[2] = {0, 0}, thrOut[2] = {1000, 1000};
static float dSet = 0;                  // Gimbal-Sollwert in Grad nach Begrenzung
static float profT = 0;                 // Zeit im Profil
static float dPrev[2] = {0, 0}, dRate[2] = {0, 0};   // gefilterte Gimbalrate, Grad/s
static uint32_t noHallMs = 0;
static float rpmUse[2] = {0, 0};        // Drehzahl für Regler und Log: gemessen (Hall) oder geschätzt
static int overCnt = 0, asErrCnt = 0;   // erst bei mehreren Takten hintereinander auslösen
static volatile const char *abortWhy = nullptr;   // von aussen gesetzt (App-Timeout), im Takt ausgeführt
static volatile uint8_t activeMask = 3;           // Bit 0 = Modul vorne, Bit 1 = Modul hinten

static inline float deg2rad(float d) { return d * 0.0174533f; }

void ctrlInit() { actSafe(); }

void ctrlCommand(const Setpoints &s, Mode m) {
  portENTER_CRITICAL(&spMux);
  spCmd = s; modeCmd = m; newCmd = true;
  portEXIT_CRITICAL(&spMux);
}
void ctrlStop() { stopReq = true; }
Mode ctrlMode() { return mode; }
const char *ctrlFault() { return fault; }

static void enterFault(const char *why) {
  fault = why; mode = Mode::FAULT;
  sp = Setpoints(); rpmRamped = 0; integ[0] = integ[1] = 0; dSet = 0;
}

const float *ctrlRpm() { return rpmUse; }
void ctrlAbort(const char *why) { abortWhy = why; }
void ctrlSetActive(uint8_t m) { activeMask = (m & 3) ? (m & 3) : 3; }
uint8_t ctrlActive() { return activeMask; }
bool ctrlRunning() { return mode == Mode::RUN || mode == Mode::PROFILE || mode == Mode::BALANCE; }

// Gimbal-Sollwert aus dem Profil; gibt false zurück, wenn das Profil fertig ist
static bool profileDelta(float t, float &d) {
  const float A = sp.profA;
  switch (sp.prof) {
    case Profile::STEP:   // step A T: 0 -> A, nach T Sekunden zurück auf 0
      d = (t < sp.profB) ? A : 0;
      return t < sp.profB + 1.0f;
    case Profile::RAMP: { // ramp A T: 1,5 s auf -A, dann in T Sekunden nach +A
      const float tw = 1.5f;
      if (t < tw) d = -A;
      else if (t < tw + sp.profB) d = -A + 2 * A * (t - tw) / sp.profB;
      else d = A;
      return t < tw + sp.profB + 1.0f;
    }
    case Profile::SINE:   // sine A f N: N Perioden mit Frequenz f
      d = A * sinf(2 * PI * sp.profB * t);
      return t < sp.profC / sp.profB;
    default:
      d = 0; return false;
  }
}

void ctrlStep(const Meas &m, LogRow &row) {
  // ---- Befehle übernehmen ----
  if (stopReq) { stopReq = false; mode = Mode::IDLE; fault = ""; sp = Setpoints(); integ[0] = integ[1] = 0; }
  if (abortWhy) { enterFault((const char *)abortWhy); abortWhy = nullptr; }
  if (newCmd && mode != Mode::FAULT) {
    portENTER_CRITICAL(&spMux);
    sp = spCmd; mode = modeCmd; newCmd = false;
    portEXIT_CRITICAL(&spMux);
    profT = 0;
  }

  // ---- Gimbalrate aus dem AS5600, Tiefpass ca. 8 Hz ----
  for (int i = 0; i < 2; i++) {
    const float r = (m.delta[i] - dPrev[i]) / DT;
    dRate[i] += 0.33f * (r - dRate[i]);
    dPrev[i] = m.delta[i];
  }

  // ---- Sicherheit ----
  // Drehzahl: mit Hall gemessen, sonst aus dem Gas geschätzt (Tiefpass mit SPIN_TAU_S)
  for (int i = 0; i < 2; i++) {
    if (USE_HALL) rpmUse[i] = m.rpm[i];
    else rpmUse[i] += (rpmFromThr(thrOut[i]) - rpmUse[i]) * DT / SPIN_TAU_S;
  }
  const float rpmMax = max(m.rpm[0], m.rpm[1]);        // Überdrehzahl: beide Rotoren, auch ein inaktiver
  bool noSignal = false;                                // nur aktive Module: Gas gegeben, aber kein Impuls
  for (int i = 0; i < 2; i++)
    if (((activeMask >> i) & 1) && thrOut[i] > 1100 && m.rpm[i] == 0) noSignal = true;
  if (m.ubat > UBAT_PRESENT_V && m.ubat < UBAT_MIN_V && mode != Mode::IDLE) enterFault("Akku leer");
  overCnt  = (USE_HALL && rpmMax > RPM_LIMIT + RPM_OVER) ? overCnt + 1 : 0;   // ohne Hall nicht prüfbar
  asErrCnt = (USE_AS5600 && (!m.deltaOk[0] || !m.deltaOk[1])) ? asErrCnt + 1 : 0;
  if (overCnt >= 5) enterFault("Ueberdrehzahl");                        // 50 ms lang zu schnell
  if (asErrCnt >= 10 && mode != Mode::IDLE) enterFault("AS5600 fehlt"); // 100 ms ohne Winkel
  noHallMs = (USE_HALL && noSignal) ? noHallMs + 1000 / LOOP_HZ : 0;
  if (noHallMs > HALL_TIMEOUT_MS) enterFault("kein Hall-Signal");

  // ---- Rotoren ----
  if (mode == Mode::IDLE || mode == Mode::FAULT) {
    thrOut[0] = thrOut[1] = THR_MIN_US; rpmRamped = 0; integ[0] = integ[1] = 0;
  } else if (sp.useThrottle || !USE_HALL) {
    // Gas direkt. Ohne Hall wird «rpm» über die zwei Messpunkte in Gas umgerechnet.
    const float want = sp.useThrottle ? sp.thrUs : thrFromRpm(min(sp.rpm, RPM_LIMIT));
    const float tgt = constrain(want, THR_MIN_US, THR_OPEN_MAX);
    for (int i = 0; i < 2; i++)            // hoch nur langsam, runter sofort
      thrOut[i] = (tgt > thrOut[i]) ? min(tgt, thrOut[i] + THR_RAMP_US * DT) : tgt;
  } else {
    const float target = constrain(sp.rpm, 0.0f, RPM_LIMIT);
    rpmRamped += constrain(target - rpmRamped, -RPM_RAMP * DT, RPM_RAMP * DT);
    for (int i = 0; i < 2; i++) {          // Vorsteuerung + PI, je Rotor
      const float e = rpmRamped - m.rpm[i];
      integ[i] = constrain(integ[i] + RPM_KI * e * DT, -200.0f, 200.0f);
      thrOut[i] = (rpmRamped < 1) ? THR_MIN_US
                : constrain(THR_MIN_US + RPM_FF * rpmRamped + RPM_KP * e + integ[i], THR_MIN_US, THR_MAX_US);
      if (rpmRamped < 1) integ[i] = 0;
    }
  }

  for (int i = 0; i < 2; i++)                // inaktives Modul: Regler bleibt auf Stopp
    if (!((activeMask >> i) & 1)) { thrOut[i] = THR_MIN_US; integ[i] = 0; }

  // ---- Gimbal ----
  float dTarget = 0;
  if (mode == Mode::RUN) {
    dTarget = sp.deltaDeg;
  } else if (mode == Mode::PROFILE) {
    profT += DT;
    if (!profileDelta(profT, dTarget)) { mode = Mode::RUN; sp.prof = Profile::NONE; sp.deltaDeg = 0; }
  } else if (mode == Mode::BALANCE) {
    // Scheren-Paar: Rollmoment T = J·(ω1·δ̇1·cos δ1 + ω2·δ̇2·cos δ2) ≈ 2·H·δ̇·cos δ
    const float w1 = rpmUse[0] * 0.10472f, w2 = rpmUse[1] * 0.10472f;   // rad/s
    if (!USE_AS5600 || min(rpmUse[0], rpmUse[1]) < BAL_RPM_MIN || !m.imuOk) {
      enterFault("Balance: Drehzahl, Gimbalgeber oder IMU fehlt");
    } else {
      const float Hsum = J_ROTOR * (w1 + w2);
      const float Tdes = -(BAL_KP * deg2rad(m.rollDeg) + BAL_KD * deg2rad(m.rollRateDps));
      const float c = max(cosf(deg2rad(dSet)), 0.3f);
      float rate = BAL_SIGN * Tdes / (Hsum * c) / 0.0174533f - BAL_KDSAT * dSet;  // Grad/s
      dTarget = dSet + constrain(rate, -DELTA_RATE_MAX, DELTA_RATE_MAX) * DT;
    }
  }
  if (mode == Mode::FAULT) {
    thrOut[0] = thrOut[1] = THR_MIN_US;
    dTarget = 0;
  }
  dSet += constrain(dTarget - dSet, -DELTA_RATE_MAX * DT, DELTA_RATE_MAX * DT);
  dSet = constrain(dSet, -DELTA_MAX_DEG, DELTA_MAX_DEG);

  // ---- Ausgänge ----
  for (int i = 0; i < 2; i++) { escWriteUs(i, thrOut[i]); servoWriteDeg(i, dSet); }

  // ---- Messgrössen fürs Log ----
  float tExp = 0;
  for (int i = 0; i < 2; i++)
    tExp += J_ROTOR * rpmUse[i] * 0.10472f * deg2rad(dRate[i]) * cosf(deg2rad(m.delta[i]));
  row.t = millis(); row.mode = (uint8_t)mode;
  row.rpmSet = sp.useThrottle ? 0 : (USE_HALL ? rpmRamped : min(sp.rpm, RPM_LIMIT));
  row.rpm1 = rpmUse[0]; row.rpm2 = rpmUse[1];
  row.thr1 = thrOut[0]; row.thr2 = thrOut[1];
  row.dSet = dSet; row.d1 = m.delta[0]; row.d2 = m.delta[1];
  row.forceN = m.forceN; row.tMeas = m.forceN * LEVER_M; row.tExp = tExp;
  row.roll = m.rollDeg; row.rollRate = m.rollRateDps; row.yawRate = m.yawRateDps; row.ubat = m.ubat;
}
