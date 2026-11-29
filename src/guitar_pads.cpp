#include "guitar_pads.h"

void GuitarPads::begin(I2cBus& bus, uint8_t addr, const uint8_t bits[PADS], PressMode mode,
                       uint16_t long_press_ms) {
  *this    = GuitarPads();
  bus_     = &bus;
  addr_    = addr;
  for (int i = 0; i < PADS; ++i) {
    bits_[i] = bits[i];
    pad_mask_ |= 1u << bits[i];
    decoders_[i].configure(mode, long_press_ms);
  }
}

bool GuitarPads::readPads(bool down[PADS]) {
  uint8_t raw[2];
  if (!bus_ || !bus_->read(addr_, raw, 2)) return false;
  uint16_t port = raw[0] | raw[1] << 8;  // P00–P07, then P10–P17
  // Every pin without a pad sits on the chip's weak pull-up and reads 1. A 0
  // there means a garbled read or SDA shorted low, not a hit.
  if ((port | pad_mask_) != 0xFFFF) return false;
  for (int i = 0; i < PADS; ++i) down[i] = !(port & (1u << bits_[i]));
  return true;
}

void GuitarPads::setConnected(bool c) {
  if (c != connected_) changed_ = true;
  connected_ = c;
}

void GuitarPads::poll(uint32_t now_ms, PressEvent out[PADS]) {
  for (int i = 0; i < PADS; ++i) out[i] = PressEvent::None;
  if (polled_ && now_ms - last_poll_ms_ < POLL_MS) return;
  polled_       = true;
  last_poll_ms_ = now_ms;

  bool down[PADS];
  if (readPads(down)) {
    failures_ = 0;
    setConnected(true);
    for (int i = 0; i < PADS; ++i) down_[i] = down[i];
  } else if (failures_ < GRACE_READS && ++failures_ == GRACE_READS) {
    setConnected(false);
    for (int i = 0; i < PADS; ++i) down_[i] = false;
  }
  // Within the grace window down_ keeps the last good reading.

  for (int i = 0; i < PADS; ++i) out[i] = decoders_[i].update(down_[i], now_ms);
}

bool GuitarPads::takeConnectionChange(bool& now_connected) {
  if (!changed_) return false;
  changed_      = false;
  now_connected = connected_;
  return true;
}
