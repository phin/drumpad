#pragma once
#include "uistate.h"

// Single-colour status LED on GPIO 12. One pin means state has to be encoded
// in rhythm rather than hue, so each looper state gets a distinct pattern.
namespace statusled {

void begin();
void update(const UiSnapshot& s, uint32_t now_ms);

}  // namespace statusled
