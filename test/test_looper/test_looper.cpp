// Loop state machine, playback timing, layers and undo.
#include <unity.h>

#include "looper.h"

void setUp() {}
void tearDown() {}

static Looper L;

struct Hit {
  uint32_t t;
  uint8_t  pad;
};

// Fresh looper with one recorded pass: starts at `start`, lasts `length`.
static void record(uint32_t start, uint32_t length, const Hit* hits, int n) {
  L = Looper();
  L.onPrimaryPress(start);
  for (int i = 0; i < n; ++i) L.onDrumHit(hits[i].pad, start + hits[i].t);
  L.onPrimaryPress(start + length);
}

// Ticks at `now` and returns how many events came out; pads land in `pads`.
static int tickPads(uint32_t now, uint8_t* pads = nullptr, int cap = 16) {
  DrumEvent out[32];
  int n = L.tick(now, out, cap);
  for (int i = 0; pads && i < n; ++i) pads[i] = out[i].pad;
  return n;
}

void test_starts_empty_and_silent() {
  L = Looper();
  TEST_ASSERT_EQUAL_STRING("Empty", L.stateName());
  TEST_ASSERT_EQUAL_INT(0, tickPads(1000));
  TEST_ASSERT_FALSE(L.onDrumHit(0, 1000));
}

void test_primary_walks_rec_play_dub_play() {
  L = Looper();
  L.onPrimaryPress(1000);
  TEST_ASSERT_EQUAL_STRING("Recording", L.stateName());
  L.onPrimaryPress(2000);
  TEST_ASSERT_EQUAL_STRING("Playing", L.stateName());
  L.onPrimaryPress(2500);
  TEST_ASSERT_EQUAL_STRING("Overdubbing", L.stateName());
  L.onPrimaryPress(2600);
  TEST_ASSERT_EQUAL_STRING("Playing", L.stateName());
}

void test_recording_sets_the_length_and_marks_dirty_once() {
  record(10000, 1234, nullptr, 0);
  TEST_ASSERT_EQUAL_UINT32(1234, L.lengthMs());
  TEST_ASSERT_TRUE(L.takeDirty());
  TEST_ASSERT_FALSE(L.takeDirty());
}

void test_a_zero_length_recording_still_gets_a_length() {
  record(10000, 0, nullptr, 0);
  TEST_ASSERT_EQUAL_UINT32(1, L.lengthMs());
}

void test_hits_outside_recording_and_overdub_are_not_logged() {
  Hit h[] = {{100, 0}};
  record(10000, 1000, h, 1);
  TEST_ASSERT_FALSE(L.onDrumHit(1, 11100));  // Playing
  L.onPlayStopPress(11200);
  TEST_ASSERT_FALSE(L.onDrumHit(1, 11300));  // Stopped
  TEST_ASSERT_EQUAL_INT(1, L.eventCount());
}

void test_playback_fires_each_hit_at_its_offset() {
  Hit h[] = {{100, 0}, {250, 1}};
  record(10000, 1000, h, 2);
  uint8_t pads[4];
  TEST_ASSERT_EQUAL_INT(0, tickPads(11000));
  TEST_ASSERT_EQUAL_INT(0, tickPads(11099));
  TEST_ASSERT_EQUAL_INT(1, tickPads(11100, pads));
  TEST_ASSERT_EQUAL_UINT8(0, pads[0]);
  TEST_ASSERT_EQUAL_INT(0, tickPads(11100));  // once per pass, however often we tick
  TEST_ASSERT_EQUAL_INT(1, tickPads(11250, pads));
  TEST_ASSERT_EQUAL_UINT8(1, pads[0]);
  TEST_ASSERT_EQUAL_INT(0, tickPads(11999));
  TEST_ASSERT_EQUAL_INT(1, tickPads(12100, pads));  // next pass
  TEST_ASSERT_EQUAL_UINT8(0, pads[0]);
}

void test_a_hit_on_the_downbeat_plays_at_the_start_and_every_pass() {
  Hit h[] = {{0, 2}};  // struck the same millisecond recording began
  record(10000, 1000, h, 1);
  TEST_ASSERT_EQUAL_UINT32(1000, L.events()[0].t_ms);  // stored as the loop's end
  TEST_ASSERT_EQUAL_INT(1, tickPads(11000));          // first pass starts on it
  TEST_ASSERT_EQUAL_INT(0, tickPads(11500));
  TEST_ASSERT_EQUAL_INT(1, tickPads(12000));          // and every pass after
  TEST_ASSERT_EQUAL_INT(0, tickPads(12001));
  TEST_ASSERT_EQUAL_INT(1, tickPads(13000));
}

