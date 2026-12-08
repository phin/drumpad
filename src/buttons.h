#pragma once
#include "press.h"

// A momentary switch on a GPIO, press reads LOW, decoded by PressDecoder.
// It counts presses only once it has been seen released, so a switch that's
// down at boot doesn't fire.
class Button {
public:
  void begin(int pin, bool use_internal_pullup,
             PressMode mode = PressMode::Instant, uint16_t long_press_ms = 0);

  PressEvent poll(uint32_t now_ms);

private:
  int          pin_ = -1;
  PressDecoder decoder_;
};
