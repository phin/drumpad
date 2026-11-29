#pragma once
#include "uistate.h"

namespace display {

// What the bottom row shows. Loop position is the resting state; the other
// two are transient and take over for a moment after the user acts.
enum class Overlay : uint8_t { Position, Volume, Sample };

// Attaches to the codec's I2C bus and starts the SSD1306. Call after the
// codec's begin(), which owns bus init. Returns false if the panel does not
// ACK — the pedal stays fully playable headless, so callers warn, not halt.
bool begin();

void render(const UiSnapshot& s, Overlay overlay);

}  // namespace display
