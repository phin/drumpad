#include "looper.h"

#include <LittleFS.h>
#include <esp_heap_caps.h>

namespace {

// Bump the magic whenever DrumEvent's layout changes — events are written as
// raw structs, so an old file must be rejected rather than misread.
constexpr uint32_t LOOP_MAGIC = 0x314C5044;  // "DPL1"

struct LoopHeader {
  uint32_t magic;
  uint32_t length_ms;
  uint16_t event_count;
  uint8_t  layer_count;
  uint8_t  reserved;
};

}  // namespace

bool Looper::begin(int max_seconds, int sample_rate, int channels) {
  sample_rate_ = sample_rate;
  channels_ = channels;
  audio_capacity_frames_ = (size_t)max_seconds * sample_rate;
  size_t bytes = audio_capacity_frames_ * channels * sizeof(int16_t);

  audio_buf_ = (int16_t*)heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  if (!audio_buf_) {
    Serial.printf("looper: PSRAM alloc failed (%u bytes)\n", (unsigned)bytes);
    return false;
  }
  Serial.printf("looper: %d s buffer, %u bytes in PSRAM\n", max_seconds, (unsigned)bytes);
  return true;
}

const char* Looper::stateName() const {
  switch (state_) {
    case LoopState::Empty:        return "Empty";
    case LoopState::Recording:    return "Recording";
    case LoopState::Playing:      return "Playing";
    case LoopState::Overdubbing:  return "Overdubbing";
    case LoopState::Stopped:      return "Stopped";
  }
  return "?";
}

void Looper::onPrimaryPress() {
  uint32_t now = millis();
  switch (state_) {
    case LoopState::Empty:        enterRecording(now); break;
    case LoopState::Recording:    enterPlaying(now); break;
    case LoopState::Playing:      enterOverdubbing(); break;
    case LoopState::Overdubbing:  enterPlaying(now); break;
    case LoopState::Stopped:      enterPlaying(now); break;
  }
  Serial.printf("looper: %s\n", stateName());
}

void Looper::onPlayStopPress() {
  uint32_t now = millis();
  switch (state_) {
    case LoopState::Empty:
    case LoopState::Recording:
      // Nothing meaningful to play yet.
      return;
    case LoopState::Playing:
    case LoopState::Overdubbing:
      enterStopped();
      break;
    case LoopState::Stopped:
      enterPlaying(now);
      break;
  }
  Serial.printf("looper: %s\n", stateName());
}

void Looper::onClearPress() {
  clear();
  Serial.printf("looper: %s\n", stateName());
}

void Looper::toggleMute() {
  muted_ = !muted_;
  Serial.printf("looper: %s\n", muted_ ? "muted" : "unmuted");
}

void Looper::onUndo() {
  // Undo lifts overdubs only. Dropping the base pass would leave a loop of the
  // right length with nothing in it, which is just a worse Clear — so that is
  // what Clear is for.
  if (layer_count_ <= 1) {
    Serial.println("looper: nothing to undo");
    return;
  }

  uint8_t top = layer_count_ - 1;
  int kept = 0;
  for (int i = 0; i < event_count_; ++i) {
    if (events_[i].layer != top) events_[kept++] = events_[i];
  }
  int dropped = event_count_ - kept;
  event_count_ = kept;
  layer_count_ = top;

  // Undoing mid-overdub discards the pass in progress and opens a fresh one,
  // so the foot can stay down and keep playing.
  if (state_ == LoopState::Overdubbing) current_layer_ = layer_count_++;

  dirty_ = true;
  Serial.printf("looper: undo dropped %d event(s), %u layer(s) left\n",
                dropped, (unsigned)layer_count_);
}

bool Looper::takeDirty() {
  bool d = dirty_;
  dirty_ = false;
  return d;
}

bool Looper::saveTo(const char* path) {
  if (loop_length_ms_ == 0 || event_count_ == 0) {
    if (saved_file_) {
      LittleFS.remove(path);  // nothing worth restoring
      saved_file_ = false;
    }
    return false;
  }

  File f = LittleFS.open(path, "w");
  if (!f) {
    Serial.printf("looper: save failed to open %s\n", path);
    return false;
  }

  LoopHeader h{LOOP_MAGIC, loop_length_ms_, (uint16_t)event_count_,
               layer_count_, 0};
  size_t want  = sizeof(h) + (size_t)event_count_ * sizeof(DrumEvent);
  size_t wrote = f.write((const uint8_t*)&h, sizeof(h));
  wrote += f.write((const uint8_t*)events_, (size_t)event_count_ * sizeof(DrumEvent));
  f.close();

  if (wrote != want) {
    Serial.printf("looper: save short write (%u/%u)\n", (unsigned)wrote, (unsigned)want);
    LittleFS.remove(path);  // a truncated file is worse than none
    saved_file_ = false;
    return false;
  }
  saved_file_ = true;
  Serial.printf("looper: saved %d event(s), %u bytes\n", event_count_, (unsigned)want);
  return true;
}