void test_wrap_emits_the_tail_before_the_head() {
  Hit h[] = {{100, 0}, {900, 1}};
  record(10000, 1000, h, 2);
  tickPads(11000);
  tickPads(11800);
  uint8_t pads[4];
  TEST_ASSERT_EQUAL_INT(2, tickPads(12150, pads));
  TEST_ASSERT_EQUAL_UINT8(1, pads[0]);  // t=900 from the pass that just ended
  TEST_ASSERT_EQUAL_UINT8(0, pads[1]);  // t=100 from the new one
}

void test_output_capacity_caps_what_one_tick_returns() {
  Hit h[] = {{100, 0}, {100, 1}, {100, 2}, {100, 0}, {100, 1}};
  record(10000, 1000, h, 5);
  tickPads(11000);
  TEST_ASSERT_EQUAL_INT(3, tickPads(11200, nullptr, 3));
}

void test_a_stall_longer_than_a_loop_skips_instead_of_bursting() {
  Hit h[] = {{100, 0}, {500, 1}, {900, 2}};
  record(10000, 1000, h, 3);
  tickPads(11000);
  uint8_t pads[4];
  // 2.15 loops later: only the head of the pass we're now in.
  TEST_ASSERT_EQUAL_INT(1, tickPads(13150, pads));
  TEST_ASSERT_EQUAL_UINT8(0, pads[0]);
  TEST_ASSERT_EQUAL_UINT32(150, L.positionMs());
}

void test_an_overdub_hit_is_not_echoed_straight_back() {
  Hit h[] = {{100, 0}};
  record(10000, 1000, h, 1);
  tickPads(11000);
  L.onPrimaryPress(11200);  // overdub
  tickPads(11300);
  TEST_ASSERT_TRUE(L.onDrumHit(1, 11300));
  TEST_ASSERT_EQUAL_UINT32(300, L.events()[1].t_ms);
  TEST_ASSERT_EQUAL_INT(0, tickPads(11301));
  TEST_ASSERT_EQUAL_INT(0, tickPads(11999));
  uint8_t pads[4];
  int n = tickPads(12300, pads);  // next pass: kick at 100, the new snare at 300
  TEST_ASSERT_EQUAL_INT(2, n);
  TEST_ASSERT_EQUAL_UINT8(1, pads[1]);
}

void test_an_overdub_hit_at_position_zero_lands_on_the_downbeat() {
  record(10000, 1000, nullptr, 0);
  tickPads(11000);
  L.onPrimaryPress(11500);
  tickPads(12000);  // exactly on the wrap: position 0
  TEST_ASSERT_EQUAL_UINT32(0, L.positionMs());
  L.onDrumHit(2, 12000);
  TEST_ASSERT_EQUAL_UINT32(1000, L.events()[0].t_ms);
  TEST_ASSERT_EQUAL_INT(0, tickPads(12500));
  TEST_ASSERT_EQUAL_INT(1, tickPads(13000));
}

void test_leaving_an_overdub_keeps_the_playhead_running() {
  record(10000, 1000, nullptr, 0);
  tickPads(11000);
  tickPads(11400);
  L.onPrimaryPress(11400);  // overdub
  tickPads(11600);
  L.takeDirty();
  L.onPrimaryPress(11600);  // back to playing
  TEST_ASSERT_TRUE(L.takeDirty());
  tickPads(11700);
  TEST_ASSERT_EQUAL_UINT32(700, L.positionMs());  // not restarted from the top
}

void test_stopping_an_overdub_keeps_the_pass() {
  record(10000, 1000, nullptr, 0);
  L.takeDirty();
  L.onPrimaryPress(11200);
  L.onDrumHit(0, 11300);
  L.onPlayStopPress(11400);
  TEST_ASSERT_EQUAL_STRING("Stopped", L.stateName());
  TEST_ASSERT_TRUE(L.takeDirty());
}

void test_stop_then_play_restarts_from_the_top() {
  Hit h[] = {{0, 1}};
  record(10000, 1000, h, 1);
  tickPads(11400);
  L.onPlayStopPress(11400);
  TEST_ASSERT_EQUAL_INT(0, tickPads(11500));  // stopped: silent
  L.onPlayStopPress(20000);
  TEST_ASSERT_EQUAL_INT(1, tickPads(20000));  // downbeat right away
  TEST_ASSERT_EQUAL_UINT32(0, L.positionMs());
}

void test_play_stop_does_nothing_while_empty() {
  L = Looper();
  L.onPlayStopPress(1000);
  TEST_ASSERT_EQUAL_STRING("Empty", L.stateName());
  TEST_ASSERT_FALSE(L.takeDirty());
}

