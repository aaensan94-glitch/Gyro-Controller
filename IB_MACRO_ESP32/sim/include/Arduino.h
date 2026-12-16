#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

using portMUX_TYPE = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0;
#define portENTER_CRITICAL(mux) ((void)(mux))
#define portEXIT_CRITICAL(mux) ((void)(mux))
#ifndef PI
#define PI 3.14159265358979323846
#endif

template <typename T>
T constrain(T value, T low, T high) {
  return std::min(std::max(value, low), high);
}

template <typename T>
T min(T a, T b) {
  return std::min(a, b);
}

template <typename T>
T max(T a, T b) {
  return std::max(a, b);
}

uint32_t millis();
