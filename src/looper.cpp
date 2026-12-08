#include "looper.h"

namespace {

// Bump the magic whenever the on-flash format changes, so an old file is
// rejected rather than misread.
constexpr uint32_t LOOP_MAGIC = 0x314C5044;  // "DPL1"

void put32(uint8_t* p, uint32_t v) {
  p[0] = v & 0xFF;
  p[1] = (v >> 8) & 0xFF;
  p[2] = (v >> 16) & 0xFF;
  p[3] = (v >> 24) & 0xFF;
}

uint32_t get32(const uint8_t* p) {
  return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

}  // namespace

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

void Looper::onPrimaryPress(uint32_t now_ms) {
  switch (state_) {
    case LoopState::Empty:        enterRecording(now_ms); break;
    case LoopState::Recording:    finishRecording(now_ms); break;
    case LoopState::Playing:      enterOverdubbing(); break;
    case LoopState::Overdubbing:
      // Leaving an overdub keeps the groove going; only the pass is finished.
      state_ = LoopState::Playing;
      dirty_ = true;
      break;
    case LoopState::Stopped:      restartPlaying(now_ms); break;
  }
}

void Looper::onPlayStopPress(uint32_t now_ms) {
  switch (state_) {
    case LoopState::Empty:
      return;  // nothing to play yet
    case LoopState::Recording:
      // Stop during the first take ends it here and keeps it. Ignoring the
      // press would leave a stomp that does nothing, which just gets stomped
      // again.
      closeTake(now_ms);
      state_ = LoopState::Stopped;
      return;
    case LoopState::Overdubbing:
      dirty_ = true;  // stopping ends the pass, so it's worth keeping
      state_ = LoopState::Stopped;
      return;
    case LoopState::Playing:
      state_ = LoopState::Stopped;
      return;
    case LoopState::Stopped:
      restartPlaying(now_ms);
      return;
  }
}

void Looper::onClearPress() { clear(); }

void Looper::toggleMute() { muted_ = !muted_; }

int Looper::onUndo() {
  // Undo lifts overdubs only. Dropping the base pass would leave a loop of the
  // right length with nothing in it, which is just a worse Clear.
  if (layer_count_ <= 1) return -1;

  uint8_t top  = layer_count_ - 1;
  int     kept = 0;
  for (int i = 0; i < event_count_; ++i) {
    if (events_[i].layer != top) events_[kept++] = events_[i];
  }
  int dropped  = event_count_ - kept;
  event_count_ = kept;
  layer_count_ = top;

  // Undoing mid-overdub discards the pass in progress and opens a fresh one,
  // so the foot can stay down and keep playing.
  if (state_ == LoopState::Overdubbing) current_layer_ = layer_count_++;

  dirty_ = true;
  return dropped;
}

bool Looper::takeDirty() {
  bool d = dirty_;
  dirty_ = false;
  return d;
}

bool Looper::onDrumHit(uint8_t pad, uint32_t now_ms, uint8_t velocity) {
  if (state_ != LoopState::Recording && state_ != LoopState::Overdubbing) return false;
  if (event_count_ >= MAX_EVENTS) return false;

  uint32_t t;
  if (state_ == LoopState::Recording) {
    // The length isn't known yet; a 0 here becomes the downbeat when it is.
    t = now_ms - loop_anchor_ms_;
  } else {
    // Overdubbing: the playhead has already passed this point, so the hit is
    // replayed from the next pass on rather than echoed straight back.
    t = position_ms_ == 0 ? loop_length_ms_ : position_ms_;
  }
  events_[event_count_++] = DrumEvent{t, pad, current_layer_, velocity ? velocity : FULL_VELOCITY};
  return true;
}

void Looper::enterRecording(uint32_t now_ms) {
  state_          = LoopState::Recording;
  loop_anchor_ms_ = now_ms;
  loop_length_ms_ = 0;
  position_ms_    = 0;
  event_count_    = 0;
  layer_count_    = 1;
  current_layer_  = 0;
  downbeat_due_   = false;
}

void Looper::closeTake(uint32_t now_ms) {
  loop_length_ms_ = now_ms - loop_anchor_ms_;
  if (loop_length_ms_ == 0) loop_length_ms_ = 1;  // a loop needs a length
  for (int i = 0; i < event_count_; ++i) {
    if (events_[i].t_ms == 0) events_[i].t_ms = loop_length_ms_;
  }
  dirty_ = true;
}

void Looper::finishRecording(uint32_t now_ms) {
  closeTake(now_ms);
  restartPlaying(now_ms);
}

void Looper::restartPlaying(uint32_t now_ms) {
  state_          = LoopState::Playing;
  loop_anchor_ms_ = now_ms;
  position_ms_    = 0;
  downbeat_due_   = true;
}

void Looper::enterOverdubbing() {
  state_ = LoopState::Overdubbing;
  // Saturate rather than wrap: at 255 layers undo stops being able to tell
  // passes apart, and silently aliasing onto layer 0 would make it destructive.
  if (layer_count_ < 255) current_layer_ = layer_count_++;
}

void Looper::clear() {
  state_ = LoopState::Empty;
  muted_ = false;
  // Dirty on purpose: the flush sees an empty loop and deletes the saved file,
  // so Clear also clears what comes back after a power cycle.
  dirty_          = true;
  loop_length_ms_ = 0;
  position_ms_    = 0;
  loop_anchor_ms_ = 0;
  event_count_    = 0;
  layer_count_    = 0;
  current_layer_  = 0;
  downbeat_due_   = false;
}

int Looper::emitWindow(uint32_t lo, uint32_t hi, DrumEvent* out, int written, int cap) const {
  // The log isn't sorted (overdubs append mid-loop), so scan it; N ≤ 1024.
  for (int i = 0; i < event_count_ && written < cap; ++i) {
    uint32_t t = events_[i].t_ms;
    if (t > lo && t <= hi) out[written++] = events_[i];
  }
  return written;
}

int Looper::tick(uint32_t now_ms, DrumEvent* out, int out_capacity) {
  if (loop_length_ms_ == 0) return 0;
  if (state_ != LoopState::Playing && state_ != LoopState::Overdubbing) return 0;

  const uint32_t len     = loop_length_ms_;
  const uint32_t prev    = position_ms_;
  const uint32_t elapsed = now_ms - loop_anchor_ms_;
  int            written = 0;

  if (downbeat_due_) {
    downbeat_due_ = false;
    if (!muted_) written = emitWindow(len - 1, len, out, written, out_capacity);
  }

  uint32_t pos;
  if (elapsed >= len) {
    // Crossed the end of the pass since the last re-anchor.
    pos = elapsed % len;
    if (!muted_) {
      if (elapsed < 2 * len) written = emitWindow(prev, len, out, written, out_capacity);
      written = emitWindow(0, pos, out, written, out_capacity);
    }
    loop_anchor_ms_ = now_ms - pos;
  } else {
    pos = elapsed;
    if (!muted_) written = emitWindow(prev, pos, out, written, out_capacity);
  }

  position_ms_ = pos;
  return written;
}

size_t Looper::serialize(uint8_t* buf, size_t cap) const {
  if (loop_length_ms_ == 0 || event_count_ == 0) return 0;
  size_t need = HEADER_BYTES + (size_t)event_count_ * EVENT_BYTES;
  if (cap < need) return 0;

  put32(buf, LOOP_MAGIC);
  put32(buf + 4, loop_length_ms_);
  buf[8]  = event_count_ & 0xFF;
  buf[9]  = (event_count_ >> 8) & 0xFF;
  buf[10] = layer_count_;
  buf[11] = 0;
  uint8_t* p = buf + HEADER_BYTES;
  for (int i = 0; i < event_count_; ++i, p += EVENT_BYTES) {
    put32(p, events_[i].t_ms);
    p[4] = events_[i].pad;
    p[5] = events_[i].layer;
    p[6] = events_[i].velocity;
    p[7] = 0;
  }
  return need;
}

LoadResult Looper::deserialize(const uint8_t* buf, size_t len) {
  if (len < HEADER_BYTES) return LoadResult::Truncated;
  uint32_t length = get32(buf + 4);
  int      count  = buf[8] | buf[9] << 8;
  uint8_t  layers = buf[10] ? buf[10] : 1;
  if (get32(buf) != LOOP_MAGIC || length == 0 || count == 0 || count > MAX_EVENTS) {
    return LoadResult::BadHeader;
  }
  if (len < HEADER_BYTES + (size_t)count * EVENT_BYTES) return LoadResult::Truncated;

  // Validate everything before touching state, so a bad file changes nothing.
  const uint8_t* events = buf + HEADER_BYTES;
  for (int i = 0; i < count; ++i) {
    const uint8_t* p = events + i * EVENT_BYTES;
    if (get32(p) > length || p[5] >= layers) return LoadResult::BadEvent;
  }

  for (int i = 0; i < count; ++i) {
    const uint8_t* p = events + i * EVENT_BYTES;
    uint32_t t = get32(p);
    // Older firmware stored the downbeat as 0, and no velocity.
    events_[i] = DrumEvent{t == 0 ? length : t, p[4], p[5], p[6] ? p[6] : FULL_VELOCITY};
  }
  event_count_    = count;
  layer_count_    = layers;
  current_layer_  = layers - 1;
  loop_length_ms_ = length;
  loop_anchor_ms_ = 0;
  position_ms_    = 0;
  downbeat_due_   = false;
  muted_          = false;
  dirty_          = false;
  state_          = LoopState::Stopped;
  return LoadResult::Ok;
}
