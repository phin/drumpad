#pragma once
#include <Arduino.h>

enum class LoopState : uint8_t {
  Empty,
  Recording,
  Playing,
  Overdubbing,
  Stopped,
};

struct DrumEvent {
  uint32_t t_ms;
  uint8_t  pad;
  uint8_t  layer;  // 0 = first-pass recording, 1+ = successive overdub passes
};

class Looper {
public:
  static constexpr int MAX_EVENTS = 1024;

  bool begin(int max_seconds, int sample_rate, int channels);

  void onPrimaryPress();    // FS1: Empty→Rec→Play→Overdub→Play→…
  void onPlayStopPress();   // FS2 short: Play↔Stop (no-op when Empty)
  void onClearPress();      // FS2 long: → Empty
  void onUndo();            // FS3 long: drop the newest overdub layer
  void toggleMute();        // FS3 short

  void onDrumHit(uint8_t pad);

  // Advance the playhead. Returns events whose timestamps fell between the
  // previous tick and now_ms (caller retriggers drums for each). Caps at
  // out_capacity; excess events for this tick are dropped (very unlikely
  // unless tick() is starved). Returns 0 while muted — the playhead keeps
  // running so unmuting drops back in on the beat.
  int tick(uint32_t now_ms, DrumEvent* out, int out_capacity);

  // Persistence. The event log is small enough (8 bytes/event) that a typical
  // loop is well under a kilobyte, so a save is a short LittleFS write.
  bool saveTo(const char* path);
  bool loadFrom(const char* path);

  // Set whenever the loop content is finalised (Rec/Overdub → Play, or undo).
  // Returns true once and clears, so the caller can flush outside the state
  // transition rather than blocking audio inside it.
  bool takeDirty();

  LoopState   state() const      { return state_; }
  uint32_t    lengthMs() const   { return loop_length_ms_; }
  uint32_t    positionMs() const { return position_ms_; }
  int         eventCount() const { return event_count_; }
  uint8_t     layerCount() const { return layer_count_; }
  bool        isMuted() const    { return muted_; }
  const char* stateName() const;

private:
  void enterRecording(uint32_t now_ms);
  void enterPlaying(uint32_t now_ms);
  void enterOverdubbing();
  void enterStopped();
  void clear();

  LoopState state_ = LoopState::Empty;
  bool      muted_ = false;
  bool      dirty_ = false;
  // Tracks whether /loop.dat is believed to exist, so an empty save skips a
  // remove() that would otherwise log a VFS error on every state transition.
  // LittleFS.exists() is no help — it opens the path through the same code that
  // emits the message.
  bool      saved_file_ = false;

  int16_t* audio_buf_ = nullptr;
  size_t   audio_capacity_frames_ = 0;
  int      sample_rate_ = 44100;
  int      channels_ = 1;

  DrumEvent events_[MAX_EVENTS];
  int       event_count_ = 0;

  // Layers exist so a single undo can lift the last overdub pass without
  // disturbing the ones under it. layer_count_ is the number of passes
  // committed so far; current_layer_ is the one being written to.
  uint8_t layer_count_   = 0;
  uint8_t current_layer_ = 0;

  uint32_t loop_anchor_ms_ = 0;  // wall-clock anchor for current loop iteration
  uint32_t loop_length_ms_ = 0;  // 0 until first Recording→Playing transition
  uint32_t position_ms_ = 0;     // [0, loop_length_ms_)
};
