// Status-LED fades and pot-to-volume scaling.
#include <unity.h>

#include "led_pattern.h"
#include "volume.h"

void setUp() {}
void tearDown() {}

static const uint32_t NO = led::NO_HIT;

void test_duty_spans_dark_to_full_with_gamma() {
  TEST_ASSERT_EQUAL_UINT8(0, ledDuty(0.0f));
  TEST_ASSERT_EQUAL_UINT8(255, ledDuty(1.0f));
  TEST_ASSERT_UINT8_WITHIN(1, 55, ledDuty(0.5f));  // half as bright to the eye is ~22% duty
  TEST_ASSERT_EQUAL_UINT8(0, ledDuty(-1.0f));
  TEST_ASSERT_EQUAL_UINT8(255, ledDuty(3.0f));
  TEST_ASSERT_EQUAL_UINT8(0, ledDuty(0.0f / 0.0f));  // NaN stays dark
}

void test_duty_never_falls_as_brightness_rises() {
  uint8_t prev = 0;
  for (int i = 0; i <= 100; ++i) {
    uint8_t d = ledDuty(i / 100.0f);
    TEST_ASSERT_TRUE(d >= prev);
    prev = d;
  }
}

void test_recording_is_solid() {
  for (uint32_t t = 0; t < 3000; t += 7) TEST_ASSERT_EQUAL_UINT8(255, ledLevel(LoopState::Recording, 0, 0, NO, t));
}

void test_overdubbing_pulses_between_a_floor_and_full() {
  TEST_ASSERT_EQUAL_UINT8(255, ledLevel(LoopState::Overdubbing, 1000, 0, NO, 0));
  TEST_ASSERT_EQUAL_UINT8(ledDuty(led::OVERDUB_FLOOR),
                          ledLevel(LoopState::Overdubbing, 1000, 0, NO, led::OVERDUB_MS / 2));
  TEST_ASSERT_EQUAL_UINT8(255, ledLevel(LoopState::Overdubbing, 1000, 0, NO, led::OVERDUB_MS * 3));
  uint8_t quarter = ledLevel(LoopState::Overdubbing, 1000, 0, NO, led::OVERDUB_MS / 4);
  TEST_ASSERT_TRUE(quarter > ledDuty(led::OVERDUB_FLOOR) && quarter < 255);
}

void test_playing_flashes_on_the_downbeat_and_fades() {
  TEST_ASSERT_EQUAL_UINT8(255, ledLevel(LoopState::Playing, 1000, 0, NO, 5));
  uint8_t mid = ledLevel(LoopState::Playing, 1000, led::DOWNBEAT_FADE_MS / 2, NO, 5);
  TEST_ASSERT_EQUAL_UINT8(ledDuty(0.5f), mid);
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Playing, 1000, led::DOWNBEAT_FADE_MS, NO, 5));
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Playing, 1000, 500, 0, 5));  // hits don't flash while playing
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Playing, 0, 0, NO, 5));      // no loop, no pulse
}

void test_the_downbeat_fade_never_brightens() {
  uint8_t prev = 255;
  for (uint32_t pos = 0; pos <= led::DOWNBEAT_FADE_MS; pos += 10) {
    uint8_t d = ledLevel(LoopState::Playing, 1000, pos, NO, 0);
    TEST_ASSERT_TRUE(d <= prev);
    prev = d;
  }
}

void test_stopped_breathes_dimly() {
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Stopped, 1000, 0, NO, 0));
  TEST_ASSERT_EQUAL_UINT8(ledDuty(led::BREATH_PEAK), ledLevel(LoopState::Stopped, 1000, 0, NO, led::BREATH_MS / 2));
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Stopped, 1000, 0, NO, led::BREATH_MS));
  for (uint32_t t = 0; t < 2 * led::BREATH_MS; t += 37) {
    TEST_ASSERT_TRUE(ledLevel(LoopState::Stopped, 1000, 0, NO, t) <= ledDuty(led::BREATH_PEAK));
  }
}

