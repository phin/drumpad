// FSR pads read through the PCF8575: bit mapping, polling, bad reads, unplugging.
#include <unity.h>

#include "guitar_pads.h"

#define ASSERT_EVENT(expected, actual) TEST_ASSERT_EQUAL_INT((int)(expected), (int)(actual))

void setUp() {}
void tearDown() {}

struct FakeBus : I2cBus {
  bool     ok        = true;
  uint16_t port      = 0xFFFF;
  int      reads     = 0;
  uint8_t  last_addr = 0;
  size_t   last_n    = 0;

  bool read(uint8_t addr, uint8_t* buf, size_t n) override {
    ++reads, last_addr = addr, last_n = n;
    if (!ok) return false;
    buf[0] = port & 0xFF;
    buf[1] = port >> 8;
    return true;
  }
  bool write(uint8_t, const uint8_t*, size_t) override { return ok; }
};

static FakeBus    bus;
static GuitarPads pads;
static PressEvent ev[GuitarPads::PADS];
static const uint8_t BITS[GuitarPads::PADS] = {0, 1, 2};

static void start(const uint8_t* bits = BITS) {
  bus = FakeBus();
  pads.begin(bus, 0x20, bits, PressMode::InstantLong, 600);
}

// Port value with the given P-pins pulled low (pressed).
static uint16_t pressed(uint16_t mask) { return 0xFFFF & ~mask; }

void test_reads_two_bytes_from_the_given_address() {
  start();
  pads.poll(1000, ev);
  TEST_ASSERT_EQUAL_HEX8(0x20, bus.last_addr);
  TEST_ASSERT_EQUAL_size_t(2, bus.last_n);
}

void test_an_idle_unit_connects_once_and_stays_quiet() {
  start();
  bool now;
  TEST_ASSERT_FALSE(pads.takeConnectionChange(now));
  pads.poll(1000, ev);
  TEST_ASSERT_TRUE(pads.takeConnectionChange(now));
  TEST_ASSERT_TRUE(now);
  TEST_ASSERT_FALSE(pads.takeConnectionChange(now));
  for (int i = 0; i < GuitarPads::PADS; ++i) ASSERT_EVENT(PressEvent::None, ev[i]);
}

void test_a_low_pin_strikes_its_pad_only() {
  start();
  pads.poll(1000, ev);
  bus.port = pressed(1 << 1);  // P01: snare
  pads.poll(1002, ev);
  ASSERT_EVENT(PressEvent::None, ev[0]);
  ASSERT_EVENT(PressEvent::Short, ev[1]);
  ASSERT_EVENT(PressEvent::None, ev[2]);
}

void test_pads_follow_their_configured_bits() {
  const uint8_t bits[GuitarPads::PADS] = {4, 9, 15};
  start(bits);
  bus.port = pressed(1 << 15 | 1 << 4);
  pads.poll(1000, ev);
  ASSERT_EVENT(PressEvent::Short, ev[0]);
  ASSERT_EVENT(PressEvent::None, ev[1]);
  ASSERT_EVENT(PressEvent::Short, ev[2]);
}

void test_holding_a_pad_reports_the_hold_once() {
  start();
  bus.port = pressed(1 << 0);
  pads.poll(1000, ev);
  ASSERT_EVENT(PressEvent::Short, ev[0]);
  pads.poll(1598, ev);
  ASSERT_EVENT(PressEvent::None, ev[0]);
  pads.poll(1600, ev);
  ASSERT_EVENT(PressEvent::Long, ev[0]);
  pads.poll(2000, ev);
  ASSERT_EVENT(PressEvent::None, ev[0]);
}

void test_the_bus_is_read_at_most_every_poll_interval() {
  start();
  pads.poll(1000, ev);
  pads.poll(1001, ev);
  TEST_ASSERT_EQUAL_INT(1, bus.reads);
  pads.poll(1000 + GuitarPads::POLL_MS, ev);
  TEST_ASSERT_EQUAL_INT(2, bus.reads);
}

void test_polling_survives_millis_wraparound() {
  start();
  pads.poll(UINT32_MAX, ev);
  pads.poll(0, ev);  // 1 ms later: too soon
  TEST_ASSERT_EQUAL_INT(1, bus.reads);
  pads.poll(1, ev);
  TEST_ASSERT_EQUAL_INT(2, bus.reads);
}

