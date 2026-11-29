#pragma once
#include "uistate.h"

namespace display {

// What the bottom row shows. Loop position is the resting state; the other
// two are transient and take over for a moment after the user acts.
enum class Overlay : uint8_t { Position, Volume, Sample };

// Starts Wire1 on IO22/IO5 and the SSD1306 on it. Call after the codec's
// begin(). Returns false if the panel does not ACK — the pedal stays fully
// playable headless, so callers warn, not halt.
bool begin();

void render(const UiSnapshot& s, Overlay overlay);

}  // namespace display
