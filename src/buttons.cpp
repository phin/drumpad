#include "buttons.h"

namespace {
constexpr uint16_t DEBOUNCE_MS = 25;
}

void Button::begin(int pin, bool use_internal_pullup, PressMode mode,
                   uint16_t long_press_ms) {
  pin_     = pin;
  mode_    = mode;
  long_ms_ = long_press_ms;
  pinMode(pin_, use_internal_pullup ? INPUT_PULLUP : INPUT);
  pressed_        = false;
  long_fired_     = false;
  last_change_ms_ = 0;
  press_start_ms_ = 0;
}

PressEvent Button::poll(uint32_t now_ms) {
  bool raw = digitalRead(pin_) == LOW;

  if (raw != pressed_) {
    // Reject the transition until the contact has been stable long enough.
    // last_change_ms_ deliberately is not touched here, so the same edge is
    // re-examined on the next poll and accepted once the window elapses.
    if (now_ms - last_change_ms_ < DEBOUNCE_MS) return PressEvent::None;
    last_change_ms_ = now_ms;
    pressed_        = raw;

    if (pressed_) {
      press_start_ms_ = now_ms;
      long_fired_     = false;
      if (mode_ != PressMode::ShortLong) return PressEvent::Short;
    } else if (mode_ == PressMode::ShortLong && !long_fired_) {
      return PressEvent::Short;  // released before the hold threshold
    }
    return PressEvent::None;
  }

  if (pressed_ && mode_ != PressMode::Instant && !long_fired_ &&
      now_ms - press_start_ms_ >= long_ms_) {
    long_fired_ = true;
    return PressEvent::Long;
  }
  return PressEvent::None;
}
