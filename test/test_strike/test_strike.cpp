// One FSR pad's readings → hits with a velocity, and velocity → gain.
#include <math.h>
#include <unity.h>

#include "strike.h"
#include "velocity.h"

#define ASSERT_EVENT(expected, actual) TEST_ASSERT_EQUAL_INT((int)(expected), (int)(actual))

void setUp() {}
void tearDown() {}

static const int16_t  REST = 26400;  // 3.3 V on ±4.096 V full scale
static const uint32_t STEP = 9000;   // one reading of this pad per sweep of three
static const uint32_t LONG = 600000;

// The reading for a given pressure, 0..1 below rest.
static int16_t at(float pressure) { return (int16_t)(REST * (1.0f - pressure)); }

struct Pad {
  StrikeDetector s;
  uint32_t       t = 0;
  uint8_t        vel = 0;
  Pad() {
    s.configure(LONG);
    feed(0.0f);  // learns the rest level
  }
  PressEvent feed(float pressure, uint32_t step = STEP) {
    t += step;
    vel = 0;
    return s.update(at(pressure), t, vel);
  }
};

void test_a_light_touch_below_the_threshold_is_ignored() {
  Pad p;
  for (int i = 0; i < 20; ++i) ASSERT_EVENT(PressEvent::None, p.feed(0.10f));
}

void test_a_hit_fires_once_its_peak_is_known() {
  Pad p;
  ASSERT_EVENT(PressEvent::None, p.feed(0.40f));   // crosses ON: still rising?
  ASSERT_EVENT(PressEvent::Short, p.feed(0.30f));  // falling: the peak was 0.40
  TEST_ASSERT_EQUAL_UINT8(velocityFromPressure(0.40f), p.vel);
  TEST_ASSERT_TRUE(p.s.held());
}

void test_a_rise_inside_the_window_raises_the_velocity() {
  Pad p;
  ASSERT_EVENT(PressEvent::None, p.feed(0.30f));
  ASSERT_EVENT(PressEvent::None, p.feed(0.50f, 3000));  // still rising, within the window
  ASSERT_EVENT(PressEvent::Short, p.feed(0.45f, 3000));
  TEST_ASSERT_EQUAL_UINT8(velocityFromPressure(0.50f), p.vel);
}

void test_a_rise_that_outlasts_the_window_fires_at_the_window() {
  Pad p;
  ASSERT_EVENT(PressEvent::None, p.feed(0.20f));
  ASSERT_EVENT(PressEvent::Short, p.feed(0.60f, StrikeDetector::PEAK_WINDOW_US));
  TEST_ASSERT_EQUAL_UINT8(velocityFromPressure(0.60f), p.vel);
}

void test_a_full_strike_fires_on_its_first_reading() {
  Pad p;
  ASSERT_EVENT(PressEvent::Short, p.feed(0.90f));
  TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, p.vel);
}

void test_harder_hits_get_higher_velocity() {
  uint8_t prev = 0;
  for (float peak = 0.2f; peak <= 0.8f; peak += 0.1f) {
    Pad p;
    p.feed(peak);
    ASSERT_EVENT(PressEvent::Short, p.feed(peak - 0.05f));
    TEST_ASSERT_TRUE(p.vel > prev);
    prev = p.vel;
  }
}

void test_a_tap_seen_in_one_reading_still_fires() {
  Pad p;
  ASSERT_EVENT(PressEvent::None, p.feed(0.35f));
  ASSERT_EVENT(PressEvent::Short, p.feed(0.0f));  // already let go
  TEST_ASSERT_EQUAL_UINT8(velocityFromPressure(0.35f), p.vel);
  TEST_ASSERT_FALSE(p.s.held());
}

void test_wobbling_above_the_off_level_does_not_retrigger() {
  Pad p;
  p.feed(0.5f);
  ASSERT_EVENT(PressEvent::Short, p.feed(0.4f));
  for (int i = 0; i < 10; ++i) {
    ASSERT_EVENT(PressEvent::None, p.feed(0.10f));
    ASSERT_EVENT(PressEvent::None, p.feed(0.30f));
  }
}

void test_a_bounce_straight_after_a_hit_is_ignored() {
  Pad p;
  ASSERT_EVENT(PressEvent::Short, p.feed(0.9f));
  ASSERT_EVENT(PressEvent::None, p.feed(0.0f, 5000));  // let go
  ASSERT_EVENT(PressEvent::None, p.feed(0.9f, 5000));  // 10 ms after the hit
  ASSERT_EVENT(PressEvent::None, p.feed(0.0f, 5000));
  ASSERT_EVENT(PressEvent::Short, p.feed(0.9f, StrikeDetector::RETRIGGER_US));
}

void test_a_drum_roll_fires_every_hit() {
  Pad p;
  int hits = 0;
  for (int i = 0; i < 8; ++i) {
    if (p.feed(0.9f, 10000) == PressEvent::Short) ++hits;
    p.feed(0.0f, 30000);
  }
  TEST_ASSERT_EQUAL_INT(8, hits);
}

void test_holding_a_pad_reports_long_once() {
  Pad p;
  ASSERT_EVENT(PressEvent::Short, p.feed(0.9f));
  int longs = 0;
  for (uint32_t held = 0; held < 2 * LONG; held += STEP) {
    if (p.feed(0.5f) == PressEvent::Long) ++longs;
  }
  TEST_ASSERT_EQUAL_INT(1, longs);
}

