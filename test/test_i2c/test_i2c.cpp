// The software I2C master, driven against a simulated PCF8575 at the level of
// individual SDA/SCL transitions.
#include <unity.h>

#include "i2c_bitbang.h"

void setUp() {}
void tearDown() {}

// A PCF8575 seen from its pins: watches the lines, answers its address, and
// shifts out P00–P07 then P10–P17 for as long as the master ACKs. Written
// bytes are collected in `received`, ACKed up to `accept` of them.
struct Pcf8575Sim {
  enum State { Idle, Addr, AckAddr, Tx, MasterAck, Rx, AckRx, Ignore };

  uint8_t  addr        = 0x20;
  uint16_t port        = 0xFFFF;
  bool     sda_release = true;
  State    st          = Idle;
  int      bits        = 0;
  uint8_t  shift       = 0;
  uint8_t  tx          = 0;
  int      byte_index  = 0;
  bool     master_ack  = false;
  bool     reading     = false;
  uint8_t  received[8] = {};
  int      rx_count    = 0;
  int      accept      = 8;
  int      starts = 0, stops = 0;

  void lines(bool s0, bool c0, bool s1, bool c1) {
    if (c0 && c1 && s0 && !s1) {  // START
      ++starts;
      st = Addr, bits = 0, shift = 0, sda_release = true;
      return;
    }
    if (c0 && c1 && !s0 && s1) {  // STOP
      ++stops;
      st = Idle, sda_release = true;
      return;
    }
    if (!c0 && c1) rising(s1);
    if (c0 && !c1) falling();
  }

  void rising(bool sda) {
    if (st == Addr || st == Rx) shift = (shift << 1) | sda, ++bits;
    else if (st == MasterAck) master_ack = !sda;
  }

  void sendNextByte() {
    tx          = (byte_index++ % 2 == 0) ? (port & 0xFF) : (port >> 8);
    bits        = 1;
    sda_release = tx & 0x80;
    st          = Tx;
  }

  void falling() {
    switch (st) {
      case Addr:
        if (bits == 8) {
          bool mine   = (shift >> 1) == addr;
          reading     = shift & 1;
          st          = mine ? AckAddr : Ignore;
          sda_release = !mine;
        }
        break;
      case AckAddr:
        if (reading) {
          byte_index = 0;
          sendNextByte();
        } else {
          st = Rx, bits = 0, shift = 0, sda_release = true;
        }
        break;
      case Rx:
        if (bits == 8) {
          bool ack = rx_count < accept;
          if (ack && rx_count < 8) received[rx_count] = shift;
          if (ack) ++rx_count;
          st          = ack ? AckRx : Ignore;
          sda_release = !ack;
        }
        break;
      case AckRx:
        st = Rx, bits = 0, shift = 0, sda_release = true;
        break;
      case Tx:
        if (bits < 8) sda_release = (tx >> (7 - bits++)) & 1;
        else sda_release = true, st = MasterAck;
        break;
      case MasterAck:
        if (master_ack) sendNextByte();
        else sda_release = true, st = Ignore;
        break;
      default:
        break;
    }
  }
};

// Two wired-AND lines: low if the master, the slave or a fault pulls them low.
struct SimLines : OpenDrainLines {
  Pcf8575Sim* slave         = nullptr;
  bool        m_sda         = true;
  bool        m_scl         = true;
  bool        sda_stuck     = false;
  bool        scl_stuck     = false;
  int         stretch_polls = 0;  // slave holds SCL low this many reads after each release
  int         stretch_left  = 0;
  int         waits         = 0;

  bool sdaLine() const { return m_sda && !sda_stuck && (!slave || slave->sda_release); }
  bool sclLine() const { return m_scl && !scl_stuck && stretch_left == 0; }

  void notify(bool s0, bool c0) {
    if (slave) slave->lines(s0, c0, sdaLine(), sclLine());
  }
  void sda(bool release) override {
    bool s0 = sdaLine(), c0 = sclLine();
    m_sda = release;
    notify(s0, c0);
  }
  void scl(bool release) override {
    bool s0 = sdaLine(), c0 = sclLine();
    if (release && !m_scl) stretch_left = stretch_polls;
    m_scl = release;
    notify(s0, c0);
  }
  bool readSda() override { return sdaLine(); }
  bool readScl() override {
    if (stretch_left > 0) {
      bool s0 = sdaLine(), c0 = sclLine();
      if (--stretch_left == 0) notify(s0, c0);  // the slave lets go: SCL rises now
    }
    return sclLine();
  }
  void wait() override { ++waits; }

