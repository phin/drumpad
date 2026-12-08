// The on-flash loop format: round trips, byte layout, and every way a file can be bad.
#include <string.h>
#include <unity.h>

#include "looper.h"

void setUp() {}
void tearDown() {}

static Looper  A, B;
static uint8_t buf[Looper::MAX_SAVE_BYTES + 16];

static void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = (v >> (8 * i)) & 0xFF;
}

// A hand-built file: header plus `count` events, all valid unless the test edits them.
static size_t craft(uint32_t length, uint16_t count, uint8_t layers) {
  memset(buf, 0, sizeof(buf));
  memcpy(buf, "DPL1", 4);
  put32(buf + 4, length);
  buf[8]  = count & 0xFF;
  buf[9]  = count >> 8;
  buf[10] = layers;
  for (int i = 0; i < count; ++i) {
    uint8_t* e = buf + Looper::HEADER_BYTES + i * Looper::EVENT_BYTES;
    put32(e, length ? 1 + i % length : 0);
    e[4] = i % 3;
  }
  return Looper::HEADER_BYTES + count * Looper::EVENT_BYTES;
}

// A two-layer loop with a downbeat hit, saved from a real session.
static size_t saveSession() {
  A = Looper();
  A.onPrimaryPress(10000);
  A.onDrumHit(0, 10000, 200);
  A.onDrumHit(1, 10250);  // a pad with no pressure sensing: full
  A.onPrimaryPress(11000);
  DrumEvent out[8];
  A.tick(11000, out, 8);
  A.onPrimaryPress(11100);
  A.tick(11600, out, 8);
  A.onDrumHit(2, 11600, 40);
  A.onPrimaryPress(11700);
  return A.serialize(buf, sizeof(buf));
}

void test_a_saved_loop_comes_back_identical_and_stopped() {
  size_t n = saveSession();
  TEST_ASSERT_EQUAL_size_t(Looper::HEADER_BYTES + 3 * Looper::EVENT_BYTES, n);
  B = Looper();
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Ok, (int)B.deserialize(buf, n));
  TEST_ASSERT_EQUAL_STRING("Stopped", B.stateName());
  TEST_ASSERT_EQUAL_UINT32(A.lengthMs(), B.lengthMs());
  TEST_ASSERT_EQUAL_UINT8(A.layerCount(), B.layerCount());
  TEST_ASSERT_EQUAL_INT(A.eventCount(), B.eventCount());
  for (int i = 0; i < A.eventCount(); ++i) {
    TEST_ASSERT_EQUAL_UINT32(A.events()[i].t_ms, B.events()[i].t_ms);
    TEST_ASSERT_EQUAL_UINT8(A.events()[i].pad, B.events()[i].pad);
    TEST_ASSERT_EQUAL_UINT8(A.events()[i].layer, B.events()[i].layer);
    TEST_ASSERT_EQUAL_UINT8(A.events()[i].velocity, B.events()[i].velocity);
  }
  TEST_ASSERT_FALSE(B.takeDirty());
}

void test_a_restored_loop_plays_and_undoes_like_the_original() {
  size_t n = saveSession();
  B = Looper();
  B.deserialize(buf, n);
  B.onPlayStopPress(50000);
  DrumEvent out[8];
  TEST_ASSERT_EQUAL_INT(1, B.tick(50000, out, 8));  // the downbeat hit
  TEST_ASSERT_EQUAL_INT(1, B.onUndo());             // the overdub pass
  TEST_ASSERT_EQUAL_INT(-1, B.onUndo());
}

void test_the_bytes_are_little_endian_with_velocity_then_zero_padding() {
  size_t n = saveSession();
  TEST_ASSERT_EQUAL_MEMORY("DPL1", buf, 4);
  TEST_ASSERT_EQUAL_HEX8(0xE8, buf[4]);  // 1000 ms
  TEST_ASSERT_EQUAL_HEX8(0x03, buf[5]);
  TEST_ASSERT_EQUAL_HEX8(3, buf[8]);     // events
  TEST_ASSERT_EQUAL_HEX8(0, buf[9]);
  TEST_ASSERT_EQUAL_HEX8(2, buf[10]);    // layers
  TEST_ASSERT_EQUAL_HEX8(0, buf[11]);
  const uint8_t velocities[] = {200, 255, 40};
  for (int i = 0; i < 3; ++i) {
    size_t off = Looper::HEADER_BYTES + i * Looper::EVENT_BYTES;
    TEST_ASSERT_EQUAL_HEX8(velocities[i], buf[off + 6]);
    TEST_ASSERT_EQUAL_HEX8(0, buf[off + 7]);
  }
  TEST_ASSERT_EQUAL_size_t(Looper::HEADER_BYTES + 3 * Looper::EVENT_BYTES, n);
}

void test_nothing_is_saved_for_an_empty_loop_or_a_small_buffer() {
  A = Looper();
  TEST_ASSERT_EQUAL_size_t(0, A.serialize(buf, sizeof(buf)));
  A.onPrimaryPress(0);
  A.onPrimaryPress(1000);  // a length but no hits
  TEST_ASSERT_EQUAL_size_t(0, A.serialize(buf, sizeof(buf)));
  saveSession();
  TEST_ASSERT_EQUAL_size_t(0, A.serialize(buf, Looper::HEADER_BYTES + 2 * Looper::EVENT_BYTES));
}

void test_a_buffer_shorter_than_a_header_is_truncated() {
  B = Looper();
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Truncated, (int)B.deserialize(buf, 0));
  craft(1000, 1, 1);
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Truncated, (int)B.deserialize(buf, Looper::HEADER_BYTES - 1));
}

