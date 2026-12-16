// sensors.cpp – AS5600, HX711, Hall, Akku, BNO055
#include "sensors.h"
#include "config.h"
#include <Wire.h>
#include <Preferences.h>
#include <Adafruit_BNO055.h>

static constexpr uint8_t AS5600_ADDR = 0x36;   // fest, darum zwei I2C-Busse
static constexpr uint32_t HALL_MIN_US = 4000;  // kürzer = Störimpuls (> 15 000 U/min)

static TwoWire &bus0 = Wire;    // BNO055 + AS5600 vorne
static TwoWire &bus1 = Wire1;   // AS5600 hinten
static Adafruit_BNO055 bno(55, 0x28, &Wire);
static bool imuPresent = false;
static Preferences prefs;

static uint16_t asZero[2] = {0, 0};
static int32_t  hxTare = 0, hxLast = 0;
static float    hxCountsPerN = 1.0f;
static float    ubatFilt = 0;
static portMUX_TYPE hxMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool reqZero = false;   // wird im Regeltakt erledigt, damit nur ein Task I2C benutzt

// ---------- Hall: ein Impuls pro Umdrehung ----------
// Littelfuse 55100-3H: Ausgang zieht nach GND, solange der Südpol des Magneten über dem Sensor ist -> fallende Flanke
static volatile uint32_t hallLast[2] = {0, 0}, hallPeriod[2] = {0, 0}, hallCount[2] = {0, 0};
static void IRAM_ATTR hallEdge(int i) {
  const uint32_t t = micros(), dt = t - hallLast[i];
  if (dt > HALL_MIN_US) { hallPeriod[i] = dt; hallLast[i] = t; hallCount[i]++; }
}
uint32_t sensHallCount(int i) { return hallCount[i & 1]; }   // für die Prüfung von Hand: ein Impuls pro Umdrehung
static void IRAM_ATTR hall0() { hallEdge(0); }
static void IRAM_ATTR hall1() { hallEdge(1); }

static float hallRpm(int i) {
  const uint32_t last = hallLast[i], per = hallPeriod[i];
  if (per == 0 || micros() - last > 500000) return 0;   // 0,5 s ohne Impuls = steht
  return 60.0e6f / per;
}

// ---------- AS5600: Rohwinkel 12 Bit ----------
static bool as5600Raw(TwoWire &w, uint16_t &raw) {
  w.beginTransmission(AS5600_ADDR);
  w.write(0x0C);                                  // RAW ANGLE, High-Byte
  if (w.endTransmission(false) != 0) return false;
  if (w.requestFrom(AS5600_ADDR, (uint8_t)2) != 2) return false;
  const uint8_t hi = w.read();
  const uint8_t lo = w.read();
  raw = ((uint16_t)(hi & 0x0F) << 8) | lo;
  return true;
}

static float asDeg(int i, uint16_t raw) {
  int d = (int)raw - (int)asZero[i];
  if (d > 2048) d -= 4096;
  if (d < -2048) d += 4096;
  return AS_DIR[i] * d * (360.0f / 4096.0f);
}

// ---------- HX711: 24 Bit, Kanal A, Verstärkung 128 ----------
// Liefert nur dann einen Wert, wenn der HX711 bereit ist (blockiert nicht).
static bool hx711Read(int32_t &out) {
  if (digitalRead(PIN_HX_DT)) return false;
  uint32_t v = 0;
  portENTER_CRITICAL(&hxMux);                     // SCK darf nicht länger als 60 µs high sein
  for (int k = 0; k < 24; k++) {
    digitalWrite(PIN_HX_SCK, HIGH); delayMicroseconds(1);
    v = (v << 1) | (uint32_t)digitalRead(PIN_HX_DT);
    digitalWrite(PIN_HX_SCK, LOW);  delayMicroseconds(1);
  }
  digitalWrite(PIN_HX_SCK, HIGH); delayMicroseconds(1);   // 25. Puls: wieder Kanal A, 128
  digitalWrite(PIN_HX_SCK, LOW);
  portEXIT_CRITICAL(&hxMux);
  if (v & 0x800000) v |= 0xFF000000;              // Vorzeichen erweitern
  out = (int32_t)v;
  return true;
}