void test_a_hit_shows_over_the_breath_while_stopped() {
  uint32_t peak = led::BREATH_MS / 2;
  TEST_ASSERT_EQUAL_UINT8(255, ledLevel(LoopState::Stopped, 1000, 0, 0, peak));
  // Once the flash fades below the breath, the breath shows again.
  TEST_ASSERT_EQUAL_UINT8(ledDuty(led::BREATH_PEAK), ledLevel(LoopState::Stopped, 1000, 0, 200, peak));
}

void test_empty_is_dark_except_for_fading_hits() {
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Empty, 0, 0, NO, 1500));
  TEST_ASSERT_EQUAL_UINT8(255, ledLevel(LoopState::Empty, 0, 0, 0, 1500));
  TEST_ASSERT_EQUAL_UINT8(ledDuty(0.5f), ledLevel(LoopState::Empty, 0, 0, led::HIT_FADE_MS / 2, 1500));
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Empty, 0, 0, led::HIT_FADE_MS, 1500));
  TEST_ASSERT_EQUAL_UINT8(0, ledLevel(LoopState::Empty, 0, 0, 100000, 1500));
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

void test_codec_volume_spans_minus_45_to_plus_4_5_db() {
  TEST_ASSERT_EQUAL_INT(0, codecVolumeStep(0.0f));
  TEST_ASSERT_EQUAL_INT(33, codecVolumeStep(1.0f));
  TEST_ASSERT_EQUAL_FLOAT(-45.0f, codecVolumeDb(0.0f));
  TEST_ASSERT_EQUAL_FLOAT(4.5f, codecVolumeDb(1.0f));
  TEST_ASSERT_EQUAL_FLOAT(-21.0f, codecVolumeDb(0.5f));  // 50% -> step 16
}

void test_codec_volume_truncates_like_the_driver() {
  TEST_ASSERT_EQUAL_INT(0, codecVolumeStep(0.029f));  // 2% -> step 0
  TEST_ASSERT_EQUAL_INT(1, codecVolumeStep(0.03f));
  TEST_ASSERT_EQUAL_INT(32, codecVolumeStep(0.989f));  // 98% -> step 32
}

void test_codec_volume_clamps_bad_input() {
  TEST_ASSERT_EQUAL_INT(0, codecVolumeStep(-1.0f));
  TEST_ASSERT_EQUAL_INT(33, codecVolumeStep(7.0f));
  TEST_ASSERT_EQUAL_INT(0, codecVolumeStep(0.0f / 0.0f));
}

void test_codec_volume_never_falls_as_the_pot_rises() {
  int prev = 0;
  for (int c = 0; c <= ADC_COUNTS; ++c) {
    int step = codecVolumeStep(scaleVolume(c));
    TEST_ASSERT_TRUE(step >= prev);
    prev = step;
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_duty_spans_dark_to_full_with_gamma);
  RUN_TEST(test_duty_never_falls_as_brightness_rises);
  RUN_TEST(test_recording_is_solid);
  RUN_TEST(test_overdubbing_pulses_between_a_floor_and_full);
  RUN_TEST(test_playing_flashes_on_the_downbeat_and_fades);
  RUN_TEST(test_the_downbeat_fade_never_brightens);
  RUN_TEST(test_stopped_breathes_dimly);
  RUN_TEST(test_a_hit_shows_over_the_breath_while_stopped);
  RUN_TEST(test_empty_is_dark_except_for_fading_hits);
  RUN_TEST(test_volume_spans_zero_to_one);
  RUN_TEST(test_volume_clamps_out_of_range_readings);
  RUN_TEST(test_codec_volume_spans_minus_45_to_plus_4_5_db);
  RUN_TEST(test_codec_volume_truncates_like_the_driver);
  RUN_TEST(test_codec_volume_clamps_bad_input);
  RUN_TEST(test_codec_volume_never_falls_as_the_pot_rises);
  return UNITY_END();
}
