#include "statusled.h"

#include <Arduino.h>

#include "led_pattern.h"
#include "pins.h"

namespace {

constexpr uint32_t HIT_FLASH_MS = 120;

uint32_t hit_until_ms = 0;

void set(bool on) { digitalWrite(PIN_LED, on ? HIGH : LOW); }

}  // namespace

void statusled::begin() {
  pinMode(PIN_LED, OUTPUT);
  set(false);
}

void statusled::update(const UiSnapshot& s, uint32_t now_ms) {
  // Pad hits arrive as a bitmask covering the gap between frames; stretch them
  // so a hit stays visible for longer than one 40 ms frame.
  if (s.pad_hits) hit_until_ms = now_ms + HIT_FLASH_MS;
  set(ledLit(s.state, s.length_ms, s.position_ms, now_ms < hit_until_ms, now_ms));
}
