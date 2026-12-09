#pragma once
#include <stdint.h>

// ES8388 register writes that set up LINE IN for the ESP32 to read: which input
// pair feeds the ADC, its gain, and the mic bias off. The guitar reaches the
// output through the ESP32 (guitar_mix.h), not through the codec's own mixers.
//
// The codec can route LINE IN straight into its output mixers, and that was
// tried first (0x26 = 0x09 or 0x1B, 0x27/0x2A = 0xC0 or 0xD0). Every write read
// back, but nothing audible came out, even with the input gain at +24 dB
// clipping the ADC: on the bench, 2026-12-08. So the mixers stay as the audio
// driver sets them, DAC only.

struct CodecWrite {
  uint8_t reg;
  uint8_t value;
};

// Which ES8388 input pair the board's LINE IN jack lands on. LIN2: the ADC sees
// the guitar there.
enum class LineInput : uint8_t { Line1, Line2 };

constexpr int INPUT_WRITES = 3;

// Fills `out` with the writes in order and returns how many, or 0 if `cap` is
// too small. `pga_db` is the input gain, 0..24 dB in 3 dB steps, rounded down
// and clamped.
int inputWrites(LineInput input, int pga_db, CodecWrite* out, int cap);
