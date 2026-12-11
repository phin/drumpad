// Start-up: silence, then a fade up to full.
#include <unity.h>

#include "fade_in.h"

void setUp() {}
void tearDown() {}

static void fill(int16_t* s, size_t frames, int16_t v) {
  for (size_t i = 0; i < 2 * frames; ++i) s[i] = v;
}

void test_the_hold_is_silent() {
  FadeIn f(4, 4);
  int16_t s[8];
  fill(s, 4, 30000);
  f.apply(s, 4);
  for (int16_t v : s) TEST_ASSERT_EQUAL_INT16(0, v);
}

void test_after_the_fade_samples_pass_untouched() {
  FadeIn f(2, 2);
  int16_t s[12];
  fill(s, 6, -32768);
  f.apply(s, 6);
  TEST_ASSERT_TRUE(f.done());
  for (int i = 8; i < 12; ++i) TEST_ASSERT_EQUAL_INT16(-32768, s[i]);
  fill(s, 6, 12345);
  f.apply(s, 6);
  for (int16_t v : s) TEST_ASSERT_EQUAL_INT16(12345, v);
}

void test_the_fade_rises_as_the_square_and_reaches_full() {
  FadeIn f(0, 4);
  int16_t s[8];
  fill(s, 4, 10000);
  f.apply(s, 4);
  const int16_t want[] = {625, 2500, 5625, 10000};  // (1/4)², (2/4)², (3/4)², 1
  for (int i = 0; i < 4; ++i) {
    TEST_ASSERT_EQUAL_INT16(want[i], s[2 * i]);
    TEST_ASSERT_EQUAL_INT16(want[i], s[2 * i + 1]);
  }
}

void test_both_channels_get_the_same_gain() {
  FadeIn f(1, 8);
  int16_t s[10] = {100, -100, 100, -100, 100, -100, 100, -100, 100, -100};
  f.apply(s, 5);
  for (int i = 0; i < 5; ++i) TEST_ASSERT_EQUAL_INT16(-s[2 * i], s[2 * i + 1]);
}

void test_block_size_doesnt_change_the_result() {
  FadeIn whole(3, 7), split(3, 7);
  int16_t a[24], b[24];
  fill(a, 12, 20000);
  fill(b, 12, 20000);
  whole.apply(a, 12);
  split.apply(b, 1);
  split.apply(b + 2, 5);
  split.apply(b + 12, 6);
  for (int i = 0; i < 24; ++i) TEST_ASSERT_EQUAL_INT16(a[i], b[i]);
}

void test_no_fade_jumps_to_full_after_the_hold() {
  FadeIn f(2, 0);
  int16_t s[6];
  fill(s, 3, 777);
  f.apply(s, 3);
  TEST_ASSERT_EQUAL_INT16(0, s[2]);
  TEST_ASSERT_EQUAL_INT16(777, s[4]);
  TEST_ASSERT_TRUE(f.done());
}

void test_no_hold_and_no_fade_passes_everything() {
  FadeIn f(0, 0);
  TEST_ASSERT_TRUE(f.done());
  int16_t s[2] = {-5, 5};
  f.apply(s, 1);
  TEST_ASSERT_EQUAL_INT16(-5, s[0]);
  TEST_ASSERT_EQUAL_INT16(5, s[1]);
}

void test_done_flips_on_the_last_faded_frame() {
  FadeIn f(2, 3);
  int16_t s[10] = {};
  f.apply(s, 4);
  TEST_ASSERT_FALSE(f.done());
  f.apply(s, 1);
  TEST_ASSERT_TRUE(f.done());
}

void test_an_empty_block_changes_nothing() {
  FadeIn f(1, 1);
  f.apply(nullptr, 0);
  TEST_ASSERT_FALSE(f.done());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_the_hold_is_silent);
  RUN_TEST(test_after_the_fade_samples_pass_untouched);
  RUN_TEST(test_the_fade_rises_as_the_square_and_reaches_full);
  RUN_TEST(test_both_channels_get_the_same_gain);
  RUN_TEST(test_block_size_doesnt_change_the_result);
  RUN_TEST(test_no_fade_jumps_to_full_after_the_hold);
  RUN_TEST(test_no_hold_and_no_fade_passes_everything);
  RUN_TEST(test_done_flips_on_the_last_faded_frame);
  RUN_TEST(test_an_empty_block_changes_nothing);
  return UNITY_END();
}
