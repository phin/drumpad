#include "led_pattern.h"

#include <math.h>

namespace {

constexpr float TWO_PI_F = 6.2831853f;

// 1 at age 0, falling in a straight line to 0 at fade_ms.
float fadeOut(uint32_t age_ms, uint32_t fade_ms) {
  if (age_ms >= fade_ms) return 0.0f;
  return 1.0f - (float)age_ms / (float)fade_ms;
}

// Raised cosine: 1 at the start of each period, 0 half way through.
float wave(uint32_t now_ms, uint32_t period_ms) {
  float phase = (float)(now_ms % period_ms) / (float)period_ms;
  return 0.5f + 0.5f * cosf(TWO_PI_F * phase);
}

}  // namespace

uint8_t ledDuty(float perceived) {
  if (!(perceived > 0.0f)) return 0;  // also catches NaN
  if (perceived >= 1.0f) return 255;
  return (uint8_t)(255.0f * powf(perceived, 2.2f) + 0.5f);
}

uint8_t ledLevel(LoopState state, uint32_t length_ms, uint32_t position_ms,
                 uint32_t ms_since_hit, uint32_t now_ms) {
  float hit = fadeOut(ms_since_hit, led::HIT_FADE_MS);
  float p   = 0.0f;
  switch (state) {
    case LoopState::Recording:
      p = 1.0f;
      break;
    case LoopState::Overdubbing:
      p = led::OVERDUB_FLOOR + (1.0f - led::OVERDUB_FLOOR) * wave(now_ms, led::OVERDUB_MS);
      break;
    case LoopState::Playing:
      // Hits don't flash here: they would blur the beat the pulse is keeping.
      p = length_ms > 0 ? fadeOut(position_ms, led::DOWNBEAT_FADE_MS) : 0.0f;
      break;
    case LoopState::Stopped: {
      float breath = led::BREATH_PEAK * (1.0f - wave(now_ms, led::BREATH_MS));
      p = hit > breath ? hit : breath;
      break;
    }
    case LoopState::Empty:
      p = hit;
      break;
  }
  return ledDuty(p);
}
