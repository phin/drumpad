// Sample bank naming and ordering.
#include <string.h>
#include <unity.h>

#include "sample_names.h"

using samples::MAX_PATH;

void setUp() {}
void tearDown() {}

static void assertBasename(const char* path, size_t out_len, const char* expected) {
  char out[32];
  memset(out, '#', sizeof(out));
  samples::basename(path, out, out_len);
  TEST_ASSERT_EQUAL_STRING(expected, out);
}

void test_basename_strips_directory_and_extension() {
  assertBasename("/snare/clean-drum-snare.wav", 32, "clean-drum-snare");
  assertBasename("kick.wav", 32, "kick");
  assertBasename("/hat/open", 32, "open");
  assertBasename("/hat/my.hat.v2.wav", 32, "my.hat.v2");  // only the last dot
  assertBasename("/hat/", 32, "");
}

void test_basename_truncates_to_the_buffer() {
  assertBasename("/snare/clean-drum-snare.wav", 8, "clean-d");
  assertBasename("/snare/clean-drum-snare.wav", 1, "");
}

void test_basename_leaves_a_zero_length_buffer_alone() {
  char out[2] = {'x', 'y'};
  samples::basename("/a/b.wav", out, 0);
  TEST_ASSERT_EQUAL_CHAR('x', out[0]);
}

void test_is_wav_matches_the_extension_in_any_case() {
  TEST_ASSERT_TRUE(samples::isWav("a.wav"));
  TEST_ASSERT_TRUE(samples::isWav("RIM.WAV"));
  TEST_ASSERT_FALSE(samples::isWav(".wav"));
  TEST_ASSERT_FALSE(samples::isWav("wav"));
  TEST_ASSERT_FALSE(samples::isWav("a.wave"));
  TEST_ASSERT_FALSE(samples::isWav("a.mp3"));
  TEST_ASSERT_FALSE(samples::isWav(""));
}

void test_paths_sort_case_insensitively() {
  char paths[4][MAX_PATH] = {"/snare/rim.wav", "/snare/Brush.wav", "/snare/ACOUSTIC.wav", "/snare/clap.wav"};
  samples::sortPaths(paths, 4);
  TEST_ASSERT_EQUAL_STRING("/snare/ACOUSTIC.wav", paths[0]);
  TEST_ASSERT_EQUAL_STRING("/snare/Brush.wav", paths[1]);
  TEST_ASSERT_EQUAL_STRING("/snare/clap.wav", paths[2]);
  TEST_ASSERT_EQUAL_STRING("/snare/rim.wav", paths[3]);
}

void test_sorting_is_plain_character_order_for_numbers() {
  char paths[3][MAX_PATH] = {"/k/9.wav", "/k/10.wav", "/k/02.wav"};
  samples::sortPaths(paths, 3);
  TEST_ASSERT_EQUAL_STRING("/k/02.wav", paths[0]);
  TEST_ASSERT_EQUAL_STRING("/k/10.wav", paths[1]);  // name them 01, 02 … 10 to keep order
  TEST_ASSERT_EQUAL_STRING("/k/9.wav", paths[2]);
}

void test_sorting_zero_or_one_path_changes_nothing() {
  char paths[1][MAX_PATH] = {"/only.wav"};
  samples::sortPaths(paths, 0);
  samples::sortPaths(paths, 1);
  TEST_ASSERT_EQUAL_STRING("/only.wav", paths[0]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_basename_strips_directory_and_extension);
  RUN_TEST(test_basename_truncates_to_the_buffer);
  RUN_TEST(test_basename_leaves_a_zero_length_buffer_alone);
  RUN_TEST(test_is_wav_matches_the_extension_in_any_case);
  RUN_TEST(test_paths_sort_case_insensitively);
  RUN_TEST(test_sorting_is_plain_character_order_for_numbers);
  RUN_TEST(test_sorting_zero_or_one_path_changes_nothing);
  return UNITY_END();
}
