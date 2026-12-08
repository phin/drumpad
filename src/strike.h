#pragma once
#include <stdint.h>

#include "press.h"

// Turns one FSR pad's ADC readings into hits with a velocity.
//
// The FSR is the bottom leg of a divider with a resistor to 3V3, so pressing
// pulls the reading down. Pressure is 0..1 below the highest reading seen,
// which is the pad at rest. That follows the supply without a calibration
// step, and a pad held down at power-up can't fire: its reading just becomes
// the rest level until it's let go.
//
// A strike starts when pressure crosses ON_PRESSURE. Its Short is reported
// once the peak is known: on the first reading that stops rising, or once
// PEAK_WINDOW_US has passed. A strike already at FULL_PRESSURE can't get any
// louder, so it's reported straight away. Long follows if the pad is still
// held long_press_us after the hit, as PressMode::InstantLong does.
class StrikeDetector {
public:
  static constexpr float    ON_PRESSURE    = 0.15f;
  static constexpr float    OFF_PRESSURE   = 0.08f;   // hysteresis: a strike ends below this
  static constexpr float    FULL_PRESSURE  = 0.80f;   // full velocity from here up
  static constexpr uint32_t PEAK_WINDOW_US = 8000;
  static constexpr uint32_t RETRIGGER_US   = 25000;   // like the switches' debounce
  static constexpr int16_t  MIN_REST       = 8000;    // ~1 V: any lower and it isn't a divider

  void configure(uint32_t long_press_us);

  // One reading. Short once per strike, with `velocity` set to 1..255; Long
  // once if it's held. `velocity` is left alone otherwise.
  PressEvent update(int16_t counts, uint32_t now_us, uint8_t& velocity);

  // The unit went away: drop any strike in progress without firing.
  void release();

  bool  held() const { return phase_ == Phase::Held; }
  float pressure(int16_t counts) const;

private:
  enum class Phase : uint8_t { Idle, Rising, Held };

  PressEvent hit(float peak, float now_pressure, uint32_t now_us, uint8_t& velocity);

  Phase    phase_      = Phase::Idle;
  int16_t  rest_       = 0;
  float    peak_       = 0.0f;
  uint32_t onset_us_   = 0;
  uint32_t hit_us_     = 0;
  bool     hit_seen_   = false;
  bool     long_fired_ = false;
  uint32_t long_us_    = 0;
};

// Peak pressure → velocity: 1 at ON_PRESSURE, rising evenly to 255 at
// FULL_PRESSURE and above.
uint8_t velocityFromPressure(float peak);
