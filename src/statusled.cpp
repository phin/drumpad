#include "statusled.h"

#include <Arduino.h>

#include "led_pattern.h"
#include "pins.h"

namespace {

// LEDC PWM. 25 kHz sits above hearing, so the LED's few milliamps switching
// on the shared ground can't whine into the audio. Nothing else in the
// firmware uses LEDC.
constexpr uint8_t  LED_CHANNEL = 6;
constexpr uint32_t PWM_HZ      = 25000;
constexpr uint8_t  PWM_BITS    = 8;

uint32_t last_hit_ms = 0;
bool     hit_seen    = false;

}  // namespace

void statusled::begin() {
  ledcSetup(LED_CHANNEL, PWM_HZ, PWM_BITS);
  ledcAttachPin(PIN_LED, LED_CHANNEL);
  ledcWrite(LED_CHANNEL, 0);
}

void statusled::update(const UiSnapshot& s, uint32_t now_ms) {
  // Pad hits arrive as a bitmask covering the gap between frames.
  if (s.pad_hits) {
    last_hit_ms = now_ms;
    hit_seen    = true;
  }
  uint32_t since = hit_seen ? now_ms - last_hit_ms : led::NO_HIT;
  ledcWrite(LED_CHANNEL, ledLevel(s.state, s.length_ms, s.position_ms, since, now_ms));
}
