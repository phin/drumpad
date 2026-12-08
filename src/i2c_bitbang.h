#pragma once
#include <stddef.h>
#include <stdint.h>

// Byte-level I2C transfers, so a device driver can be tested against a fake bus.
class I2cBus {
public:
  virtual ~I2cBus() = default;
  // Reads n bytes from the 7-bit address. False on no ACK or a stuck bus.
  virtual bool read(uint8_t addr, uint8_t* buf, size_t n) = 0;
  // Writes n bytes to the 7-bit address. False unless every byte was ACKed.
  virtual bool write(uint8_t addr, const uint8_t* buf, size_t n) = 0;
};

// The two open-drain lines of a bus. Releasing a line lets the pull-up take
// it high; pulling drives it low. GPIO on the pedal, simulated in tests.
class OpenDrainLines {
public:
  virtual ~OpenDrainLines() = default;
  virtual void sda(bool release) = 0;
  virtual void scl(bool release) = 0;
  virtual bool readSda() = 0;
  virtual bool readScl() = 0;
  virtual void wait() = 0;  // half a clock period
};

// I2C master in software. Both hardware controllers are taken — the codec has
// one, the OLED the other — so the guitar bus is clocked by hand. Slow and
// forgiving by design: the lines run down a few metres of cable.
class BitBangI2c : public I2cBus {
public:
  // A slave may hold SCL low to stretch the clock; give up after this many
  // half-periods rather than hang the audio loop on a shorted line.
  static constexpr int STRETCH_LIMIT = 100;

  explicit BitBangI2c(OpenDrainLines& lines) : io_(lines) {}

  // Releases both lines and, if a slave reset mid-transfer is still holding
  // SDA low, clocks it free. False if either line stays stuck low.
  bool begin();

  bool read(uint8_t addr, uint8_t* buf, size_t n) override;
  bool write(uint8_t addr, const uint8_t* buf, size_t n) override;

private:
  bool sclHigh();
  bool start();
  void stop();
  bool writeBit(bool bit);
  bool readBit(bool& bit);
  bool writeByte(uint8_t v, bool& acked);
  bool readByte(uint8_t& v, bool ack);

  OpenDrainLines& io_;
};
