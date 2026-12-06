// The ES8388 writes that route LINE IN to the output alongside the drums.
#include <unity.h>

#include "codec_monitor.h"

void setUp() {}
void tearDown() {}

static CodecWrite w[8];

static uint8_t valueOf(uint8_t reg, int n) {
  for (int i = 0; i < n; ++i) {
    if (w[i].reg == reg) return w[i].value;
  }
  TEST_FAIL_MESSAGE("register not written");
  return 0;
}

void test_routes_line2_through_the_pga_into_both_mixers_beside_the_dac() {
  int n = monitorWrites(LineInput::Line2, 6, w, 8);
  TEST_ASSERT_EQUAL_INT(MONITOR_WRITES, n);
  TEST_ASSERT_EQUAL_HEX8(0x09, valueOf(0x03, n));  // inputs + ADC on, mic bias off
  TEST_ASSERT_EQUAL_HEX8(0x50, valueOf(0x0A, n));  // PGA from LIN2/RIN2
  TEST_ASSERT_EQUAL_HEX8(0x22, valueOf(0x09, n));  // +6 dB both sides
  TEST_ASSERT_EQUAL_HEX8(0x1B, valueOf(0x26, n));  // mixers take the PGA
  TEST_ASSERT_EQUAL_HEX8(0xD0, valueOf(0x27, n));  // left: DAC kept, input added at 0 dB
  TEST_ASSERT_EQUAL_HEX8(0xD0, valueOf(0x2A, n));  // right: the same
}

void test_line1_only_changes_the_pga_input() {
  int n = monitorWrites(LineInput::Line1, 6, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x00, valueOf(0x0A, n));
  TEST_ASSERT_EQUAL_HEX8(0x1B, valueOf(0x26, n));
}

void test_the_dac_stays_in_the_mixer() {
  // Dropping bit 7 would silence the drums: the driver's own unused line-in
  // branch writes 0x50, which does exactly that.
  int n = monitorWrites(LineInput::Line2, 0, w, 8);
  TEST_ASSERT_BITS_HIGH(0x80, valueOf(0x27, n));
  TEST_ASSERT_BITS_HIGH(0x80, valueOf(0x2A, n));
}

void test_the_mixers_are_routed_last() {
  // Gain and input are set before the guitar reaches the output, so switching
  // on doesn't start with a burst at whatever gain was there before.
  int n = monitorWrites(LineInput::Line2, 6, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x27, w[n - 2].reg);
  TEST_ASSERT_EQUAL_HEX8(0x2A, w[n - 1].reg);
}

void test_gain_rounds_down_to_3_db_steps_and_clamps() {
  int n = monitorWrites(LineInput::Line2, 7, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x22, valueOf(0x09, n));  // 7 → 6 dB
  n = monitorWrites(LineInput::Line2, 24, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x88, valueOf(0x09, n));
  n = monitorWrites(LineInput::Line2, 99, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x88, valueOf(0x09, n));
  n = monitorWrites(LineInput::Line2, -6, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x00, valueOf(0x09, n));
}

void test_too_small_a_buffer_writes_nothing() {
  w[0] = {0xEE, 0xEE};
  TEST_ASSERT_EQUAL_INT(0, monitorWrites(LineInput::Line2, 6, w, MONITOR_WRITES - 1));
  TEST_ASSERT_EQUAL_HEX8(0xEE, w[0].reg);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_routes_line2_through_the_pga_into_both_mixers_beside_the_dac);
  RUN_TEST(test_line1_only_changes_the_pga_input);
  RUN_TEST(test_the_dac_stays_in_the_mixer);
  RUN_TEST(test_the_mixers_are_routed_last);
  RUN_TEST(test_gain_rounds_down_to_3_db_steps_and_clamps);
  RUN_TEST(test_too_small_a_buffer_writes_nothing);
  return UNITY_END();
}
