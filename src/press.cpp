#include "press.h"

PressEvent PressDecoder::awaitRelease(bool raw_down, uint32_t now_ms) {
  if (raw_down) return PressEvent::None;
  // The release counts as an edge, so if it bounces the bounce is debounced
  // instead of being read as a fresh press.
  armed_          = true;
  changed_once_   = true;
  last_change_ms_ = now_ms;
  return PressEvent::None;
}

void PressDecoder::configure(PressMode mode, uint16_t long_press_ms) {
  *this    = PressDecoder();
  mode_    = mode;
  long_ms_ = long_press_ms;
}

PressEvent PressDecoder::update(bool raw_down, uint32_t now_ms) {
  if (!armed_) return awaitRelease(raw_down, now_ms);

  if (raw_down != pressed_) {
    // last_change_ms_ deliberately is not touched on a rejected edge, so the
    // same edge is re-examined on the next update and accepted once the
    // window has elapsed.
    if (changed_once_ && now_ms - last_change_ms_ < DEBOUNCE_MS) return PressEvent::None;
    changed_once_   = true;
    last_change_ms_ = now_ms;
    pressed_        = raw_down;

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
