// Status-LED rhythms and pot-to-volume scaling.
#include <unity.h>

#include "led_pattern.h"
#include "volume.h"

void setUp() {}
void tearDown() {}

void test_recording_is_solid() {
  for (uint32_t t = 0; t < 3000; t += 7) TEST_ASSERT_TRUE(ledLit(LoopState::Recording, 0, 0, false, t));
}

void test_overdubbing_blinks_at_five_hertz() {
  TEST_ASSERT_TRUE(ledLit(LoopState::Overdubbing, 1000, 0, false, 0));
  TEST_ASSERT_TRUE(ledLit(LoopState::Overdubbing, 1000, 0, false, 99));
  TEST_ASSERT_FALSE(ledLit(LoopState::Overdubbing, 1000, 0, false, 100));
  TEST_ASSERT_FALSE(ledLit(LoopState::Overdubbing, 1000, 0, false, 199));
  TEST_ASSERT_TRUE(ledLit(LoopState::Overdubbing, 1000, 0, false, 200));
}

void test_playing_pulses_at_the_top_of_each_pass_only() {
  TEST_ASSERT_TRUE(ledLit(LoopState::Playing, 1000, 0, false, 5));
  TEST_ASSERT_TRUE(ledLit(LoopState::Playing, 1000, 79, false, 5));
  TEST_ASSERT_FALSE(ledLit(LoopState::Playing, 1000, 80, false, 5));
  TEST_ASSERT_FALSE(ledLit(LoopState::Playing, 1000, 500, true, 5));  // hits don't tick while playing
  TEST_ASSERT_FALSE(ledLit(LoopState::Playing, 0, 0, false, 5));      // no loop, no pulse
}

void test_stopped_beats_a_slow_heartbeat_and_shows_hits() {
  TEST_ASSERT_TRUE(ledLit(LoopState::Stopped, 1000, 0, false, 1500));
  TEST_ASSERT_TRUE(ledLit(LoopState::Stopped, 1000, 0, false, 1559));
  TEST_ASSERT_FALSE(ledLit(LoopState::Stopped, 1000, 0, false, 1560));
  TEST_ASSERT_FALSE(ledLit(LoopState::Stopped, 1000, 0, false, 2999));
  TEST_ASSERT_TRUE(ledLit(LoopState::Stopped, 1000, 0, true, 2999));
}

void test_empty_is_dark_except_for_hits() {
  TEST_ASSERT_FALSE(ledLit(LoopState::Empty, 0, 0, false, 1500));
  TEST_ASSERT_TRUE(ledLit(LoopState::Empty, 0, 0, true, 1500));
}

void test_volume_spans_zero_to_one() {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, scaleVolume(0));
  TEST_ASSERT_EQUAL_FLOAT(1.0f, scaleVolume(ADC_COUNTS));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.5f, scaleVolume(2048));
}

void test_volume_clamps_out_of_range_readings() {
  TEST_ASSERT_EQUAL_FLOAT(0.0f, scaleVolume(-5));
  TEST_ASSERT_EQUAL_FLOAT(1.0f, scaleVolume(9999));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_recording_is_solid);
  RUN_TEST(test_overdubbing_blinks_at_five_hertz);
  RUN_TEST(test_playing_pulses_at_the_top_of_each_pass_only);
  RUN_TEST(test_stopped_beats_a_slow_heartbeat_and_shows_hits);
  RUN_TEST(test_empty_is_dark_except_for_hits);
  RUN_TEST(test_volume_spans_zero_to_one);
  RUN_TEST(test_volume_clamps_out_of_range_readings);
  return UNITY_END();
}
