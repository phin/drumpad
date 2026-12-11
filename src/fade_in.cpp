#include "fade_in.h"

float FadeIn::gain() const {
  if (pos_ < hold_) return 0.0f;
  if (pos_ >= hold_ + fade_) return 1.0f;
  float t = (float)(pos_ - hold_ + 1) / (float)fade_;
  return t * t;
}

void FadeIn::apply(int16_t* stereo, size_t frames) {
  for (size_t f = 0; f < frames && !done(); ++f) {
    float g = gain();
    stereo[2 * f]     = (int16_t)(stereo[2 * f] * g);
    stereo[2 * f + 1] = (int16_t)(stereo[2 * f + 1] * g);
    ++pos_;
  }
}
