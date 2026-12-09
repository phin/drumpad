#pragma once
#include "uistate.h"

// UI runs on core 0 so a ~15 ms blocking I2C frame to the OLED never starves
// the StreamCopy pump on core 1.
//
// The display has its own bus (Wire1), so it cannot collide with the codec's
// I2C0. Codec volume writes still happen here rather than in loop(), simply to
// keep every blocking peripheral call off the audio core.
namespace ui {

// Applies a 0..1 volume. Invoked from the UI core only.
using VolumeSink = void (*)(float);

// Starts the core-0 task. Must be called after the codec's begin(), which
// owns bus init. Returns false if the OLED failed to init — the task still
// runs, since the pot and status LED do not depend on the panel.
bool begin(VolumeSink sink);

// The pot's latest raw reading, and the volume last handed to the codec. For
// logging from the audio core: two word-sized reads, so no lock.
struct PotReading {
  int   counts;
  float volume;
};
PotReading pot();

// Called from the audio core. Pad-hit bits accumulate until the UI core has
// drawn them, so a hit landing between frames is never dropped.
void publish(const UiSnapshot& s);

}  // namespace ui
