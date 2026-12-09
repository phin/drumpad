#include "strike.h"

uint8_t velocityFromPressure(float peak) {
  float v = (peak - StrikeDetector::ON_PRESSURE) /
            (StrikeDetector::FULL_PRESSURE - StrikeDetector::ON_PRESSURE);
  if (!(v > 0.0f)) v = 0.0f;  // also catches NaN
  if (v > 1.0f) v = 1.0f;
  return (uint8_t)(1.5f + v * 254.0f);
}

void StrikeDetector::configure(uint32_t long_press_us) {
  *this    = StrikeDetector();
  long_us_ = long_press_us;
}

void StrikeDetector::release() { phase_ = Phase::Idle; }

float StrikeDetector::pressure(int16_t counts) const {
  if (rest_ < MIN_REST) return 0.0f;
  if (counts < 0) counts = 0;
  return 1.0f - (float)counts / (float)rest_;
}

PressEvent StrikeDetector::hit(float peak, float now_pressure, uint32_t now_us, uint8_t& velocity) {
  velocity    = velocityFromPressure(peak);
  hit_us_     = now_us;
  hit_seen_   = true;
  long_fired_ = false;
  phase_      = now_pressure >= OFF_PRESSURE ? Phase::Held : Phase::Idle;
  return PressEvent::Short;
}

PressEvent StrikeDetector::update(int16_t counts, uint32_t now_us, uint8_t& velocity) {
  if (counts > rest_) rest_ = counts;
  float p = pressure(counts);

  switch (phase_) {
    case Phase::Idle:
      if (p < ON_PRESSURE || (hit_seen_ && now_us - hit_us_ < RETRIGGER_US)) return PressEvent::None;
      if (p >= FULL_PRESSURE) return hit(p, p, now_us, velocity);
      phase_    = Phase::Rising;
      onset_us_ = now_us;
      peak_     = p;
      return PressEvent::None;

    case Phase::Rising:
      if (p > peak_ && p < FULL_PRESSURE && now_us - onset_us_ < PEAK_WINDOW_US) {
        peak_ = p;
        return PressEvent::None;
      }
      return hit(p > peak_ ? p : peak_, p, now_us, velocity);

    case Phase::Held:
      if (p < OFF_PRESSURE) {
        phase_ = Phase::Idle;
        return PressEvent::None;
      }
      if (!long_fired_ && long_us_ > 0 && now_us - hit_us_ >= long_us_) {
        long_fired_ = true;
        return PressEvent::Long;
      }
      return PressEvent::None;
  }
  return PressEvent::None;
}
