#pragma once
#include <Arduino.h>

enum class PressEvent : uint8_t { None, Short, Long };

enum class PressMode : uint8_t {
  // Short on the press edge, no long press. For anything that must land under
  // the finger with no possibility of delay.
  Instant,

  // Short deferred to release, Long the moment the threshold passes. A hold
  // cannot be ruled out until release, so Short has to wait — the cost of
  // giving one switch two functions.
  ShortLong,

  // Short on the press edge *and* Long at the threshold. For drum pads: the
  // hit fires immediately, and keeping the pad held is a separate gesture.
  InstantLong,
};

// Debounced momentary switch. Returns at most one event per poll().
class Button {
public:
  void begin(int pin, bool use_internal_pullup,
             PressMode mode = PressMode::Instant, uint16_t long_press_ms = 0);

  PressEvent poll(uint32_t now_ms);

  bool isDown() const { return pressed_; }

private:
  int       pin_            = -1;
  PressMode mode_           = PressMode::Instant;
  uint16_t  long_ms_        = 0;
  bool      pressed_        = false;
  bool      long_fired_     = false;
  uint32_t  last_change_ms_ = 0;
  uint32_t  press_start_ms_ = 0;
};
