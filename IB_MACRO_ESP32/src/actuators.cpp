// actuators.cpp – PWM mit dem LEDC-Baustein des ESP32, ohne Zusatz-Bibliothek
#include "actuators.h"
#include "config.h"
#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

static constexpr int PWM_FREQ = 50;      // 20 ms Periode, für Servos und Regler
static constexpr int PWM_BITS = 16;

// Kanal 0/1 = Regler, 2/3 = Servos
static void pwmInit(int ch, int pin) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)ch;
  ledcAttach(pin, PWM_FREQ, PWM_BITS);
#else
  ledcSetup(ch, PWM_FREQ, PWM_BITS);
  ledcAttachPin(pin, ch);
#endif
}

static void pwmUs(int ch, int pin, float us) {
  const uint32_t duty = (uint32_t)(us * ((1 << PWM_BITS) - 1) / 20000.0f);
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  (void)ch;
  ledcWrite(pin, duty);
#else
  (void)pin;
  ledcWrite(ch, duty);
#endif
}

void escWriteUs(int i, float us) {
  pwmUs(i, PIN_ESC[i], constrain(us, THR_MIN_US, THR_MAX_US));
}

void servoWriteDeg(int i, float deg) {
  deg = constrain(deg, -DELTA_MAX_DEG, DELTA_MAX_DEG);
  pwmUs(2 + i, PIN_SERVO[i], SERVO_US_CENTER + SERVO_TRIM_US[i] + SERVO_DIR[i] * deg * SERVO_US_PER_DEG);
}

void actSafe() {
  for (int i = 0; i < 2; i++) { escWriteUs(i, THR_MIN_US); servoWriteDeg(i, 0); }
}

void actInit() {
  for (int i = 0; i < 2; i++) { pwmInit(i, PIN_ESC[i]); pwmInit(2 + i, PIN_SERVO[i]); }
  actSafe();
}
