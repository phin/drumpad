#include "level_meter.h"

#include <math.h>

void LevelMeter::update(uint16_t peak, uint32_t now_ms) {
  if (started_) {
    db_ -= FALL_DB_PER_S * (float)(now_ms - last_ms_) / 1000.0f;
    if (db_ < FLOOR_DB) db_ = FLOOR_DB;
  }
  started_ = true;
  last_ms_ = now_ms;

  float peak_db = peak == 0 ? FLOOR_DB : 20.0f * log10f(peak / 32767.0f);
  if (peak_db > db_) db_ = peak_db;

  if (peak >= CLIP_PEAK) {
    clip_seen_ = true;
    clip_ms_   = now_ms;
  }
}

float LevelMeter::level() const {
  float l = (db_ - FLOOR_DB) / -FLOOR_DB;
  return l < 0.0f ? 0.0f : l > 1.0f ? 1.0f : l;
}

bool LevelMeter::clipped(uint32_t now_ms) const {
  return clip_seen_ && now_ms - clip_ms_ < CLIP_HOLD_MS;
}
