#pragma once
#include <stdint.h>

#include "i2c_bitbang.h"
#include "press.h"

// The FSR pads on the guitar, read through a PCF8575. Each FSR pulls its port
// pin low once pressed past the chip's input threshold; the PCF8575 can only
// say pressed or not, so there is no velocity.
class GuitarPads {
public:
  static constexpr int      PADS    = 3;
  static constexpr uint32_t POLL_MS = 2;  // ~0.3 ms per read at ~100 kHz
  // Failed reads tolerated before the unit counts as gone and its pads as
  // released. A single bad read mid-hold would otherwise end the hold and
  // re-strike the pad on the next good one.
  static constexpr int GRACE_READS = 5;

  void begin(I2cBus& bus, uint8_t addr, const uint8_t bits[PADS], PressMode mode,
             uint16_t long_press_ms);

  // Reads the expander at most every POLL_MS and writes one event per pad.
  void poll(uint32_t now_ms, PressEvent out[PADS]);

  bool connected() const { return connected_; }

  // True once after each connect or disconnect, with the new state in `now`.
  bool takeConnectionChange(bool& now_connected);

private:
  bool readPads(bool down[PADS]);
  void setConnected(bool c);

  I2cBus*      bus_      = nullptr;
  uint8_t      addr_     = 0;
  uint8_t      bits_[PADS] = {};
  uint16_t     pad_mask_ = 0;
  PressDecoder decoders_[PADS];
  bool         down_[PADS] = {};
  int          failures_ = 0;
  bool         connected_ = false;
  bool         changed_   = false;
  bool         polled_    = false;
  uint32_t     last_poll_ms_ = 0;
};
