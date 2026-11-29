#pragma once
#include <Arduino.h>
#include <FS.h>

// Sample banks. Each pad owns an ordered list of candidate WAVs; the active
// one is what the pad plays.
//
// Discovery per pad, in order:
//   1. /<pad>.wav      — the built-in, always slot 0
//   2. /<pad>/*.wav    — however many extras you add
//
// Everything lives on LittleFS. There is no SD card: 1-bit SDIO needs GPIO 14
// and 15, and those are the second footswitch and the spare. It costs little —
// the partition has ~2.27 MB free and a trimmed mono sample is ~30 KB, so
// there is room for roughly 70 more sounds.
//
// To add some, drop files under data/ and re-run `pio run -t uploadfs`:
//   data/snare.wav          ->  /snare.wav            (slot 0)
//   data/snare/rimshot.wav  ->  /snare/rimshot.wav    (slot 1, alphabetical)
namespace samples {

constexpr int MAX_PADS    = 4;
constexpr int MAX_PER_PAD = 12;
constexpr int MAX_PATH    = 64;
constexpr int MAX_NAME    = 20;

// Scans the banks. Call after LittleFS.begin().
void begin(const char* const* pad_names, int pad_count);

// Opens the active sample for a pad. Returns an invalid File if the pad has
// no options, so callers just check the result.
File open(int pad);

// Basename of the active sample, no directory and no extension.
const char* name(int pad);

int index(int pad);
int count(int pad);

// Advance to the next option, wrapping. No-op when the pad has 0 or 1.
// Returns true if the selection actually moved.
bool cycle(int pad);

}  // namespace samples