bool sensInit() {
  if (USE_HX711) {
    pinMode(PIN_HX_DT, INPUT);
    pinMode(PIN_HX_SCK, OUTPUT);
    digitalWrite(PIN_HX_SCK, LOW);
  }
  if (USE_HALL) {
    for (int i = 0; i < 2; i++) pinMode(PIN_HALL[i], INPUT); // 34/35 have no internal pull-up
  }
  if (USE_HALL) {
    attachInterrupt(digitalPinToInterrupt(PIN_HALL[0]), hall0, FALLING);
    attachInterrupt(digitalPinToInterrupt(PIN_HALL[1]), hall1, FALLING);
  }

  bus0.begin(PIN_SDA0, PIN_SCL0, 100000);
  if (USE_AS5600) bus1.begin(PIN_SDA1, PIN_SCL1, 400000);

  if (USE_AS5600 || USE_HX711) {
    prefs.begin("pphb", false);
    if (USE_AS5600) {
      asZero[0] = prefs.getUShort("as0", 0);
      asZero[1] = prefs.getUShort("as1", 0);
    }
    if (USE_HX711) hxCountsPerN = prefs.getFloat("hxk", 1.0f);
  }

  imuPresent = bno.begin(OPERATION_MODE_IMUPLUS);   // ohne Magnetometer: Motoren stören es
  return imuPresent;
}

void sensRead(Meas &m) {
  for (int i = 0; i < 2; i++) m.rpm[i] = USE_HALL ? hallRpm(i) : 0;

  if (USE_AS5600) {
    uint16_t raw[2];
    m.deltaOk[0] = as5600Raw(bus0, raw[0]);
    m.deltaOk[1] = as5600Raw(bus1, raw[1]);
    if (reqZero && m.deltaOk[0] && m.deltaOk[1]) {
      asZero[0] = raw[0]; asZero[1] = raw[1];
      prefs.putUShort("as0", raw[0]); prefs.putUShort("as1", raw[1]);
      reqZero = false;
    }
    for (int i = 0; i < 2; i++) if (m.deltaOk[i]) m.delta[i] = asDeg(i, raw[i]);
  } else {
    m.delta[0] = m.delta[1] = 0;
    m.deltaOk[0] = m.deltaOk[1] = false;
  }

  if (USE_HX711) {
    int32_t c;
    m.forceNew = hx711Read(c);
    if (m.forceNew) hxLast = c;
    m.forceN = (hxLast - hxTare) / hxCountsPerN;
  } else {
    m.forceN = 0;
    m.forceNew = false;
  }

  m.imuOk = imuPresent;
  if (imuPresent) {
    imu::Vector<3> e = bno.getVector(Adafruit_BNO055::VECTOR_EULER);      // Grad
    imu::Vector<3> g = bno.getVector(Adafruit_BNO055::VECTOR_GYROSCOPE);  // Grad/s
    m.rollDeg     = IMU_ROLL_SIGN * (IMU_ROLL_EULER == 1 ? e.y() : e.z());
    m.rollRateDps = IMU_ROLL_SIGN * IMU_RATE_SIGN * g[IMU_ROLL_GYRO];
    m.yawRateDps  = g[IMU_YAW_GYRO];
  }

  const float u = analogReadMilliVolts(PIN_UBAT) * UBAT_DIVIDER / 1000.0f;
  ubatFilt = (ubatFilt == 0) ? u : ubatFilt + 0.05f * (u - ubatFilt);   // glätten
  m.ubat = ubatFilt;
}

void sensZeroGimbal() { if (USE_AS5600) reqZero = true; }

void sensTare() { if (USE_HX711) hxTare = hxLast; }

bool sensCalForce(float newtons) {
  if (!USE_HX711 || newtons == 0 || hxLast == hxTare) return false;
  hxCountsPerN = (hxLast - hxTare) / newtons;
  prefs.putFloat("hxk", hxCountsPerN);
  return true;
}

// ---------- I2C-Suche für die Inbetriebnahme ----------
void sensScan(Print &out) {
  TwoWire *bus[2] = {&bus0, &bus1};
  const int busCount = USE_AS5600 ? 2 : 1;
  for (int k = 0; k < busCount; k++) {
    out.printf("# I2C %d (%s):", k, k == 0 ? "GPIO 21/22" : "GPIO 32/33");
    int n = 0;
    for (uint8_t a = 1; a < 127; a++) {
      bus[k]->beginTransmission(a);
      if (bus[k]->endTransmission() == 0) {
        out.printf(" 0x%02X%s", a, a == AS5600_ADDR ? " AS5600" : (a == 0x28 || a == 0x29) ? " BNO055" : "");
        n++;
      }
    }
    out.println(n ? "" : " nichts gefunden");
  }
  out.println(USE_AS5600
      ? F("# erwartet: I2C 0 = 0x28 BNO055 + 0x36 AS5600 vorne, I2C 1 = 0x36 AS5600 hinten")
      : F("# erwartet: I2C 0 = 0x28 BNO055"));
}
