#include "level_meter.h"

#include <math.h>

uint16_t peakAbs(const int16_t* samples, size_t count) {
  int peak = 0;
  for (size_t i = 0; i < count; ++i) {
    int v = samples[i] < 0 ? -(int)samples[i] : samples[i];
    if (v > peak) peak = v;
  }
  return peak > 32767 ? 32767 : (uint16_t)peak;
}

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
