#include "led_pattern.h"

bool ledLit(LoopState state, uint32_t length_ms, uint32_t position_ms, bool hit, uint32_t now_ms) {
  switch (state) {
    case LoopState::Recording:   return true;
    case LoopState::Overdubbing: return ((now_ms / 100) & 1) == 0;
    case LoopState::Playing:     return length_ms > 0 && position_ms < 80;
    case LoopState::Stopped:     return hit || (now_ms % 1500) < 60;
    case LoopState::Empty:       return hit;
  }
  return false;
}