void test_stop_while_recording_keeps_the_take_stopped() {
  L = Looper();
  L.onPrimaryPress(10000);
  L.onDrumHit(1, 10000);  // on the downbeat
  L.onDrumHit(2, 10300);
  L.onPlayStopPress(11000);
  TEST_ASSERT_EQUAL_STRING("Stopped", L.stateName());
  TEST_ASSERT_EQUAL_UINT32(1000, L.lengthMs());
  TEST_ASSERT_TRUE(L.takeDirty());
  TEST_ASSERT_EQUAL_INT(0, tickPads(11500));  // stopped: silent

  uint8_t pads[4];
  L.onPlayStopPress(20000);
  TEST_ASSERT_EQUAL_STRING("Playing", L.stateName());
  TEST_ASSERT_EQUAL_INT(1, tickPads(20000, pads));  // the downbeat hit, right away
  TEST_ASSERT_EQUAL_UINT8(1, pads[0]);
  TEST_ASSERT_EQUAL_INT(1, tickPads(20300, pads));
  TEST_ASSERT_EQUAL_UINT8(2, pads[0]);
}

void test_stop_on_the_first_millisecond_of_a_take_still_gives_a_length() {
  L = Looper();
  L.onPrimaryPress(5000);
  L.onPlayStopPress(5000);
  TEST_ASSERT_EQUAL_STRING("Stopped", L.stateName());
  TEST_ASSERT_EQUAL_UINT32(1, L.lengthMs());
}

void test_mute_keeps_time_and_unmute_lands_on_the_beat() {
  Hit h[] = {{100, 0}};
  record(10000, 1000, h, 1);
  tickPads(11000);
  L.toggleMute();
  TEST_ASSERT_EQUAL_INT(0, tickPads(11100));
  TEST_ASSERT_EQUAL_INT(0, tickPads(12050));  // wrapped while muted
  TEST_ASSERT_EQUAL_UINT32(50, L.positionMs());
  L.toggleMute();
  TEST_ASSERT_EQUAL_INT(1, tickPads(12100));  // same beat, same place
}

void test_undo_refuses_to_drop_the_first_pass() {
  Hit h[] = {{100, 0}};
  record(10000, 1000, h, 1);
  TEST_ASSERT_EQUAL_INT(-1, L.onUndo());
  TEST_ASSERT_EQUAL_INT(1, L.eventCount());
  L = Looper();
  TEST_ASSERT_EQUAL_INT(-1, L.onUndo());  // nor anything when empty
}

void test_undo_lifts_overdub_passes_newest_first() {
  Hit h[] = {{100, 0}, {200, 0}};
  record(10000, 1000, h, 2);
  tickPads(11000);
  L.onPrimaryPress(11100);  // layer 1
  tickPads(11300);
  L.onDrumHit(1, 11300);
  L.onPrimaryPress(11400);
  L.onPrimaryPress(11500);  // layer 2
  tickPads(11600);
  L.onDrumHit(2, 11600);
  tickPads(11700);
  L.onDrumHit(2, 11700);
  L.onPrimaryPress(11800);
  TEST_ASSERT_EQUAL_UINT8(3, L.layerCount());

  L.takeDirty();
  TEST_ASSERT_EQUAL_INT(2, L.onUndo());
  TEST_ASSERT_TRUE(L.takeDirty());
  TEST_ASSERT_EQUAL_INT(1, L.onUndo());
  TEST_ASSERT_EQUAL_INT(-1, L.onUndo());
  TEST_ASSERT_EQUAL_INT(2, L.eventCount());
}

void test_undo_mid_overdub_opens_a_fresh_pass() {
  record(10000, 1000, nullptr, 0);
  tickPads(11000);
  L.onPrimaryPress(11100);
  tickPads(11200);
  L.onDrumHit(1, 11200);
  TEST_ASSERT_EQUAL_INT(1, L.onUndo());
  TEST_ASSERT_EQUAL_STRING("Overdubbing", L.stateName());
  tickPads(11300);
  L.onDrumHit(2, 11300);
  TEST_ASSERT_EQUAL_UINT8(1, L.events()[0].layer);  // the fresh pass is undoable too
  TEST_ASSERT_EQUAL_INT(1, L.onUndo());
}

void test_clear_empties_everything_and_marks_dirty() {
  Hit h[] = {{100, 0}};
  record(10000, 1000, h, 1);
  L.takeDirty();
  L.onClearPress();
  TEST_ASSERT_EQUAL_STRING("Empty", L.stateName());
  TEST_ASSERT_EQUAL_UINT32(0, L.lengthMs());
  TEST_ASSERT_EQUAL_INT(0, L.eventCount());
  TEST_ASSERT_TRUE(L.takeDirty());  // so the saved file gets deleted
  TEST_ASSERT_EQUAL_INT(0, tickPads(12000));
}

