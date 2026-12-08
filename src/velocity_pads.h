#pragma once
#include <stdint.h>

#include "i2c_bitbang.h"
#include "press.h"
#include "strike.h"

// The FSR pads on the guitar, read through an ADS1115 so each hit carries a
// velocity. The chip has one converter switched between its inputs, so the
// pads are read in turn: each poll collects the conversion started on an
// earlier poll, once it's had ads::READY_US, and starts the next pad's.
//
// A failed transfer is ridden out on the last state for GRACE_READS in a row,
// like GuitarPads; after that the unit counts as gone and any strike in
// progress is dropped.
class VelocityPads {
public:
  static constexpr int PADS        = 3;
  static constexpr int GRACE_READS = 5;

  void begin(I2cBus& bus, uint8_t addr, const uint8_t channels[PADS], uint32_t long_press_us);

  // At most one pad gets an event per call. velocity[] is FULL_VELOCITY
  // wherever there's no Short.
  void poll(uint32_t now_us, PressEvent out[PADS], uint8_t velocity[PADS]);

  bool connected() const { return connected_; }

  // True once after each connect or disconnect, with the new state in `now`.
  bool takeConnectionChange(bool& now_connected);

  // The last reading of each pad, for the boot log and bring-up.
  int16_t lastCounts(int pad) const { return counts_[pad]; }

private:
  void succeeded();
  void failed();

  I2cBus*        bus_      = nullptr;
  uint8_t        addr_     = 0;
  uint8_t        channels_[PADS] = {};
  StrikeDetector strikes_[PADS];
  int16_t        counts_[PADS] = {};
  int            current_     = 0;
  bool           converting_  = false;
  uint32_t       started_us_  = 0;
  int            failures_    = 0;
  bool           connected_   = false;
  bool           changed_     = false;
};
