#pragma once
#include <stdint.h>

// ES8388 register writes that put the LINE IN jack straight into the output
// mixers, next to the DAC, so the guitar is always heard with zero added
// latency. The path is analog: LINE IN → PGA (gain) → output mixer → headphone
// amp, and the volume pot scales it with the drums because the output volume
// registers sit after the mixer. The ADC also digitises the PGA output, which
// is what the OLED's input meter reads.
//
// The audio driver has no API for this, and its TX setup routes the DAC alone
// (0x27/0x2A = 0x90), which is why LINE IN used to be silent.

struct CodecWrite {
  uint8_t reg;
  uint8_t value;
};

// Which ES8388 input pair the board's LINE IN jack lands on. The schematic only
// shows the module's LINEINL/LINEINR pins, so this was settled by ear.
enum class LineInput : uint8_t { Line1, Line2 };

constexpr int MONITOR_WRITES = 6;

// Fills `out` with the writes in order and returns how many, or 0 if `cap` is
// too small. `pga_db` is the input gain, 0..24 dB in 3 dB steps, rounded down
// and clamped.
int monitorWrites(LineInput input, int pga_db, CodecWrite* out, int cap);
