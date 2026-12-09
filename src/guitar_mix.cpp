#include "guitar_mix.h"

namespace {

int16_t saturate(int32_t v) {
  if (v > 32767) return 32767;
  if (v < -32768) return -32768;
  return (int16_t)v;
}

}  // namespace

uint16_t mixBlock(const int16_t* in, size_t frames, float guitar_level,
                  const int16_t* drums, size_t drum_frames, int16_t* out) {
  int peak = 0;
  for (size_t f = 0; f < frames; ++f) {
    int raw = in[2 * f + GUITAR_SLOT];
    int mag = raw < 0 ? -raw : raw;
    if (mag > peak) peak = mag;

    int32_t guitar = (int32_t)(raw * guitar_level);
    int32_t left   = guitar;
    int32_t right  = guitar;
    if (f < drum_frames) {
      left  += drums[2 * f];
      right += drums[2 * f + 1];
    }
    out[2 * f]     = saturate(left);
    out[2 * f + 1] = saturate(right);
  }
  return peak > 32767 ? 32767 : (uint16_t)peak;
}
