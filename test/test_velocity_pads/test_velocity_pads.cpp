// The ADS1115 driver and the pad sweep over it: config words, timing, order,
// velocity, and the unit going away.
#include <unity.h>

#include "ads1115.h"
#include "velocity.h"
#include "velocity_pads.h"

#define ASSERT_EVENT(expected, actual) TEST_ASSERT_EQUAL_INT((int)(expected), (int)(actual))

void setUp() {}
void tearDown() {}

static const int16_t REST = 26400;

// An ADS1115 seen from the bus: a pointer register, a config register, and a
// conversion result latched from the input when the conversion starts.
struct FakeAds : I2cBus {
  bool     ok      = true;
  uint8_t  addr    = 0x48;
  uint8_t  pointer = 0;
  uint16_t config  = 0;
  int16_t  input[4]   = {REST, REST, REST, REST};
  int16_t  conversion = 0;
  int      channels[16] = {};
  int      starts = 0, reads = 0;

  bool write(uint8_t a, const uint8_t* b, size_t n) override {
    if (!ok || a != addr || n == 0) return false;
    pointer = b[0];
    if (pointer == ads::REG_CONFIG && n == 3) {
      config = (uint16_t)(b[1] << 8 | b[2]);
      if (config & 0x8000) {
        int ch     = ((config >> 12) & 7) - 4;
        conversion = input[ch];
        if (starts < 16) channels[starts] = ch;
        ++starts;
      }
    }
    return true;
  }
  bool read(uint8_t a, uint8_t* b, size_t n) override {
    if (!ok || a != addr || n != 2) return false;
    uint16_t v = pointer == ads::REG_CONVERSION ? (uint16_t)conversion : config;
    b[0]       = v >> 8;
    b[1]       = v & 0xFF;
    ++reads;
    return true;
  }
};

static FakeAds       chip;
static VelocityPads  pads;
static PressEvent    ev[VelocityPads::PADS];
static uint8_t       vel[VelocityPads::PADS];
static uint32_t      now;
static const uint8_t CHANNELS[VelocityPads::PADS] = {0, 1, 2};

static void start(const uint8_t* channels = CHANNELS) {
  chip = FakeAds();
  now  = 0;
  pads.begin(chip, 0x48, channels, 600000);
}

// One poll, a conversion's worth of time after the last.
static void step() {
  now += ads::READY_US;
  pads.poll(now, ev, vel);
}

// Polls until every pad has been read `n` more times, collecting events.
static int sweep(int n, int pad_of_interest, PressEvent want, uint8_t* got_vel = nullptr) {
  int seen = 0;
  for (int i = 0; i < n * VelocityPads::PADS; ++i) {
    step();
    if (ev[pad_of_interest] == want) {
      ++seen;
      if (got_vel) *got_vel = vel[pad_of_interest];
    }
  }
  return seen;
}

void test_config_words_pick_each_input_against_ground() {
  TEST_ASSERT_EQUAL_HEX16(0xC3E3, ads::singleShotConfig(0));
  TEST_ASSERT_EQUAL_HEX16(0xD3E3, ads::singleShotConfig(1));
  TEST_ASSERT_EQUAL_HEX16(0xE3E3, ads::singleShotConfig(2));
  TEST_ASSERT_EQUAL_HEX16(0xF3E3, ads::singleShotConfig(3));
}

void test_a_conversion_reads_back_signed() {
  chip = FakeAds();
  chip.input[2] = -7;
  TEST_ASSERT_TRUE(ads::startConversion(chip, 0x48, 2));
  TEST_ASSERT_EQUAL_HEX16(0xE3E3, chip.config);
  int16_t counts = 0;
  TEST_ASSERT_TRUE(ads::readConversion(chip, 0x48, counts));
  TEST_ASSERT_EQUAL_INT16(-7, counts);
  TEST_ASSERT_EQUAL_HEX8(ads::REG_CONVERSION, chip.pointer);
}

void test_driver_calls_fail_without_an_ack() {
  chip    = FakeAds();
  chip.ok = false;
  int16_t counts = 123;
  TEST_ASSERT_FALSE(ads::startConversion(chip, 0x48, 0));
  TEST_ASSERT_FALSE(ads::readConversion(chip, 0x48, counts));
  TEST_ASSERT_EQUAL_INT16(123, counts);
}

void test_the_first_poll_only_starts_a_conversion() {
  start();
  pads.poll(0, ev, vel);
  TEST_ASSERT_EQUAL_INT(1, chip.starts);
  TEST_ASSERT_EQUAL_INT(0, chip.reads);
}

void test_a_result_is_not_read_before_it_is_ready() {
  start();
  pads.poll(0, ev, vel);
  pads.poll(ads::READY_US - 1, ev, vel);
  TEST_ASSERT_EQUAL_INT(0, chip.reads);
  pads.poll(ads::READY_US, ev, vel);
  TEST_ASSERT_EQUAL_INT(1, chip.reads);
  TEST_ASSERT_EQUAL_INT(2, chip.starts);
}

void test_pads_are_read_in_turn() {
  start();
  pads.poll(0, ev, vel);
  for (int i = 0; i < 6; ++i) step();
  const int expected[] = {0, 1, 2, 0, 1, 2, 0};
  TEST_ASSERT_EQUAL_INT_ARRAY(expected, chip.channels, 7);
}

void test_each_pad_reads_its_own_input() {
  const uint8_t channels[] = {3, 0, 1};
  start(channels);
  pads.poll(0, ev, vel);
  for (int i = 0; i < 3; ++i) step();
  const int expected[] = {3, 0, 1, 3};
  TEST_ASSERT_EQUAL_INT_ARRAY(expected, chip.channels, 4);
}

