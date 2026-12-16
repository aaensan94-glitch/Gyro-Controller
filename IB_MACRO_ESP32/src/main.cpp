// main.cpp – PPHB Funktionsmuster: Wippe mit zwei Kreiselmodulen
// Regeltakt 100 Hz als eigener Task auf Kern 1. loop() liest Befehle (USB und App) und schreibt das Log.
#include <Arduino.h>
#include "config.h"
#include "sensors.h"
#include "actuators.h"
#include "control.h"
#include "webapp.h"

static QueueHandle_t logQ;
static volatile bool logOn = true;
static Meas meas;                       // letzter Messwert, für «?», die App und die Kalibrierung
static bool appOwns = false;            // der letzte Fahrbefehl kam aus der App: dann wacht der App-Timeout

// ---------- Regel-Task: misst, regelt, schreibt eine Logzeile ----------
static void controlTask(void *) {
  TickType_t next = xTaskGetTickCount();
  LogRow row;
  for (;;) {
    sensRead(meas);
    ctrlStep(meas, row);
    if (logOn) xQueueSend(logQ, &row, 0);      // volle Queue: Zeile verwerfen, nie warten
    digitalWrite(PIN_LED, ctrlMode() == Mode::FAULT ? (millis() / 100) % 2
                          : ctrlMode() == Mode::IDLE ? (millis() / 1000) % 2 : HIGH);
    vTaskDelayUntil(&next, pdMS_TO_TICKS(1000 / LOOP_HZ));
  }
}

// ---------- Befehle: über USB (Serieller Monitor, tools/pphb_log.py) und aus der App ----------
static void help(Print &out) {
  out.println(F("# x | stop        alles aus, Fehler quittieren"));
  out.println(F("# mod 1|2|12      welche Module laufen: 1 vorne, 2 hinten, 12 beide (nur im Stillstand)"));
  out.println(F("# thr <us>        Gas direkt, z. B. thr 1150 (max 1400)"));
  out.println(USE_HALL ? F("# rpm <n>         Drehzahlregler, z. B. rpm 2000")
                       : F("# rpm <n>         Gas aus der Kalibrierung (ohne Hall, erst CAL_RPM eintragen)"));
  out.println(F("# d <grad>        Gimbalwinkel"));
  out.println(F("# step <A> <T>    Sprung auf A Grad, nach T s zurück"));
  out.println(F("# ramp <A> <T>    von -A nach +A in T s"));
  out.println(F("# sine <A> <f> <N> Sinus, f in Hz, N Perioden"));
  out.println(F("# bal             Balance-Regler (nur Wippe frei!)"));
  out.println(F("# zero | tare | cal <N> | scan | log 0/1 | ?"));
}

static const char *modeName(Mode m) {
  switch (m) {
    case Mode::IDLE: return "Stillstand";
    case Mode::RUN: return "Betrieb";
    case Mode::PROFILE: return "Profil";
    case Mode::BALANCE: return "Balance";
    default: return "Fehler";
  }
}

static const char *modName(uint8_t m) { return m == 1 ? "vorne" : m == 2 ? "hinten" : "beide"; }

static Setpoints cur;   // zuletzt gesendete Sollwerte (Drehzahl bleibt bei d/step/ramp erhalten)

