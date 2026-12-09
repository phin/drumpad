#pragma once
#include <stdint.h>

#include "looper.h"

// Brightness of the single-colour status LED, as a PWM duty 0..255. One colour
// means each looper state is told apart by its rhythm; fading instead of
// switching makes the rhythms easier to read at a glance:
//   solid                  recording
//   quick full pulse       overdubbing, 2.5 per second
//   one pulse per loop     playing: full on the downbeat, faded out 300 ms later
//   slow dim breathing     stopped, one breath every 3 s, plus pad-hit flashes
//   dark                   empty, plus pad-hit flashes
// A pad hit flashes full and fades out over HIT_FADE_MS.
//
// The UI task redraws at 25 Hz, so every fade spans at least 6 frames.
namespace led {
constexpr uint32_t HIT_FADE_MS      = 250;
constexpr uint32_t DOWNBEAT_FADE_MS = 300;
constexpr uint32_t BREATH_MS        = 3000;
constexpr float    BREATH_PEAK      = 0.45f;  // perceived; well short of recording's solid
constexpr uint32_t OVERDUB_MS       = 400;
constexpr float    OVERDUB_FLOOR    = 0.1f;
constexpr uint32_t NO_HIT           = UINT32_MAX;
}  // namespace led

// `ms_since_hit` is how long ago the last pad hit landed, or led::NO_HIT.
uint8_t ledLevel(LoopState state, uint32_t length_ms, uint32_t position_ms,
                 uint32_t ms_since_hit, uint32_t now_ms);

// Perceived brightness 0..1 to PWM duty. The eye is far more sensitive at the
// dark end, so without the 2.2 gamma a linear fade would seem to snap off.
uint8_t ledDuty(float perceived);
