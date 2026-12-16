#include "Arduino.h"
#include "config.h"
#include "control.h"
#include "sim_actuators.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>

static uint32_t nowMs = 0;

uint32_t millis() { return nowMs; }

static Meas healthySensors() {
  Meas m{};
  m.deltaOk[0] = m.deltaOk[1] = true;
  m.imuOk = true;
  m.ubat = 12.0f;
  return m;
}

static void tick(Meas &m, int count = 1) {
  LogRow row{};
  for (int i = 0; i < count; i++) {
    if (USE_HALL) {
      for (int module = 0; module < 2; module++) {
        if (m.rpm[module] == 0 && simEscUs(module) > 1100) m.rpm[module] = 1600;
        if (simEscUs(module) <= 1100 && m.rpm[module] == 1600) m.rpm[module] = 0;
      }
    }
    nowMs += 1000 / LOOP_HZ;
    ctrlStep(m, row);
  }
}

static bool check(bool ok, const char *name) {
  std::cout << (ok ? "[OK]   " : "[FAIL] ") << name << '\n';
  return ok;
}

static void reset(Meas &m) {
  ctrlStop();
  m = healthySensors();
  tick(m, 700);
  ctrlSetActive(3);
}

static int selfTest() {
  Meas m = healthySensors();
  ctrlInit();
  bool ok = true;
  ok &= check(std::fabs(simEscUs(0) - THR_MIN_US) < 0.01f &&
              std::fabs(simEscUs(1) - THR_MIN_US) < 0.01f,
              "start outputs are neutral");

  ctrlSetActive(1);
  Setpoints sp;
  sp.thrUs = 1300;
  sp.deltaDeg = 80;
  ctrlCommand(sp, Mode::RUN);
  tick(m, 900);
  ok &= check(std::fabs(simEscUs(0) - 1300.0f) < 0.1f &&
              std::fabs(simEscUs(1) - THR_MIN_US) < 0.1f,
              "front module ramps to its requested throttle; rear stays stopped");
  ok &= check(std::fabs(simServoDeg(0) - DELTA_MAX_DEG) < 0.1f &&
              std::fabs(simServoDeg(1) - DELTA_MAX_DEG) < 0.1f,
              "servo command is rate-limited and clamped to the configured angle");

  sp.thrUs = 1800;
  ctrlCommand(sp, Mode::RUN);
  tick(m, 1000);
  ok &= check(std::fabs(simEscUs(0) - THR_OPEN_MAX) < 0.1f,
              "direct throttle never exceeds THR_OPEN_MAX");

  reset(m);
  Setpoints run;
  run.thrUs = 1200;
  ctrlCommand(run, Mode::RUN);
  m.ubat = UBAT_MIN_V - 0.2f;
  tick(m);
  ok &= check(ctrlMode() == Mode::FAULT &&
              std::fabs(simEscUs(0) - THR_MIN_US) < 0.1f,
              "low battery fault returns motor outputs to neutral");

  ok &= check(USE_HALL,
              "Hall RPM measurement is enabled in the current hardware configuration");

  reset(m);
  ctrlCommand(run, Mode::RUN);
  m.deltaOk[0] = m.deltaOk[1] = false;
  tick(m, 10);
  ok &= check(ctrlMode() == Mode::FAULT &&
              std::fabs(simEscUs(0) - THR_MIN_US) < 0.1f,
              "missing enabled AS5600 feedback stops the motor outputs");

  reset(m);
  ctrlCommand(run, Mode::RUN);
  m.rpm[0] = RPM_LIMIT + RPM_OVER + 10;
  tick(m, 5);
  ok &= check(ctrlMode() == Mode::FAULT &&
              std::fabs(simEscUs(0) - THR_MIN_US) < 0.1f,
              "Hall overspeed fault returns motor outputs to neutral");

  reset(m);
  ctrlCommand(run, Mode::BALANCE);
  tick(m);
  ok &= check(ctrlMode() == Mode::FAULT &&
              std::fabs(simEscUs(0) - THR_MIN_US) < 0.1f,
              "balance mode is rejected when rotor speed is below its minimum");

  std::cout << (ok ? "\nSimulation passed.\n" : "\nSimulation failed.\n")
            << "This runs the real src/control.cpp with simulated sensors and mocked PWM.\n"
            << "It does not replace guarded, low-power hardware commissioning.\n";
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

static void sendCommand(const std::string &line, Setpoints &sp) {
  if (line == "x" || line == "stop") {
    ctrlStop();
    sp = Setpoints();
    return;
  }

  char cmd[16] = {};
  float a = 0, b = 0, c = 0;
  std::sscanf(line.c_str(), "%15s %f %f %f", cmd, &a, &b, &c);
  const std::string key(cmd);
  if (key == "mod") {
    const uint8_t mask = a == 1 ? 1 : a == 2 ? 2 : 3;
    ctrlSetActive(mask);
  } else if (key == "thr") {
    sp.thrUs = a;
    sp.useThrottle = true;
    ctrlCommand(sp, Mode::RUN);
  } else if (key == "rpm") {
    sp.useThrottle = false;
    sp.rpm = a;
    ctrlCommand(sp, Mode::RUN);
  } else if (key == "d") {
    sp.deltaDeg = a;
    sp.prof = Profile::NONE;
    ctrlCommand(sp, Mode::RUN);
  } else if (key == "step" || key == "ramp" || key == "sine") {
    sp.prof = key == "step" ? Profile::STEP : key == "ramp" ? Profile::RAMP : Profile::SINE;
    sp.profA = a;
    sp.profB = b;
    sp.profC = c;
    ctrlCommand(sp, Mode::PROFILE);
  } else if (key == "bal") {
    ctrlCommand(sp, Mode::BALANCE);
  } else {
    std::cout << "Supported: x, mod 1|2|12, thr <us>, rpm <n>, d <deg>, "
                 "step|ramp|sine ... , bal, tick <count>, status, quit\n";
  }
}

static int interactive() {
  std::cout << "SIMULATION ONLY - no real ESP32, sensors, ESC or servo are accessed.\n"
               "Commands are passed to the real control.cpp. Type 'quit' to exit.\n";
  Meas m = healthySensors();
  Setpoints sp;
  ctrlInit();
  std::string line;
  while (std::cout << "sim> " && std::getline(std::cin, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
      line.pop_back();
    }
    if (line == "quit") break;
    if (line == "status") {
      std::cout << "mode=" << static_cast<int>(ctrlMode())
                << " fault=" << ctrlFault()
                << " esc=" << simEscUs(0) << '/' << simEscUs(1)
                << " servo=" << simServoDeg(0) << '/' << simServoDeg(1)
                << " roll=" << m.rollDeg << " rpm=" << m.rpm[0] << '/' << m.rpm[1]
                << '\n';
      continue;
    }
    if (line.rfind("tick", 0) == 0) {
      int n = 100;
      std::sscanf(line.c_str(), "tick %d", &n);
      tick(m, std::max(1, n));
      continue;
    }
    if (line.rfind("sensor", 0) == 0) {
      std::sscanf(line.c_str(), "sensor %f %f %f %f", &m.rollDeg, &m.rollRateDps,
                  &m.rpm[0], &m.rpm[1]);
      continue;
    }
    sendCommand(line, sp);
    tick(m);
  }
  ctrlStop();
  tick(m);
  std::cout << "Simulation stopped. ESC outputs neutral.\n";
  return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
  if (argc > 1 && std::string(argv[1]) == "--interactive") return interactive();
  return selfTest();
}