void test_letting_go_before_the_threshold_means_no_long() {
  Pad p;
  ASSERT_EVENT(PressEvent::Short, p.feed(0.9f));
  ASSERT_EVENT(PressEvent::None, p.feed(0.0f));
  for (uint32_t t = 0; t < 2 * LONG; t += STEP) ASSERT_EVENT(PressEvent::None, p.feed(0.0f));
}

void test_a_pad_held_at_power_up_does_not_fire() {
  StrikeDetector s;
  s.configure(LONG);
  uint8_t  v = 0;
  uint32_t t = 0;
  for (int i = 0; i < 10; ++i) ASSERT_EVENT(PressEvent::None, s.update(at(0.6f), t += STEP, v));
  ASSERT_EVENT(PressEvent::None, s.update(at(0.0f), t += STEP, v));  // let go: now it knows rest
  ASSERT_EVENT(PressEvent::None, s.update(at(0.6f), t += STEP, v));
  ASSERT_EVENT(PressEvent::Short, s.update(at(0.5f), t += STEP, v));
}

void test_an_input_that_never_reaches_a_volt_never_fires() {
  // No divider resistor, or the input shorted to ground.
  StrikeDetector s;
  s.configure(LONG);
  uint8_t  v = 0;
  uint32_t t = 0;
  for (int i = 0; i < 20; ++i) {
    ASSERT_EVENT(PressEvent::None, s.update(i % 2 ? 100 : StrikeDetector::MIN_REST - 1, t += STEP, v));
  }
}

void test_release_drops_a_strike_in_progress() {
  Pad p;
  ASSERT_EVENT(PressEvent::None, p.feed(0.4f));
  p.s.release();
  ASSERT_EVENT(PressEvent::None, p.feed(0.3f));
}

void test_negative_readings_count_as_full_pressure() {
  Pad p;
  p.vel = 0;
  ASSERT_EVENT(PressEvent::Short, p.s.update(-12, p.t += STEP, p.vel));
  TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, p.vel);
}

void test_timing_survives_the_microsecond_clock_wrapping() {
  StrikeDetector s;
  s.configure(LONG);
  uint8_t  v = 0;
  uint32_t t = UINT32_MAX - 20000;
  s.update(at(0.0f), t, v);
  ASSERT_EVENT(PressEvent::Short, s.update(at(0.9f), t += STEP, v));
  ASSERT_EVENT(PressEvent::None, s.update(at(0.5f), t += STEP, v));  // wrapped: 18 ms, not ~71 min
  ASSERT_EVENT(PressEvent::Long, s.update(at(0.5f), t += LONG, v));
}

void test_velocity_spans_one_to_full() {
  TEST_ASSERT_EQUAL_UINT8(1, velocityFromPressure(StrikeDetector::ON_PRESSURE));
  TEST_ASSERT_EQUAL_UINT8(255, velocityFromPressure(StrikeDetector::FULL_PRESSURE));
  TEST_ASSERT_EQUAL_UINT8(255, velocityFromPressure(1.0f));
  TEST_ASSERT_EQUAL_UINT8(1, velocityFromPressure(0.0f));
  TEST_ASSERT_EQUAL_UINT8(1, velocityFromPressure(0.0f / 0.0f));
}

void test_velocity_gain_is_even_in_db() {
  TEST_ASSERT_EQUAL_FLOAT(1.0f, velocityGain(FULL_VELOCITY));
  TEST_ASSERT_EQUAL_FLOAT(1.0f, velocityGain(0));  // loops saved before velocity
  TEST_ASSERT_FLOAT_WITHIN(0.001f, powf(10.0f, -VELOCITY_RANGE_DB / 20.0f), velocityGain(1));
  TEST_ASSERT_FLOAT_WITHIN(0.2f, -VELOCITY_RANGE_DB / 2.0f, 20.0f * log10f(velocityGain(128)));
  float prev = 0.0f;
  for (int v = 1; v <= 255; ++v) {
    TEST_ASSERT_TRUE(velocityGain((uint8_t)v) > prev);
    prev = velocityGain((uint8_t)v);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_light_touch_below_the_threshold_is_ignored);
  RUN_TEST(test_a_hit_fires_once_its_peak_is_known);
  RUN_TEST(test_a_rise_inside_the_window_raises_the_velocity);
  RUN_TEST(test_a_rise_that_outlasts_the_window_fires_at_the_window);
  RUN_TEST(test_a_full_strike_fires_on_its_first_reading);
  RUN_TEST(test_harder_hits_get_higher_velocity);
  RUN_TEST(test_a_tap_seen_in_one_reading_still_fires);
  RUN_TEST(test_wobbling_above_the_off_level_does_not_retrigger);
  RUN_TEST(test_a_bounce_straight_after_a_hit_is_ignored);
  RUN_TEST(test_a_drum_roll_fires_every_hit);
  RUN_TEST(test_holding_a_pad_reports_long_once);
  RUN_TEST(test_letting_go_before_the_threshold_means_no_long);
  RUN_TEST(test_a_pad_held_at_power_up_does_not_fire);
  RUN_TEST(test_an_input_that_never_reaches_a_volt_never_fires);
  RUN_TEST(test_release_drops_a_strike_in_progress);
  RUN_TEST(test_negative_readings_count_as_full_pressure);
  RUN_TEST(test_timing_survives_the_microsecond_clock_wrapping);
  RUN_TEST(test_velocity_spans_one_to_full);
  RUN_TEST(test_velocity_gain_is_even_in_db);
  return UNITY_END();
}
