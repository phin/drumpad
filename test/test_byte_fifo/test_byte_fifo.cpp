// The byte queue between the drum chain and the audio loop.
#include <unity.h>

#include "byte_fifo.h"

void setUp() {}
void tearDown() {}

static const uint8_t SRC[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

void test_bytes_come_out_in_order() {
  ByteFifo<8> q;
  TEST_ASSERT_EQUAL_size_t(5, q.write(SRC, 5));
  uint8_t got[8] = {};
  TEST_ASSERT_EQUAL_size_t(5, q.read(got, 8));
  TEST_ASSERT_EQUAL_UINT8_ARRAY(SRC, got, 5);
  TEST_ASSERT_EQUAL_size_t(0, q.available());
}

void test_a_full_queue_takes_only_what_fits() {
  ByteFifo<8> q;
  TEST_ASSERT_EQUAL_size_t(8, q.write(SRC, 10));
  TEST_ASSERT_EQUAL_size_t(0, q.space());
  TEST_ASSERT_EQUAL_size_t(0, q.write(SRC, 1));
  uint8_t got[8];
  q.read(got, 8);
  TEST_ASSERT_EQUAL_UINT8_ARRAY(SRC, got, 8);
}

void test_reads_and_writes_wrap_around_the_end() {
  ByteFifo<8> q;
  uint8_t got[8];
  q.write(SRC, 6);
  q.read(got, 5);                     // head at 5, one byte left
  TEST_ASSERT_EQUAL_size_t(6, q.write(SRC + 4, 6));  // wraps
  TEST_ASSERT_EQUAL_size_t(7, q.available());
  TEST_ASSERT_EQUAL_size_t(7, q.read(got, 8));
  const uint8_t want[] = {6, 5, 6, 7, 8, 9, 10};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(want, got, 7);
}

void test_reading_an_empty_queue_gives_nothing() {
  ByteFifo<4> q;
  uint8_t got[4] = {42, 42, 42, 42};
  TEST_ASSERT_EQUAL_size_t(0, q.read(got, 4));
  TEST_ASSERT_EQUAL_UINT8(42, got[0]);
}

void test_clear_empties_it() {
  ByteFifo<8> q;
  q.write(SRC, 7);
  q.clear();
  TEST_ASSERT_EQUAL_size_t(0, q.available());
  TEST_ASSERT_EQUAL_size_t(8, q.space());
  uint8_t got[2];
  q.write(SRC + 8, 2);
  q.read(got, 2);
  TEST_ASSERT_EQUAL_UINT8(9, got[0]);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_bytes_come_out_in_order);
  RUN_TEST(test_a_full_queue_takes_only_what_fits);
  RUN_TEST(test_reads_and_writes_wrap_around_the_end);
  RUN_TEST(test_reading_an_empty_queue_gives_nothing);
  RUN_TEST(test_clear_empties_it);
  return UNITY_END();
}