  bool idle() const { return sdaLine() && sclLine(); }
};

static Pcf8575Sim chip;
static SimLines   io;

static void reset() {
  chip       = Pcf8575Sim();
  io         = SimLines();
  io.slave   = &chip;
}

void test_reads_both_port_bytes_low_byte_first() {
  reset();
  chip.port = 0xA55A;
  BitBangI2c bus(io);
  TEST_ASSERT_TRUE(bus.begin());
  uint8_t b[2] = {};
  TEST_ASSERT_TRUE(bus.read(0x20, b, 2));
  TEST_ASSERT_EQUAL_HEX8(0x5A, b[0]);
  TEST_ASSERT_EQUAL_HEX8(0xA5, b[1]);
  TEST_ASSERT_TRUE(io.idle());
}

void test_longer_reads_alternate_the_two_ports() {
  reset();
  chip.port = 0x1234;
  BitBangI2c bus(io);
  uint8_t b[4] = {};
  TEST_ASSERT_TRUE(bus.read(0x20, b, 4));
  TEST_ASSERT_EQUAL_HEX8(0x34, b[0]);
  TEST_ASSERT_EQUAL_HEX8(0x12, b[1]);
  TEST_ASSERT_EQUAL_HEX8(0x34, b[2]);
  TEST_ASSERT_EQUAL_HEX8(0x12, b[3]);
}

void test_every_read_is_one_start_and_one_stop() {
  reset();
  BitBangI2c bus(io);
  uint8_t b[2];
  bus.read(0x20, b, 2);
  bus.read(0x20, b, 2);
  TEST_ASSERT_EQUAL_INT(2, chip.starts);
  TEST_ASSERT_EQUAL_INT(2, chip.stops);
}

void test_a_wrong_address_is_a_nack() {
  reset();
  chip.addr = 0x21;
  BitBangI2c bus(io);
  uint8_t b[2];
  TEST_ASSERT_FALSE(bus.read(0x20, b, 2));
  TEST_ASSERT_EQUAL_INT(1, chip.stops);  // the bus is still handed back
  TEST_ASSERT_TRUE(io.idle());
}

void test_an_empty_bus_is_a_nack() {
  reset();
  io.slave = nullptr;
  BitBangI2c bus(io);
  uint8_t b[2];
  TEST_ASSERT_TRUE(bus.begin());
  TEST_ASSERT_FALSE(bus.read(0x20, b, 2));
}

void test_clock_stretching_within_the_limit_is_waited_out() {
  reset();
  chip.port        = 0xBEEF;
  io.stretch_polls = 10;
  BitBangI2c bus(io);
  uint8_t b[2] = {};
  TEST_ASSERT_TRUE(bus.read(0x20, b, 2));
  TEST_ASSERT_EQUAL_HEX8(0xEF, b[0]);
  TEST_ASSERT_EQUAL_HEX8(0xBE, b[1]);
}

void test_a_clock_held_too_long_fails_instead_of_hanging() {
  reset();
  io.stretch_polls = BitBangI2c::STRETCH_LIMIT + 5;
  BitBangI2c bus(io);
  uint8_t b[2];
  TEST_ASSERT_FALSE(bus.read(0x20, b, 2));
}

void test_a_shorted_clock_fails_fast() {
  reset();
  io.scl_stuck = true;
  BitBangI2c bus(io);
  uint8_t b[2];
  TEST_ASSERT_FALSE(bus.begin());
  io.waits = 0;
  TEST_ASSERT_FALSE(bus.read(0x20, b, 2));
  TEST_ASSERT_LESS_THAN_INT(3 * BitBangI2c::STRETCH_LIMIT, io.waits);  // bounded, not stuck
}

void test_a_shorted_data_line_fails() {
  reset();
  io.sda_stuck = true;
  BitBangI2c bus(io);
  uint8_t b[2];
  TEST_ASSERT_FALSE(bus.begin());
  TEST_ASSERT_FALSE(bus.read(0x20, b, 2));
}