bool Looper::loadFrom(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return false;

  LoopHeader h;
  if (f.read((uint8_t*)&h, sizeof(h)) != sizeof(h) || h.magic != LOOP_MAGIC ||
      h.length_ms == 0 || h.event_count == 0 || h.event_count > MAX_EVENTS) {
    f.close();
    Serial.println("looper: saved loop rejected (bad header)");
    return false;
  }

  size_t bytes = (size_t)h.event_count * sizeof(DrumEvent);
  if (f.read((uint8_t*)events_, bytes) != bytes) {
    f.close();
    Serial.println("looper: saved loop rejected (truncated)");
    return false;
  }
  f.close();

  event_count_    = h.event_count;
  layer_count_    = h.layer_count ? h.layer_count : 1;
  current_layer_  = layer_count_ - 1;
  loop_length_ms_ = h.length_ms;
  position_ms_    = 0;
  loop_anchor_ms_ = millis();
  muted_          = false;
  dirty_          = false;
  saved_file_     = true;  // it just came off flash, so a later Clear must delete it
  // Come up Stopped rather than Playing — a pedal that starts blasting the
  // moment it gets power is not what anyone wants.
  state_ = LoopState::Stopped;

  Serial.printf("looper: restored %d event(s), %u ms, %u layer(s)\n",
                event_count_, (unsigned)loop_length_ms_, (unsigned)layer_count_);
  return true;
}

void Looper::onDrumHit(uint8_t pad) {
  if (state_ != LoopState::Recording && state_ != LoopState::Overdubbing) return;
  if (event_count_ >= MAX_EVENTS) return;

  uint32_t now = millis();
  uint32_t t;
  if (state_ == LoopState::Recording) {
    // First-pass recording: timestamp is offset from loop start.
    t = now - loop_anchor_ms_;
  } else {
    // Overdubbing on an already-defined loop: snap to current playhead.
    t = position_ms_;
  }
  events_[event_count_++] = DrumEvent{t, pad, current_layer_};
}

void Looper::enterRecording(uint32_t now_ms) {
  state_ = LoopState::Recording;
  loop_anchor_ms_ = now_ms;
  loop_length_ms_ = 0;
  position_ms_ = 0;
  event_count_ = 0;
  layer_count_ = 1;
  current_layer_ = 0;
}

void Looper::enterPlaying(uint32_t now_ms) {
  if (state_ == LoopState::Recording) {
    // Lock loop length on Rec→Play.
    loop_length_ms_ = now_ms - loop_anchor_ms_;
    if (loop_length_ms_ == 0) loop_length_ms_ = 1;  // avoid div-by-zero
  }
  // Content is settled coming out of a recording pass — worth persisting.
  if (state_ == LoopState::Recording || state_ == LoopState::Overdubbing) {
    dirty_ = true;
  }
  state_ = LoopState::Playing;
  loop_anchor_ms_ = now_ms;     // restart loop iteration at "now"
  position_ms_ = 0;
}

void Looper::enterOverdubbing() {
  state_ = LoopState::Overdubbing;
  // Saturate rather than wrap: at 255 layers undo stops being able to tell
  // passes apart, and silently aliasing onto layer 0 would make it destructive.
  if (layer_count_ < 255) current_layer_ = layer_count_++;
}

void Looper::enterStopped() {
  state_ = LoopState::Stopped;
}

void Looper::clear() {
  state_ = LoopState::Empty;
  muted_ = false;
  // Dirty on purpose: the flush sees an empty loop and deletes the saved file,
  // so Clear also clears what comes back after a power cycle.
  dirty_ = true;
  loop_length_ms_ = 0;
  position_ms_ = 0;
  loop_anchor_ms_ = 0;
  event_count_ = 0;
  layer_count_ = 0;
  current_layer_ = 0;
}

int Looper::tick(uint32_t now_ms, DrumEvent* out, int out_capacity) {
  if (loop_length_ms_ == 0) return 0;
  if (state_ != LoopState::Playing && state_ != LoopState::Overdubbing) return 0;

  uint32_t prev = position_ms_;
  uint32_t elapsed = now_ms - loop_anchor_ms_;
  uint32_t pos = elapsed % loop_length_ms_;
  bool wrapped = elapsed >= loop_length_ms_ && pos < prev;

  int written = 0;

  auto emit_in_window = [&](uint32_t lo, uint32_t hi) {
    // Emit events with t_ms in (lo, hi] in chronological order.
    // The event log isn't guaranteed sorted (overdub appends mid-loop), so
    // scan once per window — N is small (≤1024).
    for (int i = 0; i < event_count_ && written < out_capacity; ++i) {
      uint32_t t = events_[i].t_ms;
      if (t > lo && t <= hi) out[written++] = events_[i];
    }
  };

  // Muted still advances the playhead and re-anchors on wrap, so unmuting
  // lands back on the beat instead of restarting the bar.
  if (wrapped) {
    if (!muted_) {
      emit_in_window(prev, loop_length_ms_);
      emit_in_window(0, pos);
    }
    loop_anchor_ms_ = now_ms - pos;   // re-anchor so next iter is clean
  } else if (!muted_) {
    emit_in_window(prev, pos);
  }

  position_ms_ = pos;
  return written;
}
