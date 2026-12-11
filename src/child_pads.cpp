#include "child_pads.h"

#include "velocity.h"

void ChildPads::feed(const uint8_t* data, size_t len, uint32_t now_ms) {
  for (size_t i = 0; i < len; ++i) {
    LinkMessage m;
    if (!decoder_.feed((char)data[i], m)) continue;
    heard_ms_ = now_ms;
    if (!connected_) {
      connected_ = true;
      changed_   = true;
    }
    if (m.kind == LinkKind::Alive) {
      knob_ = m.value;
    } else if (count_ == QUEUE) {
      ++dropped_;
    } else {
      queue_[(head_ + count_++) % QUEUE] = m;
    }
  }
}

void ChildPads::poll(uint32_t now_ms, PressEvent out[PADS], uint8_t velocity[PADS]) {
  for (int i = 0; i < PADS; ++i) {
    out[i]      = PressEvent::None;
    velocity[i] = FULL_VELOCITY;
  }
  if (connected_ && now_ms - heard_ms_ > LOST_MS) {
    connected_ = false;
    changed_   = true;
  }
  // Events already received still play: the hit happened before the link went.
  while (count_ > 0 && out[queue_[head_].pad] == PressEvent::None) {
    const LinkMessage& m = queue_[head_];
    if (m.kind == LinkKind::Hit) {
      out[m.pad]      = PressEvent::Short;
      velocity[m.pad] = (uint8_t)m.value;
    } else {
      out[m.pad] = PressEvent::Long;
    }
    head_ = (head_ + 1) % QUEUE;
    --count_;
  }
}

bool ChildPads::takeConnectionChange(bool& now_connected) {
  if (!changed_) return false;
  changed_      = false;
  now_connected = connected_;
  return true;
}