void test_begin_clocks_free_a_slave_stuck_mid_byte() {
  reset();
  // As if the pedal reset while the chip was shifting out a 0 bit.
  chip.st          = Pcf8575Sim::Tx;
  chip.tx          = 0x00;
  chip.bits        = 3;
  chip.sda_release = false;
  BitBangI2c bus(io);
  TEST_ASSERT_FALSE(io.idle());
  TEST_ASSERT_TRUE(bus.begin());
  TEST_ASSERT_TRUE(io.idle());
  uint8_t b[2];
  TEST_ASSERT_TRUE(bus.read(0x20, b, 2));  // and the bus works afterwards
}

void test_a_write_sends_each_byte_after_the_address() {
  reset();
  BitBangI2c bus(io);
  const uint8_t b[3] = {0x01, 0xC3, 0xE3};
  TEST_ASSERT_TRUE(bus.write(0x20, b, 3));
  TEST_ASSERT_EQUAL_INT(3, chip.rx_count);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(b, chip.received, 3);
  TEST_ASSERT_EQUAL_INT(1, chip.starts);
  TEST_ASSERT_EQUAL_INT(1, chip.stops);
  TEST_ASSERT_TRUE(io.idle());
}

void test_a_write_then_a_read_both_work() {
  reset();
  chip.port = 0xBEEF;
  BitBangI2c bus(io);
  const uint8_t ptr = 0x00;
  uint8_t       b[2];
  TEST_ASSERT_TRUE(bus.write(0x20, &ptr, 1));
  TEST_ASSERT_TRUE(bus.read(0x20, b, 2));
  TEST_ASSERT_EQUAL_HEX8(0xEF, b[0]);
  TEST_ASSERT_EQUAL_HEX8(0xBE, b[1]);
}

void test_a_write_to_a_wrong_address_is_a_nack() {
  reset();
  chip.addr = 0x48;
  BitBangI2c bus(io);
  const uint8_t b = 0x01;
  TEST_ASSERT_FALSE(bus.write(0x20, &b, 1));
  TEST_ASSERT_EQUAL_INT(0, chip.rx_count);
  TEST_ASSERT_TRUE(io.idle());
}

void test_a_refused_data_byte_fails_the_write() {
  reset();
  chip.accept = 1;
  BitBangI2c bus(io);
  const uint8_t b[3] = {0x01, 0xC3, 0xE3};
  TEST_ASSERT_FALSE(bus.write(0x20, b, 3));
  TEST_ASSERT_EQUAL_INT(1, chip.rx_count);
  TEST_ASSERT_EQUAL_INT(1, chip.stops);  // the bus is still handed back
  TEST_ASSERT_TRUE(io.idle());
}

void test_a_write_on_a_shorted_data_line_fails() {
  reset();
  io.sda_stuck = true;
  BitBangI2c bus(io);
  const uint8_t b = 0x01;
  TEST_ASSERT_FALSE(bus.write(0x20, &b, 1));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_reads_both_port_bytes_low_byte_first);
  RUN_TEST(test_longer_reads_alternate_the_two_ports);
  RUN_TEST(test_every_read_is_one_start_and_one_stop);
  RUN_TEST(test_a_wrong_address_is_a_nack);
  RUN_TEST(test_an_empty_bus_is_a_nack);
  RUN_TEST(test_clock_stretching_within_the_limit_is_waited_out);
  RUN_TEST(test_a_clock_held_too_long_fails_instead_of_hanging);
  RUN_TEST(test_a_shorted_clock_fails_fast);
  RUN_TEST(test_a_shorted_data_line_fails);
  RUN_TEST(test_begin_clocks_free_a_slave_stuck_mid_byte);
  RUN_TEST(test_a_write_sends_each_byte_after_the_address);
  RUN_TEST(test_a_write_then_a_read_both_work);
  RUN_TEST(test_a_write_to_a_wrong_address_is_a_nack);
  RUN_TEST(test_a_refused_data_byte_fails_the_write);
  RUN_TEST(test_a_write_on_a_shorted_data_line_fails);
  return UNITY_END();
}
