#pragma once
#include <stddef.h>

// Path and name handling for the sample banks, kept free of the filesystem so
// it can be tested on its own.
namespace samples {

constexpr int MAX_PADS    = 4;
constexpr int MAX_PER_PAD = 12;
constexpr int MAX_PATH    = 64;
constexpr int MAX_NAME    = 20;

// "/snare/clean-drum-snare.wav" -> "clean-drum-snare", truncated to fit out_len.
void basename(const char* path, char* out, size_t out_len);

// True for "*.wav" in any case, but not for a bare ".wav".
bool isWav(const char* name);

// Sorts paths[0..count) case-insensitively. Directory listings make no promise
// about order, so the bank order is fixed here instead.
void sortPaths(char (*paths)[MAX_PATH], int count);

}  // namespace samples