void test_bad_headers_are_rejected() {
  B = Looper();
  size_t n = craft(1000, 2, 1);
  buf[0] = 'X';
  TEST_ASSERT_EQUAL_INT((int)LoadResult::BadHeader, (int)B.deserialize(buf, n));

  n = craft(0, 2, 1);
  TEST_ASSERT_EQUAL_INT((int)LoadResult::BadHeader, (int)B.deserialize(buf, n));

  n = craft(1000, 0, 1);
  TEST_ASSERT_EQUAL_INT((int)LoadResult::BadHeader, (int)B.deserialize(buf, n));

  n = craft(1000, 1, 1);
  buf[8] = (Looper::MAX_EVENTS + 1) & 0xFF;
  buf[9] = (Looper::MAX_EVENTS + 1) >> 8;
  TEST_ASSERT_EQUAL_INT((int)LoadResult::BadHeader, (int)B.deserialize(buf, sizeof(buf)));
}

void test_a_file_shorter_than_its_event_count_is_truncated() {
  B = Looper();
  size_t n = craft(1000, 3, 1);
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Truncated, (int)B.deserialize(buf, n - 1));
}

void test_events_outside_the_loop_or_on_missing_layers_are_rejected() {
  B = Looper();
  size_t n = craft(1000, 2, 1);
  put32(buf + Looper::HEADER_BYTES + Looper::EVENT_BYTES, 1001);
  TEST_ASSERT_EQUAL_INT((int)LoadResult::BadEvent, (int)B.deserialize(buf, n));

  n = craft(1000, 2, 2);
  buf[Looper::HEADER_BYTES + 5] = 2;  // layer 2 of a 2-layer loop
  TEST_ASSERT_EQUAL_INT((int)LoadResult::BadEvent, (int)B.deserialize(buf, n));
}

void test_a_rejected_file_leaves_the_current_loop_alone() {
  saveSession();
  B = A;
  size_t n = craft(500, 4, 1);
  put32(buf + Looper::HEADER_BYTES + 3 * Looper::EVENT_BYTES, 9999);  // last event bad
  TEST_ASSERT_EQUAL_INT((int)LoadResult::BadEvent, (int)B.deserialize(buf, n));
  TEST_ASSERT_EQUAL_STRING("Playing", B.stateName());
  TEST_ASSERT_EQUAL_UINT32(1000, B.lengthMs());
  TEST_ASSERT_EQUAL_INT(3, B.eventCount());
  TEST_ASSERT_EQUAL_UINT32(A.events()[0].t_ms, B.events()[0].t_ms);
}

void test_older_files_load_downbeats_at_zero_and_zero_layers() {
  B = Looper();
  size_t n = craft(800, 2, 0);  // old firmware could write 0 layers…
  put32(buf + Looper::HEADER_BYTES, 0);  // …and a downbeat at t = 0
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Ok, (int)B.deserialize(buf, n));
  TEST_ASSERT_EQUAL_UINT8(1, B.layerCount());
  TEST_ASSERT_EQUAL_UINT32(800, B.events()[0].t_ms);
}

void test_files_from_before_velocity_load_at_full() {
  B = Looper();
  size_t n = craft(800, 3, 1);  // craft() leaves byte 6 at 0, as older firmware wrote it
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Ok, (int)B.deserialize(buf, n));
  for (int i = 0; i < 3; ++i) TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, B.events()[i].velocity);
}

void test_trailing_bytes_after_the_events_are_ignored() {
  B = Looper();
  size_t n = craft(1000, 2, 1);
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Ok, (int)B.deserialize(buf, n + 16));
  TEST_ASSERT_EQUAL_INT(2, B.eventCount());
}

void test_a_full_log_fits_the_largest_buffer() {
  A = Looper();
  A.onPrimaryPress(0);
  for (int i = 0; i < Looper::MAX_EVENTS; ++i) A.onDrumHit(0, 1 + i);
  A.onPrimaryPress(5000);
  size_t n = A.serialize(buf, Looper::MAX_SAVE_BYTES);
  TEST_ASSERT_EQUAL_size_t(Looper::MAX_SAVE_BYTES, n);
  B = Looper();
  TEST_ASSERT_EQUAL_INT((int)LoadResult::Ok, (int)B.deserialize(buf, n));
  TEST_ASSERT_EQUAL_INT(Looper::MAX_EVENTS, B.eventCount());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_saved_loop_comes_back_identical_and_stopped);
  RUN_TEST(test_a_restored_loop_plays_and_undoes_like_the_original);
  RUN_TEST(test_the_bytes_are_little_endian_with_velocity_then_zero_padding);
  RUN_TEST(test_nothing_is_saved_for_an_empty_loop_or_a_small_buffer);
  RUN_TEST(test_a_buffer_shorter_than_a_header_is_truncated);
  RUN_TEST(test_bad_headers_are_rejected);
  RUN_TEST(test_a_file_shorter_than_its_event_count_is_truncated);
  RUN_TEST(test_events_outside_the_loop_or_on_missing_layers_are_rejected);
  RUN_TEST(test_a_rejected_file_leaves_the_current_loop_alone);
  RUN_TEST(test_older_files_load_downbeats_at_zero_and_zero_layers);
  RUN_TEST(test_files_from_before_velocity_load_at_full);
  RUN_TEST(test_trailing_bytes_after_the_events_are_ignored);
  RUN_TEST(test_a_full_log_fits_the_largest_buffer);
  return UNITY_END();
}