void test_a_read_with_a_spare_pin_low_is_ignored() {
  start();
  pads.poll(1000, ev);
  bus.port = pressed(1 << 7 | 1 << 0);  // P07 has no pad, so this read is garbage
  pads.poll(1002, ev);
  ASSERT_EVENT(PressEvent::None, ev[0]);
}

void test_an_all_zero_read_is_not_three_hits() {
  start();
  pads.poll(1000, ev);
  bus.port = 0x0000;  // what SDA shorted to ground looks like
  for (uint32_t t = 1002; t < 1100; t += 2) {
    pads.poll(t, ev);
    for (int i = 0; i < GuitarPads::PADS; ++i) ASSERT_EVENT(PressEvent::None, ev[i]);
  }
}

void test_one_failed_read_mid_hold_does_not_restrike() {
  start();
  bus.port = pressed(1 << 0);
  pads.poll(1000, ev);
  ASSERT_EVENT(PressEvent::Short, ev[0]);
  bus.ok = false;
  pads.poll(1100, ev);  // glitch
  bus.ok = true;
  for (uint32_t t = 1102; t < 1300; t += 2) {
    pads.poll(t, ev);
    ASSERT_EVENT(PressEvent::None, ev[0]);
  }
  TEST_ASSERT_TRUE(pads.connected());
}

void test_unplugging_releases_the_pads_and_replugging_reconnects() {
  start();
  bus.port = pressed(1 << 2);
  pads.poll(1000, ev);
  ASSERT_EVENT(PressEvent::Short, ev[2]);
  bool now;
  pads.takeConnectionChange(now);

  bus.ok     = false;
  uint32_t t = 1100;
  for (int i = 0; i < GuitarPads::GRACE_READS - 1; ++i, t += 2) pads.poll(t, ev);
  TEST_ASSERT_TRUE(pads.connected());  // still within grace
  pads.poll(t, ev);
  TEST_ASSERT_FALSE(pads.connected());
  TEST_ASSERT_TRUE(pads.takeConnectionChange(now));
  TEST_ASSERT_FALSE(now);

  for (int i = 0; i < 50; ++i) pads.poll(t += 2, ev);  // stays gone, says so once
  TEST_ASSERT_FALSE(pads.takeConnectionChange(now));

  bus.ok = true;  // plugged back in with the pad still pressed: a fresh hit
  pads.poll(t += 2, ev);
  ASSERT_EVENT(PressEvent::Short, ev[2]);
  TEST_ASSERT_TRUE(pads.takeConnectionChange(now));
  TEST_ASSERT_TRUE(now);
}

void test_a_unit_that_never_answers_reports_nothing_until_it_does() {
  start();
  bus.ok = false;
  bool now;
  for (uint32_t t = 1000; t < 1100; t += 2) pads.poll(t, ev);
  TEST_ASSERT_FALSE(pads.takeConnectionChange(now));
  bus.ok = true;
  pads.poll(1100, ev);
  TEST_ASSERT_TRUE(pads.takeConnectionChange(now));
  TEST_ASSERT_TRUE(now);
}

void test_begin_resets_everything() {
  start();
  bus.port = pressed(1 << 0);
  pads.poll(1000, ev);
  pads.begin(bus, 0x20, BITS, PressMode::InstantLong, 600);
  TEST_ASSERT_FALSE(pads.connected());
  pads.poll(1001, ev);  // a poll right away is allowed again
  ASSERT_EVENT(PressEvent::Short, ev[0]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_reads_two_bytes_from_the_given_address);
  RUN_TEST(test_an_idle_unit_connects_once_and_stays_quiet);
  RUN_TEST(test_a_low_pin_strikes_its_pad_only);
  RUN_TEST(test_pads_follow_their_configured_bits);
  RUN_TEST(test_holding_a_pad_reports_the_hold_once);
  RUN_TEST(test_the_bus_is_read_at_most_every_poll_interval);
  RUN_TEST(test_polling_survives_millis_wraparound);
  RUN_TEST(test_a_read_with_a_spare_pin_low_is_ignored);
  RUN_TEST(test_an_all_zero_read_is_not_three_hits);
  RUN_TEST(test_one_failed_read_mid_hold_does_not_restrike);
  RUN_TEST(test_unplugging_releases_the_pads_and_replugging_reconnects);
  RUN_TEST(test_a_unit_that_never_answers_reports_nothing_until_it_does);
  RUN_TEST(test_begin_resets_everything);
  return UNITY_END();
}
