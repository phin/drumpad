#pragma once
#include <stdint.h>

#include "press.h"

// Where the three drum pads come from. Exactly one implementation is built,
// chosen by the PlatformIO environment:
//   pads_guitar.cpp   env:guitar (default) — FSRs on the guitar, through an
//                     ADS1115 (with velocity) or a PCF8575 (on/off)
//   pads_buttons.cpp  env:buttons          — tact switches / onboard KEY3–KEY5
namespace pads {

constexpr int COUNT = 3;

// Claims the pad pins. Call after the codec's begin(). False if the pads'
// hardware didn't come up; the pedal still runs, the footswitches still work.
bool begin(PressMode mode, uint16_t long_press_ms);

// One event per pad, and each pad's velocity (FULL_VELOCITY unless it has a
// Short and its hardware senses pressure).
void poll(uint32_t now_ms, PressEvent out[COUNT], uint8_t velocity[COUNT]);

// For the boot log.
const char* source();

}  // namespace pads
