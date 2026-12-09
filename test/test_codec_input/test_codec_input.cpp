// The ES8388 writes that set up LINE IN for the ESP32 to read.
#include <unity.h>

#include "codec_input.h"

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

void test_line2_powers_the_inputs_and_sets_the_gain() {
  int n = inputWrites(LineInput::Line2, 6, w, 8);
  TEST_ASSERT_EQUAL_INT(INPUT_WRITES, n);
  TEST_ASSERT_EQUAL_HEX8(0x09, valueOf(0x03, n));  // inputs + ADC on, mic bias off
  TEST_ASSERT_EQUAL_HEX8(0x50, valueOf(0x0A, n));  // PGA from LIN2/RIN2
  TEST_ASSERT_EQUAL_HEX8(0x22, valueOf(0x09, n));  // +6 dB both sides
}

void test_line1_only_changes_the_input_pair() {
  int n = inputWrites(LineInput::Line1, 6, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x00, valueOf(0x0A, n));
  TEST_ASSERT_EQUAL_HEX8(0x22, valueOf(0x09, n));
}

void test_the_output_mixers_are_left_alone() {
  // The codec's own LINE IN to output route carried nothing audible, so the
  // guitar goes through the ESP32 and the mixers keep the driver's DAC-only setup.
  int n = inputWrites(LineInput::Line2, 24, w, 8);
  for (int i = 0; i < n; ++i) {
    TEST_ASSERT_NOT_EQUAL(0x26, w[i].reg);
    TEST_ASSERT_NOT_EQUAL(0x27, w[i].reg);
    TEST_ASSERT_NOT_EQUAL(0x2A, w[i].reg);
  }
}

void test_gain_rounds_down_to_3_db_steps_and_clamps() {
  int n = inputWrites(LineInput::Line2, 7, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x22, valueOf(0x09, n));  // 7 → 6 dB
  n = inputWrites(LineInput::Line2, 24, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x88, valueOf(0x09, n));
  n = inputWrites(LineInput::Line2, 99, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x88, valueOf(0x09, n));
  n = inputWrites(LineInput::Line2, -6, w, 8);
  TEST_ASSERT_EQUAL_HEX8(0x00, valueOf(0x09, n));
}

void test_too_small_a_buffer_writes_nothing() {
  w[0] = {0xEE, 0xEE};
  TEST_ASSERT_EQUAL_INT(0, inputWrites(LineInput::Line2, 6, w, INPUT_WRITES - 1));
  TEST_ASSERT_EQUAL_HEX8(0xEE, w[0].reg);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_line2_powers_the_inputs_and_sets_the_gain);
  RUN_TEST(test_line1_only_changes_the_input_pair);
  RUN_TEST(test_the_output_mixers_are_left_alone);
  RUN_TEST(test_gain_rounds_down_to_3_db_steps_and_clamps);
  RUN_TEST(test_too_small_a_buffer_writes_nothing);
  return UNITY_END();
}
