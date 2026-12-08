#pragma once
#include <stdint.h>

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

// Debounce and short/long discrimination for one momentary contact, fed the
// raw "is it pressed" level. Knows nothing about where that level comes from,
// so GPIO buttons and expander-read pads share it, and it runs in unit tests.
//
// The first edge after a quiet spell is accepted at once — a hit can't wait
// for a settling window — and further edges are ignored for DEBOUNCE_MS.
class PressDecoder {
public:
  static constexpr uint16_t DEBOUNCE_MS = 25;

  void configure(PressMode mode, uint16_t long_press_ms);

  // Ignore the contact until it has been seen released once, so a switch held
  // at power-up, or one the board pulls low, can't fire a press. Call after
  // configure().
  void armOnRelease() { armed_ = false; }

  // Returns at most one event per call.
  PressEvent update(bool raw_down, uint32_t now_ms);

  bool isDown() const { return pressed_; }

private:
  PressEvent awaitRelease(bool raw_down, uint32_t now_ms);

  PressMode mode_           = PressMode::Instant;
  uint16_t  long_ms_        = 0;
  bool      pressed_        = false;
  bool      long_fired_     = false;
  bool      changed_once_   = false;  // no lockout before the first edge
  bool      armed_          = true;
  uint32_t  last_change_ms_ = 0;
  uint32_t  press_start_ms_ = 0;
};
