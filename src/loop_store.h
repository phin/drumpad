#pragma once
#include "looper.h"

// Keeps the loop on LittleFS across power cycles. The format lives in
// Looper::serialize(); this only moves bytes between it and the file.
class LoopStore {
public:
  explicit LoopStore(const char* path) : path_(path) {}

  // Restores a saved loop into `looper` (it comes back Stopped). Returns false
  // when there's no file or it was rejected; either way the looper is unchanged.
  bool load(Looper& looper);

  // Writes the loop, or deletes the file when the loop is empty.
  void save(const Looper& looper);

private:
  const char* path_;
  // Tracks whether the file is believed to exist, so an empty save skips a
  // remove() that would otherwise log a VFS error on every state transition.
  // LittleFS.exists() is no help — it opens the path through the same code that
  // emits the message.
  bool saved_ = false;
};
