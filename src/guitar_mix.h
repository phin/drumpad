#pragma once
#include <stddef.h>
#include <stdint.h>

// The guitar's way to the output: the audio loop reads a block from the ADC,
// mixes it with the drums here, and writes the result to the DAC.

// In the ADC's 16-bit stereo frames the right sample comes first, so the left
// ADC, where a mono guitar plug lands, is slot 1. Settled on the bench,
// 2026-12-08: moving only the right ADC's input left the guitar in slot 1.
constexpr int GUITAR_SLOT = 1;

// One block of output, `frames` stereo frames into `out`. The guitar is slot
// GUITAR_SLOT of `in`, scaled by `guitar_level`, on both output channels. The
// drums are interleaved stereo; only their first `drum_frames` frames are
// valid, and the rest count as silence. The sum saturates instead of wrapping.
// Returns the guitar's peak before scaling, 0..32767, for the input meter.
uint16_t mixBlock(const int16_t* in, size_t frames, float guitar_level,
                  const int16_t* drums, size_t drum_frames, int16_t* out);
