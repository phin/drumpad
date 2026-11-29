#include "samples.h"

#include <LittleFS.h>
#include <string.h>

namespace {

struct Bank {
  char paths[samples::MAX_PER_PAD][samples::MAX_PATH];
  char names[samples::MAX_PER_PAD][samples::MAX_NAME];
  int  count = 0;
  int  index = 0;
};

Bank banks[samples::MAX_PADS];
int  pad_count = 0;

// "/snare/clean-drum-snare.wav" -> "clean-drum-snare"
void toBasename(const char* path, char* out, size_t out_len) {
  const char* slash = strrchr(path, '/');
  const char* start = slash ? slash + 1 : path;
  const char* dot   = strrchr(start, '.');
  size_t      n     = dot ? (size_t)(dot - start) : strlen(start);
  if (n >= out_len) n = out_len - 1;
  memcpy(out, start, n);
  out[n] = '\0';
}

bool isWav(const char* name) {
  size_t n = strlen(name);
  return n > 4 && strcasecmp(name + n - 4, ".wav") == 0;
}

bool addEntry(Bank& b, const char* path) {
  if (b.count >= samples::MAX_PER_PAD) return false;
  if (strlen(path) >= samples::MAX_PATH) return false;
  strcpy(b.paths[b.count], path);
  toBasename(path, b.names[b.count], samples::MAX_NAME);
  b.count++;
  return true;
}

void scanDir(Bank& b, const char* pad_name) {
  char dir_path[samples::MAX_PATH];
  snprintf(dir_path, sizeof(dir_path), "/%s", pad_name);

  File dir = LittleFS.open(dir_path);
  if (!dir || !dir.isDirectory()) return;

  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
    if (f.isDirectory() || !isWav(f.name())) continue;

    // File::name() is a full path on ESP32 core 2.x but a bare filename on
    // 3.x, so normalise rather than assuming either.
    char full[samples::MAX_PATH];
    if (f.name()[0] == '/') snprintf(full, sizeof(full), "%s", f.name());
    else snprintf(full, sizeof(full), "%s/%s", dir_path, f.name());

    if (!addEntry(b, full)) break;  // bank full
  }
}

}  // namespace

void samples::begin(const char* const* pad_names, int count) {
  pad_count = count < MAX_PADS ? count : MAX_PADS;

  for (int i = 0; i < pad_count; ++i) {
    Bank& b = banks[i];
    b.count = 0;
    b.index = 0;

    char builtin[MAX_PATH];
    snprintf(builtin, sizeof(builtin), "/%s.wav", pad_names[i]);
    if (LittleFS.exists(builtin)) addEntry(b, builtin);

    scanDir(b, pad_names[i]);

    Serial.printf("samples: %-6s %d option(s)\n", pad_names[i], b.count);
    if (b.count == 0) Serial.printf("samples: WARNING %s has no sample\n", pad_names[i]);
  }
}

File samples::open(int pad) {
  if (pad < 0 || pad >= pad_count) return File();
  Bank& b = banks[pad];
  if (b.count == 0) return File();
  return LittleFS.open(b.paths[b.index], "r");
}

const char* samples::name(int pad) {
  if (pad < 0 || pad >= pad_count) return "";
  Bank& b = banks[pad];
  return b.count ? b.names[b.index] : "";
}

int samples::index(int pad) {
  if (pad < 0 || pad >= pad_count) return 0;
  return banks[pad].index;
}

int samples::count(int pad) {
  if (pad < 0 || pad >= pad_count) return 0;
  return banks[pad].count;
}

bool samples::cycle(int pad) {
  if (pad < 0 || pad >= pad_count) return false;
  Bank& b = banks[pad];
  if (b.count <= 1) return false;
  b.index = (b.index + 1) % b.count;
  Serial.printf("samples: pad %d -> %s (%d/%d)\n", pad, b.names[b.index],
                b.index + 1, b.count);
  return true;
}