static void handle(String line, Print &out, bool fromApp) {
  line.trim();
  if (line.isEmpty()) return;
  float a = 0, b = 0, c = 0;
  char cmd[12] = {0};
  sscanf(line.c_str(), "%11s %f %f %f", cmd, &a, &b, &c);
  const String k(cmd);

  if (k == "x" || k == "stop") { ctrlStop(); cur = Setpoints(); appOwns = false; out.println(F("# STOPP")); return; }
  if (ctrlMode() == Mode::FAULT) { out.printf("# FEHLER: %s – erst «x»\n", ctrlFault()); return; }

  const bool drive = (k == "thr" || k == "rpm" || k == "d" || k == "step" || k == "ramp" || k == "sine" || k == "bal");
  if (k == "thr")       { cur.useThrottle = true;  cur.thrUs = a; ctrlCommand(cur, Mode::RUN); }
  else if (k == "rpm")  {
    if (!USE_HALL && !rpmCalOk()) { out.println(F("# ohne Hall: erst CAL_RPM in config.h eintragen, bis dahin «thr»")); return; }
    cur.useThrottle = false; cur.rpm = a; ctrlCommand(cur, Mode::RUN);
  }
  else if (k == "d")    { cur.deltaDeg = a; cur.prof = Profile::NONE; ctrlCommand(cur, Mode::RUN); }
  else if (k == "step" || k == "ramp" || k == "sine") {
    if (b <= 0 || (k == "sine" && c <= 0)) { out.println(F("# Werte fehlen")); return; }
    Setpoints p = cur;
    p.prof = (k == "step") ? Profile::STEP : (k == "ramp") ? Profile::RAMP : Profile::SINE;
    p.profA = a; p.profB = b; p.profC = c;
    ctrlCommand(p, Mode::PROFILE);
  }
  else if (k == "bal")  {
    if (!USE_HALL && !rpmCalOk()) { out.println(F("# Balance gesperrt: Drehzahl nicht kalibriert (CAL_RPM)")); return; }
    if (!USE_AS5600) { out.println(F("# Balance gesperrt: Gimbalwinkelgeber fehlt")); return; }
    if (ctrlActive() != 3) { out.println(F("# Balance braucht beide Module: erst «x», dann «mod 12»")); return; }
    ctrlCommand(cur, Mode::BALANCE);
  }
  else if ((k == "zero" || k == "tare" || k == "cal" || k == "mod" || k == "scan") && ctrlMode() != Mode::IDLE) {
    out.println(F("# nur im Stillstand: erst «x»"));
    return;
  }
  else if (k == "mod")  {
    const int m = (int)a;
    if (m != 1 && m != 2 && m != 12 && m != 3) { out.println(F("# mod 1 (vorne), mod 2 (hinten) oder mod 12 (beide)")); return; }
    ctrlSetActive(m == 12 ? 3 : (uint8_t)m);
    out.printf("# aktive Module: %s\n", modName(ctrlActive()));
  }
  else if (k == "scan") { sensScan(out); }
  else if (k == "zero") { sensZeroGimbal(); out.println(F("# Gimbal-Nullpunkt gespeichert")); }
  else if (k == "tare") { sensTare(); out.println(F("# Waegezelle auf 0")); }
  else if (k == "cal")  { out.println(sensCalForce(a) ? F("# Skalierung gespeichert") : F("# cal fehlgeschlagen")); }
  else if (k == "log")  { logOn = (a != 0); }
  else if (k == "?") {
    out.printf("# Modus %s %s | Module %s | U %.2f V | n %s%.0f/%.0f | d %.1f/%.1f | F %.2f N | Roll %.1f\n",
               modeName(ctrlMode()), ctrlFault(), modName(ctrlActive()), meas.ubat, USE_HALL ? "" : "geschaetzt ",
               ctrlRpm()[0], ctrlRpm()[1], meas.delta[0], meas.delta[1], meas.forceN, meas.rollDeg);
    if (USE_HALL) out.printf("# Hall-Impulse %lu/%lu (Rotor von Hand drehen: +1 pro Umdrehung)\n",
                             (unsigned long)sensHallCount(0), (unsigned long)sensHallCount(1));
  }
  else { help(out); return; }

  if (drive) {
    appOwns = fromApp;                    // USB übernimmt, sobald dort ein Fahrbefehl kommt
    out.printf("# ok: %s\n", line.c_str());
  }
}

// ---------- für die App ----------
static void appCommand(const String &line, Print &out) { handle(line, out, true); }

static void jv(String &s, float v, int dec) {   // Zahl oder null (JSON kennt kein NaN)
  if (isfinite(v)) s += String(v, (unsigned int)dec); else s += "null";
}
static const char *jb(bool b) { return b ? "true" : "false"; }

