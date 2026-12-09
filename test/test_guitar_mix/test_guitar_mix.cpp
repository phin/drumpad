// One block of output: the guitar from the ADC mixed with the drums.
#include <unity.h>

#include "guitar_mix.h"

void setUp() {}
void tearDown() {}

static int16_t out[16];

void test_the_guitar_slot_goes_to_both_channels_at_its_level() {
  const int16_t in[] = {999, 1000, -999, -2000};  // the other slot is ignored
  mixBlock(in, 2, 0.5f, nullptr, 0, out);
  TEST_ASSERT_EQUAL_INT16(500, out[0]);
  TEST_ASSERT_EQUAL_INT16(500, out[1]);
  TEST_ASSERT_EQUAL_INT16(-1000, out[2]);
  TEST_ASSERT_EQUAL_INT16(-1000, out[3]);
}

void test_the_drums_add_per_channel() {
  const int16_t in[]    = {0, 100, 0, 100};
  const int16_t drums[] = {10, -20, 30, -40};
  mixBlock(in, 2, 1.0f, drums, 2, out);
  TEST_ASSERT_EQUAL_INT16(110, out[0]);
  TEST_ASSERT_EQUAL_INT16(80, out[1]);
  TEST_ASSERT_EQUAL_INT16(130, out[2]);
  TEST_ASSERT_EQUAL_INT16(60, out[3]);
}

void test_frames_past_the_drums_are_guitar_only() {
  const int16_t in[]    = {0, 100, 0, 100, 0, 100};
  const int16_t drums[] = {5, 5, 99, 99, 99, 99};  // only the first frame is valid
  mixBlock(in, 3, 1.0f, drums, 1, out);
  TEST_ASSERT_EQUAL_INT16(105, out[0]);
  TEST_ASSERT_EQUAL_INT16(100, out[2]);
  TEST_ASSERT_EQUAL_INT16(100, out[5]);
}

void test_the_sum_saturates_both_ways() {
  const int16_t in[]    = {0, 30000, 0, -30000};
  const int16_t drums[] = {10000, 10000, -10000, -10000};
  mixBlock(in, 2, 1.0f, drums, 2, out);
  TEST_ASSERT_EQUAL_INT16(32767, out[0]);
  TEST_ASSERT_EQUAL_INT16(32767, out[1]);
  TEST_ASSERT_EQUAL_INT16(-32768, out[2]);
  TEST_ASSERT_EQUAL_INT16(-32768, out[3]);
}

void test_the_peak_is_the_guitars_before_its_level() {
  const int16_t in[] = {32000, 300, -32000, -1200, 5000, 40};
  TEST_ASSERT_EQUAL_UINT16(1200, mixBlock(in, 3, 0.25f, nullptr, 0, out));
}

void test_minus_full_scale_peaks_at_full_scale() {
  const int16_t in[] = {0, -32768};
  TEST_ASSERT_EQUAL_UINT16(32767, mixBlock(in, 1, 1.0f, nullptr, 0, out));
  TEST_ASSERT_EQUAL_INT16(-32768, out[0]);
}

void test_an_empty_block_writes_nothing() {
  out[0] = 77;
  TEST_ASSERT_EQUAL_UINT16(0, mixBlock(nullptr, 0, 1.0f, nullptr, 0, out));
  TEST_ASSERT_EQUAL_INT16(77, out[0]);
}

void test_a_silent_guitar_passes_the_drums_untouched() {
  const int16_t in[]    = {0, 0};
  const int16_t drums[] = {-32768, 32767};
  mixBlock(in, 1, 0.5f, drums, 1, out);
  TEST_ASSERT_EQUAL_INT16(-32768, out[0]);
  TEST_ASSERT_EQUAL_INT16(32767, out[1]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_guitar_slot_goes_to_both_channels_at_its_level);
  RUN_TEST(test_the_drums_add_per_channel);
  RUN_TEST(test_frames_past_the_drums_are_guitar_only);
  RUN_TEST(test_the_sum_saturates_both_ways);
  RUN_TEST(test_the_peak_is_the_guitars_before_its_level);
  RUN_TEST(test_minus_full_scale_peaks_at_full_scale);
  RUN_TEST(test_an_empty_block_writes_nothing);
  RUN_TEST(test_a_silent_guitar_passes_the_drums_untouched);
  return UNITY_END();
}
