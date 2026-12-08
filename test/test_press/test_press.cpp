// Debounce and short/long discrimination, shared by footswitches and pads.
#include <unity.h>

#include "press.h"

#define ASSERT_EVENT(expected, actual) TEST_ASSERT_EQUAL_INT((int)(expected), (int)(actual))

void setUp() {}
void tearDown() {}

static PressDecoder make(PressMode mode, uint16_t long_ms = 600) {
  PressDecoder d;
  d.configure(mode, long_ms);
  return d;
}

void test_instant_fires_on_the_press_edge_only() {
  PressDecoder d = make(PressMode::Instant, 0);
  ASSERT_EVENT(PressEvent::None, d.update(false, 1000));
  ASSERT_EVENT(PressEvent::Short, d.update(true, 1001));
  TEST_ASSERT_TRUE(d.isDown());
  ASSERT_EVENT(PressEvent::None, d.update(true, 5000));  // no hold in Instant mode
  ASSERT_EVENT(PressEvent::None, d.update(false, 5001));
  TEST_ASSERT_FALSE(d.isDown());
}

void test_first_edge_is_accepted_even_at_time_zero() {
  PressDecoder d = make(PressMode::Instant, 0);
  ASSERT_EVENT(PressEvent::Short, d.update(true, 0));
}

void test_bounces_inside_the_window_are_ignored() {
  PressDecoder d = make(PressMode::Instant, 0);
  ASSERT_EVENT(PressEvent::Short, d.update(true, 1000));
  ASSERT_EVENT(PressEvent::None, d.update(false, 1005));  // contact bounce
  ASSERT_EVENT(PressEvent::None, d.update(true, 1008));
  TEST_ASSERT_TRUE(d.isDown());
  ASSERT_EVENT(PressEvent::None, d.update(false, 1030));  // real release
  TEST_ASSERT_FALSE(d.isDown());
  ASSERT_EVENT(PressEvent::None, d.update(true, 1040));   // too soon after the release
  ASSERT_EVENT(PressEvent::Short, d.update(true, 1055));  // window over: a new hit
}

void test_a_rejected_edge_is_taken_once_the_window_passes() {
  PressDecoder d = make(PressMode::Instant, 0);
  d.update(true, 1000);
  ASSERT_EVENT(PressEvent::None, d.update(false, 1010));
  TEST_ASSERT_TRUE(d.isDown());
  d.update(false, 1024);
  TEST_ASSERT_TRUE(d.isDown());
  d.update(false, 1025);
  TEST_ASSERT_FALSE(d.isDown());
}

void test_short_long_reports_short_on_an_early_release() {
  PressDecoder d = make(PressMode::ShortLong);
  ASSERT_EVENT(PressEvent::None, d.update(true, 1000));
  ASSERT_EVENT(PressEvent::None, d.update(true, 1300));
  ASSERT_EVENT(PressEvent::Short, d.update(false, 1300));
}

void test_short_long_reports_long_at_the_threshold_and_no_short_after() {
  PressDecoder d = make(PressMode::ShortLong);
  d.update(true, 1000);
  ASSERT_EVENT(PressEvent::None, d.update(true, 1599));
  ASSERT_EVENT(PressEvent::Long, d.update(true, 1600));
  ASSERT_EVENT(PressEvent::None, d.update(true, 1700));
  ASSERT_EVENT(PressEvent::None, d.update(false, 2000));
}

void test_instant_long_reports_both_short_and_long() {
  PressDecoder d = make(PressMode::InstantLong);
  ASSERT_EVENT(PressEvent::Short, d.update(true, 1000));
  ASSERT_EVENT(PressEvent::Long, d.update(true, 1600));
  ASSERT_EVENT(PressEvent::None, d.update(false, 1700));
}

void test_long_fires_once_per_hold_and_again_on_the_next() {
  PressDecoder d = make(PressMode::InstantLong);
  d.update(true, 1000);
  ASSERT_EVENT(PressEvent::Long, d.update(true, 1600));
  ASSERT_EVENT(PressEvent::None, d.update(true, 9000));
  d.update(false, 9100);
  ASSERT_EVENT(PressEvent::Short, d.update(true, 9200));
  ASSERT_EVENT(PressEvent::Long, d.update(true, 9800));
}

void test_timing_survives_millis_wraparound() {
  PressDecoder d = make(PressMode::InstantLong);
  const uint32_t t = UINT32_MAX - 10;
  ASSERT_EVENT(PressEvent::Short, d.update(true, t));
  ASSERT_EVENT(PressEvent::None, d.update(false, t + 5));  // wrapped, still inside the window
  ASSERT_EVENT(PressEvent::Long, d.update(true, t + 600));
}