static void appStatus(String &json) {
  const float *r = ctrlRpm();
  json.reserve(420);
  json = "{\"mode\":\"";  json += modeName(ctrlMode());
  json += "\",\"fault\":\""; json += ctrlFault();
  json += "\",\"mod\":\"";   json += modName(ctrlActive());
  json += "\",\"app\":";      json += jb(appOwns);
  json += ",\"ubat\":";        jv(json, meas.ubat, 2);
  json += ",\"rpm\":[";        jv(json, r[0], 0); json += ','; jv(json, r[1], 0);
  json += "],\"d\":[";         jv(json, meas.delta[0], 1); json += ','; jv(json, meas.delta[1], 1);
  json += "],\"dOk\":[";       json += jb(meas.deltaOk[0]); json += ','; json += jb(meas.deltaOk[1]);
  json += "],\"F\":";          jv(json, meas.forceN, 2);
  json += ",\"roll\":";        jv(json, meas.rollDeg, 1);
  json += ",\"imu\":";         json += jb(meas.imuOk);
  json += ",\"hall\":[";       json += (unsigned long)sensHallCount(0); json += ','; json += (unsigned long)sensHallCount(1);
  json += "],\"useHall\":";    json += jb(USE_HALL);
  json += ",\"rpmLimit\":";    json += (int)RPM_LIMIT;
  json += ",\"thrMax\":";      json += (int)THR_OPEN_MAX;
  json += ",\"dMax\":";        json += (int)DELTA_MAX_DEG;
  json += '}';
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  actInit();                              // Regler sehen sofort 1000 µs
  Serial.begin(460800);
  delay(3000);                            // Regler scharf schalten lassen (Pieptöne)
  Serial.println(sensInit() ? F("# BNO055 ok") : F("# BNO055 fehlt – Balance gesperrt"));
  if (!USE_HALL) Serial.println(rpmCalOk() ? F("# ohne Hall: Drehzahl aus CAL_THR/CAL_RPM geschaetzt")
                                           : F("# ohne Hall: Drehzahl unbekannt, nur «thr» bis 1400"));
  else           Serial.println(F("# Hall an: Drehzahl gemessen, Ueberdrehzahl und fehlendes Signal werden ueberwacht"));
  Serial.printf("# Sensoren: BNO055=auto, AS5600=%s, HX711=%s, Hall=%s\n",
                USE_AS5600 ? "an" : "aus", USE_HX711 ? "an" : "aus", USE_HALL ? "an" : "aus");
  ctrlInit();
  logQ = xQueueCreate(64, sizeof(LogRow));
  xTaskCreatePinnedToCore(controlTask, "ctrl", 6144, nullptr, 5, nullptr, 1);
  if (USE_WIFI) {
    appBegin(appCommand, appStatus);
    Serial.printf("# App: WLAN «%s» verbinden, dann im Browser http://192.168.4.1 oeffnen\n", WIFI_SSID);
  }
  Serial.println(F("# t_ms,mode,rpm_set,rpm1,rpm2,thr1,thr2,d_set,d1,d2,F_N,T_meas,T_exp,roll,roll_rate,yaw_rate,ubat"));
  help(Serial);
}

void loop() {
  static String buf;
  while (Serial.available()) {
    const char ch = Serial.read();
    if (ch == '\n' || ch == '\r') { handle(buf, Serial, false); buf = ""; }
    else if (buf.length() < 60) buf += ch;
  }
  if (USE_WIFI) {
    appLoop();
    // Sicherheitsnetz: Hat die App die Rotoren gestartet und meldet sich nicht mehr, stoppt alles.
    if (appOwns && ctrlRunning() && millis() - appLastSeenMs() > APP_TIMEOUT_MS) {
      ctrlAbort("App-Verbindung weg");
      appOwns = false;
      cur = Setpoints();
      Serial.println(F("# App-Verbindung weg: STOPP"));
    }
  }
  LogRow r;
  while (xQueueReceive(logQ, &r, 0) == pdTRUE) {
    Serial.printf("D,%lu,%u,%.0f,%.0f,%.0f,%.0f,%.0f,%.2f,%.2f,%.2f,%.3f,%.4f,%.4f,%.2f,%.2f,%.2f,%.2f\n",
                  (unsigned long)r.t, r.mode, r.rpmSet, r.rpm1, r.rpm2, r.thr1, r.thr2,
                  r.dSet, r.d1, r.d2, r.forceN, r.tMeas, r.tExp, r.roll, r.rollRate, r.yawRate, r.ubat);
  }
  delay(2);
}
