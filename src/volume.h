#pragma once

constexpr int ADC_COUNTS = 4095;

// 12-bit pot reading → codec volume in [0, 1]. Zero is not silence: the
// driver maps it to the codec's lowest step, roughly −45 dB.
inline float scaleVolume(int counts) {
  if (counts < 0) counts = 0;
  if (counts > ADC_COUNTS) counts = ADC_COUNTS;
  return counts / (float)ADC_COUNTS;
}
