#pragma once
#include <math.h>
#include <stdint.h>

// How hard a pad was hit: 1 is the softest, 255 full. Pads that can't sense
// pressure always report full. 0 only turns up in loops saved before velocity
// existed, and means full too.
constexpr uint8_t FULL_VELOCITY = 255;

// The softest hit sits this far below a full one. The span is in dB, so equal
// steps of velocity sound like equal steps of loudness.
constexpr float VELOCITY_RANGE_DB = 24.0f;

// Velocity → the sample's amplitude gain, 0..1.
inline float velocityGain(uint8_t velocity) {
  if (velocity == 0 || velocity >= FULL_VELOCITY) return 1.0f;
  float db = -VELOCITY_RANGE_DB * (float)(FULL_VELOCITY - velocity) / (float)(FULL_VELOCITY - 1);
  return powf(10.0f, db / 20.0f);
}
