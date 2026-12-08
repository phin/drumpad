#pragma once

constexpr int ADC_COUNTS = 4095;

// 12-bit pot reading → codec volume in [0, 1]. Zero is not silence: the
// driver maps it to the codec's lowest step, roughly −45 dB.
inline float scaleVolume(int counts) {
  if (counts < 0) counts = 0;
  if (counts > ADC_COUNTS) counts = ADC_COUNTS;
  return counts / (float)ADC_COUNTS;
}

// The ES8388 output step the audio driver writes for a 0..1 volume: percent,
// truncated to an int as the driver takes it, then divided by 3. 0..33.
inline int codecVolumeStep(float volume) {
  if (!(volume > 0.0f)) return 0;  // also catches NaN
  int pct = volume >= 1.0f ? 100 : (int)(volume * 100.0f);
  return pct / 3;
}

// That step in dB: step 0 is -45 dB, and each step adds 1.5 dB, to +4.5 dB.
inline float codecVolumeDb(float volume) { return -45.0f + 1.5f * codecVolumeStep(volume); }
