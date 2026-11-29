#pragma once
#include <stdint.h>

#include "looper.h"

// Whether the single-colour status LED is lit. One colour means each looper
// state is told apart by rhythm alone:
//   solid            recording
//   fast blink       overdubbing (~5 Hz)
//   short pulse/loop playing — lit for the first 80 ms of each pass, so it beats time
//   slow heartbeat   stopped (60 ms every 1.5 s), plus pad-hit ticks
//   dark             empty, plus pad-hit ticks
// `hit` is true while a recent pad hit should still show.
bool ledLit(LoopState state, uint32_t length_ms, uint32_t position_ms, bool hit, uint32_t now_ms);
