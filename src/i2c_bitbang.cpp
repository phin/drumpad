#include "i2c_bitbang.h"

bool BitBangI2c::sclHigh() {
  io_.scl(true);
  for (int i = 0; i < STRETCH_LIMIT; ++i) {
    if (io_.readScl()) return true;
    io_.wait();
  }
  return false;
}

bool BitBangI2c::begin() {
  io_.sda(true);
  if (!sclHigh()) return false;
  io_.wait();
  // Nine clocks are enough for any slave to finish shifting out its byte and
  // let go of SDA.
  for (int i = 0; i < 9 && !io_.readSda(); ++i) {
    io_.scl(false);
    io_.wait();
    if (!sclHigh()) return false;
    io_.wait();
  }
  if (!io_.readSda()) return false;
  stop();
  return true;
}

bool BitBangI2c::start() {
  io_.sda(true);
  if (!sclHigh()) return false;
  io_.wait();
  if (!io_.readSda()) return false;  // something else is holding the bus
  io_.sda(false);
  io_.wait();
  io_.scl(false);
  io_.wait();
  return true;
}

void BitBangI2c::stop() {
  io_.scl(false);
  io_.sda(false);
  io_.wait();
  sclHigh();  // best effort: a stuck bus has already failed the transfer
  io_.wait();
  io_.sda(true);
  io_.wait();
}

bool BitBangI2c::writeBit(bool bit) {
  io_.sda(bit);
  io_.wait();
  if (!sclHigh()) return false;
  io_.wait();
  io_.scl(false);
  return true;
}

bool BitBangI2c::readBit(bool& bit) {
  io_.sda(true);
  io_.wait();
  if (!sclHigh()) return false;
  io_.wait();
  bit = io_.readSda();
  io_.scl(false);
  return true;
}

bool BitBangI2c::writeByte(uint8_t v, bool& acked) {
  for (int i = 7; i >= 0; --i) {
    if (!writeBit((v >> i) & 1)) return false;
  }
  bool nack;
  if (!readBit(nack)) return false;
  acked = !nack;
  return true;
}

bool BitBangI2c::readByte(uint8_t& v, bool ack) {
  v = 0;
  for (int i = 0; i < 8; ++i) {
    bool bit;
    if (!readBit(bit)) return false;
    v = (v << 1) | bit;
  }
  return writeBit(!ack);  // ACK holds SDA low; NACK on the last byte ends the read
}

bool BitBangI2c::read(uint8_t addr, uint8_t* buf, size_t n) {
  if (!start()) {
    stop();
    return false;
  }
  bool acked = false;
  bool ok    = writeByte((addr << 1) | 1, acked) && acked;
  for (size_t i = 0; ok && i < n; ++i) ok = readByte(buf[i], i + 1 < n);
  stop();
  return ok;
}

bool BitBangI2c::write(uint8_t addr, const uint8_t* buf, size_t n) {
  if (!start()) {
    stop();
    return false;
  }
  bool acked = false;
  bool ok    = writeByte(addr << 1, acked) && acked;
  for (size_t i = 0; ok && i < n; ++i) ok = writeByte(buf[i], acked) && acked;
  stop();
  return ok;
}
