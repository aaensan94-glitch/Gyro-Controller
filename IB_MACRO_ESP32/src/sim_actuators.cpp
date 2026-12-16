#include "actuators.h"
#include "sim_actuators.h"
#include "config.h"

static float escUs[2] = {THR_MIN_US, THR_MIN_US};
static float servoDeg[2] = {0, 0};

float simEscUs(int i) { return escUs[i]; }
float simServoDeg(int i) { return servoDeg[i]; }

void actInit() { actSafe(); }

void escWriteUs(int i, float us) {
  escUs[i] = constrain(us, THR_MIN_US, THR_MAX_US);
}

void servoWriteDeg(int i, float deg) {
  servoDeg[i] = constrain(deg, -DELTA_MAX_DEG, DELTA_MAX_DEG);
}

void actSafe() {
  for (int i = 0; i < 2; i++) {
    escWriteUs(i, THR_MIN_US);
    servoWriteDeg(i, 0);
  }
}
