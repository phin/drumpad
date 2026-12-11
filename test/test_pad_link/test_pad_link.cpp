// The line format between the child ESP32 and the pedal.
#include <string.h>
#include <unity.h>

#include "pad_link.h"

void setUp() {}
void tearDown() {}

static char buf[32];

static const char* encode(LinkMessage m) {
  size_t n = encodeLink(m, buf, sizeof buf - 1);
  buf[n]   = '\0';
  return buf;
}

// Feeds a whole string; true if any line in it decoded, the last good one in `out`.
static bool decode(LinkDecoder& d, const char* s, LinkMessage& out) {
  bool any = false;
  for (; *s; ++s) any |= d.feed(*s, out);
  return any;
}

void test_each_kind_encodes_as_documented() {
  TEST_ASSERT_EQUAL_STRING("H2,187*68\n", encode({LinkKind::Hit, 1, 187}));
  TEST_ASSERT_EQUAL_STRING("L2*7E\n", encode({LinkKind::Hold, 1, 0}));
  TEST_ASSERT_EQUAL_STRING("A4095*49\n", encode({LinkKind::Alive, 0, 4095}));
  TEST_ASSERT_EQUAL_STRING("A0*71\n", encode({LinkKind::Alive, 0, 0}));
}

void test_the_longest_line_fits_its_bound() {
  TEST_ASSERT_EQUAL_size_t(LINK_MAX_BYTES, encodeLink({LinkKind::Hit, 2, 255}, buf, LINK_MAX_BYTES));
  TEST_ASSERT_EQUAL_size_t(0, encodeLink({LinkKind::Hit, 2, 255}, buf, LINK_MAX_BYTES - 1));
}

void test_out_of_range_messages_encode_nothing() {
  TEST_ASSERT_EQUAL_size_t(0, encodeLink({LinkKind::Hit, 3, 100}, buf, sizeof buf));
  TEST_ASSERT_EQUAL_size_t(0, encodeLink({LinkKind::Hit, 0, 0}, buf, sizeof buf));
  TEST_ASSERT_EQUAL_size_t(0, encodeLink({LinkKind::Hit, 0, 256}, buf, sizeof buf));
  TEST_ASSERT_EQUAL_size_t(0, encodeLink({LinkKind::Hold, 3, 0}, buf, sizeof buf));
  TEST_ASSERT_EQUAL_size_t(0, encodeLink({LinkKind::Alive, 0, 4096}, buf, sizeof buf));
}

void test_every_message_round_trips() {
  const LinkMessage msgs[] = {{LinkKind::Hit, 0, 1},   {LinkKind::Hit, 2, 255}, {LinkKind::Hold, 0, 0},
                              {LinkKind::Hold, 2, 0},  {LinkKind::Alive, 0, 0}, {LinkKind::Alive, 0, 4095}};
  for (const LinkMessage& m : msgs) {
    LinkDecoder d;
    LinkMessage got{};
    TEST_ASSERT_TRUE(decode(d, encode(m), got));
    TEST_ASSERT_EQUAL((int)m.kind, (int)got.kind);
    if (m.kind != LinkKind::Alive) TEST_ASSERT_EQUAL_UINT8(m.pad, got.pad);
    if (m.kind != LinkKind::Hold) TEST_ASSERT_EQUAL_UINT16(m.value, got.value);
  }
}

void test_a_bad_checksum_is_rejected() {
  LinkDecoder d;
  LinkMessage got{};
  TEST_ASSERT_FALSE(decode(d, "H2,187*69\n", got));
  TEST_ASSERT_FALSE(decode(d, "H3,187*68\n", got));  // one bit off in the pad: wrong sum
  TEST_ASSERT_EQUAL_UINT32(2, d.rejected());
}

void test_malformed_lines_are_rejected() {
  // Each carries a correct checksum, so only the field check can catch it.
  const char* bad[] = {"H4,10*51\n",  "H0,10*55\n",   "H1,0*65\n",  "H1,256*64\n", "H1*79\n", "H1,*55\n",
                       "H1,1x*1C\n",  "L4*78\n",      "L1,*51\n",   "A4096*4A\n",  "A*41\n",  "Z1*6B\n",
                       "A12345*70\n", "h1,10*74\n",   "*00\n",      "L2*7e\n"};
  for (const char* line : bad) {
    LinkDecoder d;
    LinkMessage got{};
    TEST_ASSERT_FALSE_MESSAGE(decode(d, line, got), line);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1, d.rejected(), line);
  }
}

void test_a_line_too_long_is_dropped_and_the_next_one_reads() {
  LinkDecoder d;
  LinkMessage got{};
  TEST_ASSERT_FALSE(decode(d, "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\n", got));
  TEST_ASSERT_EQUAL_UINT32(1, d.rejected());
  TEST_ASSERT_TRUE(decode(d, "L2*7E\n", got));
  TEST_ASSERT_EQUAL_UINT8(1, got.pad);
}

void test_noise_before_a_line_spoils_only_that_line() {
  LinkDecoder d;
  LinkMessage got{};
  TEST_ASSERT_FALSE(decode(d, "\xff\x03H2,187*68\n", got));
  TEST_ASSERT_TRUE(decode(d, "H2,187*68\n", got));
  TEST_ASSERT_EQUAL_UINT16(187, got.value);
}

void test_blank_lines_and_carriage_returns_are_ignored() {
  LinkDecoder d;
  LinkMessage got{};
  TEST_ASSERT_TRUE(decode(d, "\n\r\nA4095*49\r\n", got));
  TEST_ASSERT_EQUAL_UINT32(0, d.rejected());
}

void test_a_line_split_across_reads_still_decodes() {
  LinkDecoder d;
  LinkMessage got{};
  TEST_ASSERT_FALSE(decode(d, "H1,", got));
  TEST_ASSERT_FALSE(decode(d, "1*", got));
  TEST_ASSERT_TRUE(decode(d, "64\n", got));
  TEST_ASSERT_EQUAL_UINT8(0, got.pad);
  TEST_ASSERT_EQUAL_UINT16(1, got.value);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_each_kind_encodes_as_documented);
  RUN_TEST(test_the_longest_line_fits_its_bound);
  RUN_TEST(test_out_of_range_messages_encode_nothing);
  RUN_TEST(test_every_message_round_trips);
  RUN_TEST(test_a_bad_checksum_is_rejected);
  RUN_TEST(test_malformed_lines_are_rejected);
  RUN_TEST(test_a_line_too_long_is_dropped_and_the_next_one_reads);
  RUN_TEST(test_noise_before_a_line_spoils_only_that_line);
  RUN_TEST(test_blank_lines_and_carriage_returns_are_ignored);
  RUN_TEST(test_a_line_split_across_reads_still_decodes);
  return UNITY_END();
}
