// Input meter: block peaks, the dB scale, the fall, and the clip flag.
#include <unity.h>

#include "level_meter.h"

void setUp() {}
void tearDown() {}

void test_peak_of_an_empty_block_is_zero() {
  TEST_ASSERT_EQUAL_UINT16(0, peakAbs(nullptr, 0));
}

void test_peak_takes_the_largest_magnitude_of_either_sign() {
  const int16_t s[] = {12, -300, 299, 0, -5};
  TEST_ASSERT_EQUAL_UINT16(300, peakAbs(s, 5));
}

void test_peak_of_minus_full_scale_fits() {
  const int16_t s[] = {100, -32768};
  TEST_ASSERT_EQUAL_UINT16(32767, peakAbs(s, 2));
}

void test_silence_reads_empty_and_full_scale_reads_full() {
  LevelMeter m;
  m.update(0, 1000);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, m.level());
  m.update(32767, 1000);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, m.level());
}

void test_the_scale_is_in_db() {
  LevelMeter m;
  m.update(2067, 0);  // 32767 / 10^(24/20): -24 dB, half way up a 48 dB bar
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, m.level());
  TEST_ASSERT_FLOAT_WITHIN(0.1f, -24.0f, m.db());
}

void test_a_peak_below_the_floor_reads_empty() {
  LevelMeter m;
  m.update(1, 0);  // -90 dB
  TEST_ASSERT_EQUAL_FLOAT(0.0f, m.level());
  TEST_ASSERT_EQUAL_FLOAT(LevelMeter::FLOOR_DB, m.db());
}

void test_rise_is_instant_and_fall_is_steady() {
  LevelMeter m;
  m.update(0, 0);
  m.update(32767, 40);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, m.level());   // no attack time
  m.update(0, 1040);                          // 1 s of silence: 24 dB down
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.5f, m.level());
  m.update(0, 3040);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, m.level());   // floored, not below
  TEST_ASSERT_EQUAL_FLOAT(LevelMeter::FLOOR_DB, m.db());
}

void test_a_louder_block_during_the_fall_lifts_it_again() {
  LevelMeter m;
  m.update(32767, 0);
  m.update(0, 500);                           // -12 dB
  m.update(2067, 520);                        // -24 dB: under the falling bar
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.74f, m.level());
  m.update(32767, 540);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, m.level());
}

void test_the_first_update_does_not_fall_from_time_zero() {
  LevelMeter m;
  m.update(32767, 100000);  // a late first frame must not decay the first peak
  TEST_ASSERT_EQUAL_FLOAT(1.0f, m.level());
}

void test_fall_survives_millis_wrapping() {
  LevelMeter m;
  m.update(32767, 0xFFFFFF00u);
  m.update(0, 0x00000100u);  // 512 ms later, across the wrap
  TEST_ASSERT_FLOAT_WITHIN(0.02f, (48.0f - 24.0f * 0.512f) / 48.0f, m.level());
}

void test_clip_is_held_for_a_second() {
  LevelMeter m;
  TEST_ASSERT_FALSE(m.clipped(0));
  m.update(LevelMeter::CLIP_PEAK - 1, 0);
  TEST_ASSERT_FALSE(m.clipped(0));
  m.update(LevelMeter::CLIP_PEAK, 10);
  m.update(0, 500);
  TEST_ASSERT_TRUE(m.clipped(500));
  TEST_ASSERT_TRUE(m.clipped(10 + LevelMeter::CLIP_HOLD_MS - 1));
  TEST_ASSERT_FALSE(m.clipped(10 + LevelMeter::CLIP_HOLD_MS));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_peak_of_an_empty_block_is_zero);
  RUN_TEST(test_peak_takes_the_largest_magnitude_of_either_sign);
  RUN_TEST(test_peak_of_minus_full_scale_fits);
  RUN_TEST(test_silence_reads_empty_and_full_scale_reads_full);
  RUN_TEST(test_the_scale_is_in_db);
  RUN_TEST(test_a_peak_below_the_floor_reads_empty);
  RUN_TEST(test_rise_is_instant_and_fall_is_steady);
  RUN_TEST(test_a_louder_block_during_the_fall_lifts_it_again);
  RUN_TEST(test_the_first_update_does_not_fall_from_time_zero);
  RUN_TEST(test_fall_survives_millis_wrapping);
  RUN_TEST(test_clip_is_held_for_a_second);
  return UNITY_END();
}