void test_configure_resets_a_held_decoder() {
  PressDecoder d = make(PressMode::Instant, 0);
  d.update(true, 1000);
  d.configure(PressMode::Instant, 0);
  TEST_ASSERT_FALSE(d.isDown());
  ASSERT_EVENT(PressEvent::Short, d.update(true, 1001));  // no leftover lockout
}

void test_a_one_sample_spike_after_quiet_counts_as_a_hit() {
  // The trade-off for zero added latency: the first edge is believed at once.
  PressDecoder d = make(PressMode::Instant, 0);
  ASSERT_EVENT(PressEvent::Short, d.update(true, 1000));
  ASSERT_EVENT(PressEvent::None, d.update(false, 1001));
  TEST_ASSERT_TRUE(d.isDown());  // the release waits out the window
}

static PressDecoder armedOnRelease(PressMode mode, uint16_t long_ms = 600) {
  PressDecoder d = make(mode, long_ms);
  d.armOnRelease();
  return d;
}

void test_a_switch_held_at_boot_never_fires() {
  PressMode modes[] = {PressMode::Instant, PressMode::InstantLong, PressMode::ShortLong};
  for (PressMode mode : modes) {
    PressDecoder d = armedOnRelease(mode);
    for (uint32_t t = 0; t <= 5000; t += 10) ASSERT_EVENT(PressEvent::None, d.update(true, t));
    TEST_ASSERT_FALSE(d.isDown());
  }
}

void test_releasing_a_switch_held_at_boot_is_not_a_press() {
  // ShortLong reports Short on release, so this is where a phantom would show.
  PressDecoder d = armedOnRelease(PressMode::ShortLong);
  ASSERT_EVENT(PressEvent::None, d.update(true, 0));
  ASSERT_EVENT(PressEvent::None, d.update(true, 300));
  ASSERT_EVENT(PressEvent::None, d.update(false, 400));
  ASSERT_EVENT(PressEvent::None, d.update(false, 1000));
}

void test_after_release_presses_count_as_usual() {
  PressDecoder d = armedOnRelease(PressMode::InstantLong);
  ASSERT_EVENT(PressEvent::None, d.update(true, 0));
  ASSERT_EVENT(PressEvent::None, d.update(false, 500));
  ASSERT_EVENT(PressEvent::Short, d.update(true, 1000));
  ASSERT_EVENT(PressEvent::Long, d.update(true, 1600));
}

void test_a_bouncing_release_is_not_read_as_a_press() {
  PressDecoder d = armedOnRelease(PressMode::Instant, 0);
  ASSERT_EVENT(PressEvent::None, d.update(true, 0));
  ASSERT_EVENT(PressEvent::None, d.update(false, 100));
  ASSERT_EVENT(PressEvent::None, d.update(true, 105));   // bounce inside the window
  ASSERT_EVENT(PressEvent::None, d.update(false, 110));
  ASSERT_EVENT(PressEvent::Short, d.update(true, 200));  // a real press later
}

void test_a_switch_at_rest_at_boot_works_from_the_start() {
  PressDecoder d = armedOnRelease(PressMode::Instant, 0);
  ASSERT_EVENT(PressEvent::None, d.update(false, 0));
  ASSERT_EVENT(PressEvent::Short, d.update(true, PressDecoder::DEBOUNCE_MS));
}

void test_configure_clears_arm_on_release() {
  PressDecoder d = armedOnRelease(PressMode::Instant, 0);
  d.configure(PressMode::Instant, 0);
  ASSERT_EVENT(PressEvent::Short, d.update(true, 0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_instant_fires_on_the_press_edge_only);
  RUN_TEST(test_first_edge_is_accepted_even_at_time_zero);
  RUN_TEST(test_bounces_inside_the_window_are_ignored);
  RUN_TEST(test_a_rejected_edge_is_taken_once_the_window_passes);
  RUN_TEST(test_short_long_reports_short_on_an_early_release);
  RUN_TEST(test_short_long_reports_long_at_the_threshold_and_no_short_after);
  RUN_TEST(test_instant_long_reports_both_short_and_long);
  RUN_TEST(test_long_fires_once_per_hold_and_again_on_the_next);
  RUN_TEST(test_timing_survives_millis_wraparound);
  RUN_TEST(test_configure_resets_a_held_decoder);
  RUN_TEST(test_a_one_sample_spike_after_quiet_counts_as_a_hit);
  RUN_TEST(test_a_switch_held_at_boot_never_fires);
  RUN_TEST(test_releasing_a_switch_held_at_boot_is_not_a_press);
  RUN_TEST(test_after_release_presses_count_as_usual);
  RUN_TEST(test_a_bouncing_release_is_not_read_as_a_press);
  RUN_TEST(test_a_switch_at_rest_at_boot_works_from_the_start);
  RUN_TEST(test_configure_clears_arm_on_release);
  return UNITY_END();
}
