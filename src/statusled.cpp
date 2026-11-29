#include "statusled.h"

#include "pins.h"

namespace {

constexpr uint32_t HIT_FLASH_MS = 120;

uint32_t hit_until_ms = 0;

void set(bool on) { digitalWrite(PIN_LED, on ? HIGH : LOW); }

}  // namespace

void statusled::begin() {
  pinMode(PIN_LED, OUTPUT);
  set(false);
}

void statusled::update(const UiSnapshot& s, uint32_t now_ms) {
  // Pad hits arrive as a bitmask covering the gap between frames; stretch them
  // so a hit stays visible for longer than one 40 ms frame.
  if (s.pad_hits) hit_until_ms = now_ms + HIT_FLASH_MS;
  bool hit = now_ms < hit_until_ms;

  // With one colour the patterns have to be told apart by rhythm alone:
  //   solid            recording
  //   fast blink       overdubbing
  //   short pulse/loop playing        (marks the downbeat)
  //   slow heartbeat   stopped
  //   dark + hit ticks empty
  switch (s.state) {
    case LoopState::Recording:
      set(true);
      return;

    case LoopState::Overdubbing:
      set(((now_ms / 100) & 1) == 0);  // ~5 Hz
      return;

    case LoopState::Playing:
      // Lit only at the top of each loop, so the LED beats time.
      set(s.length_ms > 0 && s.position_ms < 80);
      return;

    case LoopState::Stopped:
      set(hit || (now_ms % 1500) < 60);  // slow heartbeat
      return;

    case LoopState::Empty:
      set(hit);
      return;
  }
}
