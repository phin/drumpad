// The pedal's end of the link to the child ESP32.
#include <string.h>
#include <unity.h>

#include "child_pads.h"
#include "velocity.h"

void setUp() {}
void tearDown() {}

static PressEvent ev[ChildPads::PADS];
static uint8_t    vel[ChildPads::PADS];

static void feed(ChildPads& c, const char* s, uint32_t now) {
  c.feed((const uint8_t*)s, strlen(s), now);
}

void test_a_hit_comes_out_with_its_velocity() {
  ChildPads c;
  feed(c, "H2,187*68\n", 10);
  c.poll(10, ev, vel);
  TEST_ASSERT_EQUAL(PressEvent::None, ev[0]);
  TEST_ASSERT_EQUAL(PressEvent::Short, ev[1]);
  TEST_ASSERT_EQUAL_UINT8(187, vel[1]);
  TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, vel[0]);
  c.poll(11, ev, vel);
  TEST_ASSERT_EQUAL(PressEvent::None, ev[1]);  // once only
}

void test_a_hold_comes_out_as_long_at_full_velocity() {
  ChildPads c;
  feed(c, "L2*7E\n", 10);
  c.poll(10, ev, vel);
  TEST_ASSERT_EQUAL(PressEvent::Long, ev[1]);
  TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, vel[1]);
}

void test_two_events_for_one_pad_take_two_polls_in_order() {
  ChildPads c;
  feed(c, "H2,187*68\nL2*7E\nH1,1*64\n", 10);
  c.poll(10, ev, vel);
  TEST_ASSERT_EQUAL(PressEvent::Short, ev[1]);
  TEST_ASSERT_EQUAL(PressEvent::None, ev[0]);  // queued behind pad 2's hold
  c.poll(11, ev, vel);
  TEST_ASSERT_EQUAL(PressEvent::Long, ev[1]);
  TEST_ASSERT_EQUAL(PressEvent::Short, ev[0]);
  TEST_ASSERT_EQUAL_UINT8(1, vel[0]);
}

void test_different_pads_come_out_in_one_poll() {
  ChildPads c;
  feed(c, "H1,1*64\nH3,255*65\n", 10);
  c.poll(10, ev, vel);
  TEST_ASSERT_EQUAL(PressEvent::Short, ev[0]);
  TEST_ASSERT_EQUAL(PressEvent::Short, ev[2]);
  TEST_ASSERT_EQUAL_UINT8(255, vel[2]);
}

void test_the_first_good_line_connects() {
  ChildPads c;
  bool now;
  TEST_ASSERT_FALSE(c.connected());
  feed(c, "garbage\n", 5);
  TEST_ASSERT_FALSE(c.connected());
  feed(c, "A4095*49\n", 10);
  TEST_ASSERT_TRUE(c.connected());
  TEST_ASSERT_TRUE(c.takeConnectionChange(now));
  TEST_ASSERT_TRUE(now);
  TEST_ASSERT_FALSE(c.takeConnectionChange(now));
}

void test_silence_past_the_limit_disconnects_and_a_line_reconnects() {
  ChildPads c;
  bool now;
  feed(c, "A4095*49\n", 1000);
  c.takeConnectionChange(now);
  c.poll(1000 + ChildPads::LOST_MS, ev, vel);
  TEST_ASSERT_TRUE(c.connected());  // exactly the limit is still alive
  c.poll(1001 + ChildPads::LOST_MS, ev, vel);
  TEST_ASSERT_FALSE(c.connected());
  TEST_ASSERT_TRUE(c.takeConnectionChange(now));
  TEST_ASSERT_FALSE(now);
  feed(c, "A4095*49\n", 2000);
  TEST_ASSERT_TRUE(c.takeConnectionChange(now));
  TEST_ASSERT_TRUE(now);
}

void test_garbled_lines_dont_keep_the_link_alive() {
  ChildPads c;
  feed(c, "A4095*49\n", 0);
  feed(c, "A4095*48\n", 400);  // bad checksum
  c.poll(600, ev, vel);
  TEST_ASSERT_FALSE(c.connected());
  TEST_ASSERT_EQUAL_UINT32(1, c.rejected());
}

void test_a_hit_received_before_the_link_dropped_still_plays() {
  ChildPads c;
  feed(c, "H1,90*5C\n", 0);
  c.poll(10000, ev, vel);
  TEST_ASSERT_FALSE(c.connected());
  TEST_ASSERT_EQUAL(PressEvent::Short, ev[0]);
}

void test_the_knob_reads_full_until_the_child_reports() {
  ChildPads c;
  TEST_ASSERT_EQUAL_UINT16(LINK_KNOB_MAX, c.knob());
  feed(c, "A0*71\n", 10);
  TEST_ASSERT_EQUAL_UINT16(0, c.knob());
  c.poll(10000, ev, vel);  // the link drops: the knob keeps its last reading
  TEST_ASSERT_EQUAL_UINT16(0, c.knob());
}

void test_a_full_queue_drops_and_counts_the_overflow() {
  ChildPads c;
  for (int i = 0; i < ChildPads::QUEUE + 2; ++i) feed(c, "L1*7D\n", 10);
  TEST_ASSERT_EQUAL_UINT32(2, c.dropped());
  int delivered = 0;
  for (int i = 0; i < ChildPads::QUEUE + 2; ++i) {
    c.poll(10, ev, vel);
    delivered += ev[0] == PressEvent::Long;
  }
  TEST_ASSERT_EQUAL_INT(ChildPads::QUEUE, delivered);
}

void test_the_millis_wrap_doesnt_disconnect() {
  ChildPads c;
  feed(c, "A4095*49\n", 0xFFFFFF00u);
  c.poll(0x00000010u, ev, vel);  // 272 ms later, across the wrap
  TEST_ASSERT_TRUE(c.connected());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_hit_comes_out_with_its_velocity);
  RUN_TEST(test_a_hold_comes_out_as_long_at_full_velocity);
  RUN_TEST(test_two_events_for_one_pad_take_two_polls_in_order);
  RUN_TEST(test_different_pads_come_out_in_one_poll);
  RUN_TEST(test_the_first_good_line_connects);
  RUN_TEST(test_silence_past_the_limit_disconnects_and_a_line_reconnects);
  RUN_TEST(test_garbled_lines_dont_keep_the_link_alive);
  RUN_TEST(test_a_hit_received_before_the_link_dropped_still_plays);
  RUN_TEST(test_the_knob_reads_full_until_the_child_reports);
  RUN_TEST(test_a_full_queue_drops_and_counts_the_overflow);
  RUN_TEST(test_the_millis_wrap_doesnt_disconnect);
  return UNITY_END();
}
