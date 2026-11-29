#include "loop_store.h"

#include <Arduino.h>
#include <LittleFS.h>

namespace {

uint8_t buf[Looper::MAX_SAVE_BYTES];

const char* describe(LoadResult r) {
  switch (r) {
    case LoadResult::Ok:        return "ok";
    case LoadResult::Truncated: return "truncated";
    case LoadResult::BadHeader: return "bad header";
    case LoadResult::BadEvent:  return "bad event";
  }
  return "?";
}

}  // namespace

bool LoopStore::load(Looper& looper) {
  File f = LittleFS.open(path_, "r");
  if (!f) return false;
  saved_ = true;  // it exists, so a later Clear must delete it
  size_t len = f.read(buf, sizeof(buf));
  f.close();

  LoadResult r = looper.deserialize(buf, len);
  if (r != LoadResult::Ok) {
    Serial.printf("looper: saved loop rejected (%s)\n", describe(r));
    return false;
  }
  Serial.printf("looper: restored %d event(s), %u ms, %u layer(s)\n", looper.eventCount(),
                (unsigned)looper.lengthMs(), (unsigned)looper.layerCount());
  return true;
}

void LoopStore::save(const Looper& looper) {
  size_t want = looper.serialize(buf, sizeof(buf));
  if (want == 0) {
    if (saved_) LittleFS.remove(path_);  // nothing worth restoring
    saved_ = false;
    return;
  }

  File f = LittleFS.open(path_, "w");
  if (!f) {
    Serial.printf("looper: save failed to open %s\n", path_);
    return;
  }
  size_t wrote = f.write(buf, want);
  f.close();

  if (wrote != want) {
    Serial.printf("looper: save short write (%u/%u)\n", (unsigned)wrote, (unsigned)want);
    LittleFS.remove(path_);  // a truncated file is worse than none
    saved_ = false;
    return;
  }
  saved_ = true;
  Serial.printf("looper: saved %d event(s), %u bytes\n", looper.eventCount(), (unsigned)want);
}
