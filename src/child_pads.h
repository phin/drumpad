#pragma once
#include <stddef.h>
#include <stdint.h>

#include "pad_link.h"
#include "press.h"

// The pedal's end of the link to the child ESP32 (pad_link.h). The child
// detects strikes itself and sends each one as it happens, so the pedal only
// passes them on, keeps the knob's latest reading, and watches the heartbeat.
class ChildPads {
public:
  static constexpr int      PADS    = LINK_PADS;
  static constexpr uint32_t LOST_MS = 500;  // the child says it's alive every 50 ms
  static constexpr int      QUEUE   = 8;

  // Bytes off the wire, as they come.
  void feed(const uint8_t* data, size_t len, uint32_t now_ms);

  // At most one event per pad per call: a second waits for the next. Fills
  // every slot; velocity[] is FULL_VELOCITY wherever there's no Short.
  void poll(uint32_t now_ms, PressEvent out[PADS], uint8_t velocity[PADS]);

  bool connected() const { return connected_; }

  // True once after each connect or disconnect, with the new state in `now`.
  bool takeConnectionChange(bool& now_connected);

  // The knob's last reading, 0..LINK_KNOB_MAX. Full until the child reports,
  // which is also what a child with no pot fitted sends.
  uint16_t knob() const { return knob_; }

  uint32_t rejected() const { return decoder_.rejected(); }  // garbled lines
  uint32_t dropped() const { return dropped_; }              // events the queue had no room for

private:
  LinkDecoder decoder_;
  LinkMessage queue_[QUEUE] = {};
  int         head_      = 0;
  int         count_     = 0;
  uint32_t    heard_ms_  = 0;
  bool        connected_ = false;
  bool        changed_   = false;
  uint16_t    knob_      = LINK_KNOB_MAX;
  uint32_t    dropped_   = 0;
};
