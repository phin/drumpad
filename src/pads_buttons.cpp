#include "buttons.h"
#include "pads.h"
#include "pins.h"
#include "velocity.h"

namespace {

Button    btns[pads::COUNT];
const int PINS[pads::COUNT] = {PIN_PAD1, PIN_PAD2, PIN_PAD3};

}  // namespace

bool pads::begin(PressMode mode, uint16_t long_press_ms) {
  for (int i = 0; i < COUNT; ++i) btns[i].begin(PINS[i], /*use_internal_pullup=*/true, mode, long_press_ms);
  return true;
}

void pads::poll(uint32_t now_ms, PressEvent out[COUNT], uint8_t velocity[COUNT]) {
  for (int i = 0; i < COUNT; ++i) {
    out[i]      = btns[i].poll(now_ms);
    velocity[i] = FULL_VELOCITY;
  }
}

const char* pads::source() { return "buttons on IO19/IO23/IO18 (onboard KEY3–KEY5)"; }
