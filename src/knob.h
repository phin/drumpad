#pragma once

// Where the volume knob is read. Exactly one implementation is built, chosen
// by the PlatformIO environment:
//   knob_local.cpp  env:guitar, env:buttons — the pot on the pedal's IO13
//   pads_child.cpp  env:with_child          — the pot on the guitar, read by
//                                             the child ESP32 and sent down the cable
// The UI core calls both, so they must be safe to call from core 0.
namespace knob {

void begin();

// Raw 12-bit reading, 0..4095; scaleVolume() (volume.h) takes it from there.
int counts();

}  // namespace knob
