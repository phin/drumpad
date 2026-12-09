#pragma once
#include <stdint.h>

#include "looper.h"

// Snapshot handed from the audio core to the UI core once per loop().
// Everything the OLED and the status LED need, and nothing that would make the
// UI task reach back into the looper while the audio core is mutating it.
struct UiSnapshot {
  LoopState state       = LoopState::Empty;
  uint32_t  length_ms   = 0;
  uint32_t  position_ms = 0;
  uint8_t   layers      = 0;
  bool      muted       = false;
  uint8_t   pad_hits    = 0;     // bitmask; bit N set = pad N struck since last frame
  uint8_t   pad_velocity[3] = {255, 255, 255};  // each pad's latest hit, 1..255
  float     volume      = 0.0f;  // 0..1

  // Sample bank of the most recently struck pad. sample_name points into
  // samples.cpp's static storage, which outlives every frame — never freed,
  // so the snapshot can carry the pointer instead of copying the string.
  const char* sample_name    = nullptr;
  uint8_t     sample_index   = 0;
  uint8_t     sample_count   = 0;
  bool        sample_changed = false;  // accumulates like pad_hits

  // The guitar's peak since the UI core last looked, 0..32767. Set by the audio
  // core, which reads the ADC; accumulates as a maximum, like pad_hits.
  uint16_t input_peak = 0;

  // Filled in on the UI core from input_peak; the audio core never sets these.
  float input_level = 0.0f;  // 0..1, dB scale
  bool  input_clip  = false;
};
