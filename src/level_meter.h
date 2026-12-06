#pragma once
#include <stddef.h>
#include <stdint.h>

// Largest |sample| in a block of 16-bit samples, channels interleaved or not.
// -32768 counts as 32767 so the result always fits.
uint16_t peakAbs(const int16_t* samples, size_t count);

// The guitar input level for the OLED. Fed one block peak per frame, it reports
// 0..1 on a dB scale: an instant rise, a steady fall so a strum stays readable,
// and a clip flag held long enough to notice.
class LevelMeter {
public:
  static constexpr float    FLOOR_DB     = -48.0f;  // empty bar
  static constexpr float    FALL_DB_PER_S = 24.0f;  // full bar to empty in 2 s
  static constexpr uint16_t CLIP_PEAK    = 32000;   // ~-0.2 dBFS
  static constexpr uint32_t CLIP_HOLD_MS = 1000;

  void update(uint16_t peak, uint32_t now_ms);

  float level() const;                  // 0 at FLOOR_DB, 1 at full scale
  float db() const { return db_; }      // FLOOR_DB..0
  bool  clipped(uint32_t now_ms) const;

private:
  float    db_        = FLOOR_DB;
  uint32_t last_ms_   = 0;
  bool     started_   = false;
  uint32_t clip_ms_   = 0;
  bool     clip_seen_ = false;
};
