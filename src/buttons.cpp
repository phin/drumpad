#include "buttons.h"

#include <Arduino.h>

void Button::begin(int pin, bool use_internal_pullup, PressMode mode,
                   uint16_t long_press_ms) {
  pin_ = pin;
  decoder_.configure(mode, long_press_ms);
  decoder_.armOnRelease();
  pinMode(pin_, use_internal_pullup ? INPUT_PULLUP : INPUT);
}

PressEvent Button::poll(uint32_t now_ms) {
  return decoder_.update(digitalRead(pin_) == LOW, now_ms);
}