void test_a_hit_comes_out_on_its_own_pad_with_a_velocity() {
  start();
  pads.poll(0, ev, vel);
  sweep(2, 1, PressEvent::Short);   // learn every pad's rest level
  chip.input[1] = REST / 2;         // snare pressed to half
  uint8_t v = 0;
  TEST_ASSERT_EQUAL_INT(1, sweep(3, 1, PressEvent::Short, &v));
  TEST_ASSERT_EQUAL_UINT8(velocityFromPressure(0.5f), v);
  TEST_ASSERT_EQUAL_INT(0, sweep(3, 0, PressEvent::Short));
  TEST_ASSERT_EQUAL_INT(0, sweep(3, 2, PressEvent::Short));
}

void test_no_short_means_full_velocity_reported() {
  start();
  pads.poll(0, ev, vel);
  for (int i = 0; i < 6; ++i) {
    step();
    for (int p = 0; p < VelocityPads::PADS; ++p) TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, vel[p]);
  }
}

void test_a_harder_hit_has_a_higher_velocity() {
  uint8_t soft = 0, hard = 0;
  start();
  pads.poll(0, ev, vel);
  sweep(2, 0, PressEvent::Short);
  chip.input[0] = (int16_t)(REST * 0.7f);
  sweep(3, 0, PressEvent::Short, &soft);
  chip.input[0] = REST;
  sweep(20, 0, PressEvent::Short);  // let go, past the retrigger lockout
  chip.input[0] = (int16_t)(REST * 0.35f);
  sweep(3, 0, PressEvent::Short, &hard);
  TEST_ASSERT_TRUE(soft > 0);
  TEST_ASSERT_TRUE(hard > soft);
}

void test_the_first_good_read_reports_connected() {
  start();
  bool c = false;
  pads.poll(0, ev, vel);
  step();
  TEST_ASSERT_TRUE(pads.connected());
  TEST_ASSERT_TRUE(pads.takeConnectionChange(c));
  TEST_ASSERT_TRUE(c);
  TEST_ASSERT_FALSE(pads.takeConnectionChange(c));
}

void test_a_few_failed_transfers_are_ridden_out() {
  start();
  pads.poll(0, ev, vel);
  step();
  bool c;
  pads.takeConnectionChange(c);
  chip.ok = false;
  for (int i = 0; i < 2; ++i) step();
  TEST_ASSERT_TRUE(pads.connected());
  chip.ok = true;
  step();
  step();
  TEST_ASSERT_FALSE(pads.takeConnectionChange(c));
}

void test_unplugging_disconnects_and_drops_the_strike() {
  start();
  pads.poll(0, ev, vel);
  sweep(2, 0, PressEvent::Short);
  bool c;
  pads.takeConnectionChange(c);

  chip.input[0] = REST / 2;
  // Step until a conversion started after the press has been read: that's the
  // kick's onset, and its Short waits for the next reading.
  for (int i = 0; i < 2 * VelocityPads::PADS && pads.lastCounts(0) != REST / 2; ++i) {
    step();
    ASSERT_EVENT(PressEvent::None, ev[0]);
  }
  TEST_ASSERT_EQUAL_INT16(REST / 2, pads.lastCounts(0));
  chip.ok = false;
  for (int i = 0; i < 2 * VelocityPads::GRACE_READS; ++i) step();
  TEST_ASSERT_FALSE(pads.connected());
  TEST_ASSERT_TRUE(pads.takeConnectionChange(c));
  TEST_ASSERT_FALSE(c);

  chip.ok       = true;
  chip.input[0] = REST;
  TEST_ASSERT_EQUAL_INT(0, sweep(3, 0, PressEvent::Short));  // the dropped strike never fires
  TEST_ASSERT_TRUE(pads.connected());
  TEST_ASSERT_TRUE(pads.takeConnectionChange(c));
  TEST_ASSERT_TRUE(c);
}

void test_a_unit_never_plugged_in_never_reports_a_change() {
  start();
  chip.ok = false;
  bool c;
  pads.poll(0, ev, vel);
  for (int i = 0; i < 20; ++i) step();
  TEST_ASSERT_FALSE(pads.connected());
  TEST_ASSERT_FALSE(pads.takeConnectionChange(c));
}

void test_polling_before_begin_does_nothing() {
  VelocityPads idle;
  idle.poll(0, ev, vel);
  for (int p = 0; p < VelocityPads::PADS; ++p) ASSERT_EVENT(PressEvent::None, ev[p]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_config_words_pick_each_input_against_ground);
  RUN_TEST(test_a_conversion_reads_back_signed);
  RUN_TEST(test_driver_calls_fail_without_an_ack);
  RUN_TEST(test_the_first_poll_only_starts_a_conversion);
  RUN_TEST(test_a_result_is_not_read_before_it_is_ready);
  RUN_TEST(test_pads_are_read_in_turn);
  RUN_TEST(test_each_pad_reads_its_own_input);
  RUN_TEST(test_a_hit_comes_out_on_its_own_pad_with_a_velocity);
  RUN_TEST(test_no_short_means_full_velocity_reported);
  RUN_TEST(test_a_harder_hit_has_a_higher_velocity);
  RUN_TEST(test_the_first_good_read_reports_connected);
  RUN_TEST(test_a_few_failed_transfers_are_ridden_out);
  RUN_TEST(test_unplugging_disconnects_and_drops_the_strike);
  RUN_TEST(test_a_unit_never_plugged_in_never_reports_a_change);
  RUN_TEST(test_polling_before_begin_does_nothing);
  return UNITY_END();
}