void test_layer_count_saturates_instead_of_wrapping() {
  record(10000, 1000, nullptr, 0);
  uint32_t t = 11000;
  for (int i = 0; i < 300; ++i) {
    L.onPrimaryPress(t++);
    L.onPrimaryPress(t++);
  }
  TEST_ASSERT_EQUAL_UINT8(255, L.layerCount());
  L.onPrimaryPress(t);
  tickPads(t + 10);
  L.onDrumHit(0, t + 10);
  TEST_ASSERT_EQUAL_UINT8(254, L.events()[0].layer);  // never aliased back onto layer 0
}

void test_the_event_log_stops_at_its_cap() {
  L = Looper();
  L.onPrimaryPress(0);
  for (int i = 0; i < Looper::MAX_EVENTS; ++i) TEST_ASSERT_TRUE(L.onDrumHit(0, 1 + i));
  TEST_ASSERT_FALSE(L.onDrumHit(0, 5000));
  TEST_ASSERT_EQUAL_INT(Looper::MAX_EVENTS, L.eventCount());
}

void test_hits_replay_at_the_velocity_they_were_played() {
  L = Looper();
  L.onPrimaryPress(1000);
  L.onDrumHit(0, 1100, 30);
  L.onDrumHit(1, 1200, 220);
  L.onDrumHit(2, 1300);  // no pressure sensing
  L.onPrimaryPress(2000);
  DrumEvent out[8];
  L.tick(2000, out, 8);
  TEST_ASSERT_EQUAL_INT(3, L.tick(2400, out, 8));
  TEST_ASSERT_EQUAL_UINT8(30, out[0].velocity);
  TEST_ASSERT_EQUAL_UINT8(220, out[1].velocity);
  TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, out[2].velocity);
}

void test_an_overdub_hit_keeps_its_velocity() {
  const Hit hits[] = {{100, 0}};
  record(1000, 1000, hits, 1);
  DrumEvent out[8];
  L.tick(2000, out, 8);
  L.onPrimaryPress(2200);  // overdub
  L.tick(2300, out, 8);
  L.onDrumHit(2, 2300, 77);
  TEST_ASSERT_EQUAL_INT(2, L.tick(3300, out, 8));  // next pass: the first hit, then the overdub
  TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, out[0].velocity);
  TEST_ASSERT_EQUAL_UINT8(2, out[1].pad);
  TEST_ASSERT_EQUAL_UINT8(77, out[1].velocity);
}

void test_a_zero_velocity_is_stored_as_full() {
  L = Looper();
  L.onPrimaryPress(1000);
  L.onDrumHit(0, 1100, 0);
  TEST_ASSERT_EQUAL_UINT8(FULL_VELOCITY, L.events()[0].velocity);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starts_empty_and_silent);
  RUN_TEST(test_primary_walks_rec_play_dub_play);
  RUN_TEST(test_recording_sets_the_length_and_marks_dirty_once);
  RUN_TEST(test_a_zero_length_recording_still_gets_a_length);
  RUN_TEST(test_hits_outside_recording_and_overdub_are_not_logged);
  RUN_TEST(test_playback_fires_each_hit_at_its_offset);
  RUN_TEST(test_a_hit_on_the_downbeat_plays_at_the_start_and_every_pass);
  RUN_TEST(test_wrap_emits_the_tail_before_the_head);
  RUN_TEST(test_output_capacity_caps_what_one_tick_returns);
  RUN_TEST(test_a_stall_longer_than_a_loop_skips_instead_of_bursting);
  RUN_TEST(test_an_overdub_hit_is_not_echoed_straight_back);
  RUN_TEST(test_an_overdub_hit_at_position_zero_lands_on_the_downbeat);
  RUN_TEST(test_leaving_an_overdub_keeps_the_playhead_running);
  RUN_TEST(test_stopping_an_overdub_keeps_the_pass);
  RUN_TEST(test_stop_then_play_restarts_from_the_top);
  RUN_TEST(test_play_stop_does_nothing_while_empty);
  RUN_TEST(test_stop_while_recording_keeps_the_take_stopped);
  RUN_TEST(test_stop_on_the_first_millisecond_of_a_take_still_gives_a_length);
  RUN_TEST(test_mute_keeps_time_and_unmute_lands_on_the_beat);
  RUN_TEST(test_undo_refuses_to_drop_the_first_pass);
  RUN_TEST(test_undo_lifts_overdub_passes_newest_first);
  RUN_TEST(test_undo_mid_overdub_opens_a_fresh_pass);
  RUN_TEST(test_clear_empties_everything_and_marks_dirty);
  RUN_TEST(test_layer_count_saturates_instead_of_wrapping);
  RUN_TEST(test_the_event_log_stops_at_its_cap);
  RUN_TEST(test_hits_replay_at_the_velocity_they_were_played);
  RUN_TEST(test_an_overdub_hit_keeps_its_velocity);
  RUN_TEST(test_a_zero_velocity_is_stored_as_full);
  return UNITY_END();
}
