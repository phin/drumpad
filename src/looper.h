#pragma once
#include <stddef.h>
#include <stdint.h>

#include "velocity.h"

enum class LoopState : uint8_t {
  Empty,
  Recording,
  Playing,
  Overdubbing,
  Stopped,
};

struct DrumEvent {
  // Offset from the top of the loop, in (0, length]. The downbeat is stored as
  // `length` rather than 0, so it falls inside the (previous, now] window that
  // closes each pass instead of slipping between two windows.
  uint32_t t_ms;
  uint8_t  pad;
  uint8_t  layer;     // 0 = first-pass recording, 1+ = successive overdub passes
  uint8_t  velocity;  // 1..255, as hit; replayed at the same level
};

enum class LoadResult : uint8_t {
  Ok,
  Truncated,   // shorter than its header claims, or not even a header
  BadHeader,   // wrong magic, zero length, or an impossible event count
  BadEvent,    // an event outside the loop or on a layer that doesn't exist
};

// Event-log looper. Pure logic: time comes in as arguments and persistence
// goes through a byte buffer, so it runs unchanged in native unit tests.
class Looper {
public:
  static constexpr int    MAX_EVENTS     = 1024;
  static constexpr size_t HEADER_BYTES   = 12;
  static constexpr size_t EVENT_BYTES    = 8;
  static constexpr size_t MAX_SAVE_BYTES = HEADER_BYTES + MAX_EVENTS * EVENT_BYTES;

  void onPrimaryPress(uint32_t now_ms);   // FS1: Empty→Rec→Play→Overdub→Play→…
  void onPlayStopPress(uint32_t now_ms);  // FS2 short: Play↔Stop (no-op when Empty)
  void onClearPress();                    // FS2 long: → Empty
  int  onUndo();                          // FS1 long: events dropped, or -1 if no overdub to undo
  void toggleMute();                      // no control bound yet

  // Returns true if the hit went into the loop.
  bool onDrumHit(uint8_t pad, uint32_t now_ms, uint8_t velocity = FULL_VELOCITY);

  // Advance the playhead. Writes events that came due since the previous tick
  // to `out` in time order, up to out_capacity (excess is dropped). Writes
  // nothing while muted — the playhead keeps running so unmuting drops back in
  // on the beat. A stall longer than a whole loop skips what it missed rather
  // than bursting it out.
  int tick(uint32_t now_ms, DrumEvent* out, int out_capacity);

  // On-flash format, little-endian:
  //   header  magic u32 · length_ms u32 · event_count u16 · layer_count u8 · 0 u8
  //   event   t_ms u32 · pad u8 · layer u8 · velocity u8 · 0 u8
  // Files from before velocity have 0 where the velocity goes, which loads as
  // full; older firmware ignores the byte, so the magic stays DPL1.
  // serialize() returns 0 when there's nothing worth keeping or `cap` is too
  // small. deserialize() leaves the looper untouched unless it returns Ok, and
  // comes up Stopped — a pedal that starts playing on power-up is not wanted.
  size_t     serialize(uint8_t* buf, size_t cap) const;
  LoadResult deserialize(const uint8_t* buf, size_t len);

  // Set whenever loop content is finalised. Returns true once and clears, so
  // the caller can flush outside the state transition.
  bool takeDirty();

  LoopState        state() const      { return state_; }
  uint32_t         lengthMs() const   { return loop_length_ms_; }
  uint32_t         positionMs() const { return position_ms_; }
  int              eventCount() const { return event_count_; }
  const DrumEvent* events() const     { return events_; }
  uint8_t          layerCount() const { return layer_count_; }
  bool             isMuted() const    { return muted_; }
  const char*      stateName() const;

private:
  void enterRecording(uint32_t now_ms);
  void closeTake(uint32_t now_ms);  // sets the length; state is the caller's
  void finishRecording(uint32_t now_ms);
  void restartPlaying(uint32_t now_ms);
  void enterOverdubbing();
  void clear();
  int  emitWindow(uint32_t lo, uint32_t hi, DrumEvent* out, int written, int cap) const;

  LoopState state_ = LoopState::Empty;
  bool      muted_ = false;
  bool      dirty_ = false;

  DrumEvent events_[MAX_EVENTS];
  int       event_count_ = 0;

  // Layers exist so a single undo can lift the last overdub pass without
  // disturbing the ones under it. layer_count_ is the number of passes
  // committed so far; current_layer_ is the one being written to.
  uint8_t layer_count_   = 0;
  uint8_t current_layer_ = 0;

  uint32_t loop_anchor_ms_ = 0;      // wall-clock time of the current pass's top
  uint32_t loop_length_ms_ = 0;      // 0 until the first Rec→Play
  uint32_t position_ms_    = 0;      // playhead at the last tick, [0, length)
  bool     downbeat_due_   = false;  // a restart owes the downbeat on the next tick
};
