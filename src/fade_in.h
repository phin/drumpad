#pragma once
#include <stddef.h>
#include <stdint.h>

// The output at power-up: silence while the codec and its input settle, then a
// fade up to full. Whatever the pedal plays first, a strum, a hit, or noise
// from the input, never reaches the speakers at full level at once.
//
// It counts frames, so it runs unchanged in tests. The fade is the square of
// the time through it, which sounds steadier than a straight line: the ear
// hears level in dB, and a straight line jumps most at the quiet end.
class FadeIn {
public:
  FadeIn(uint32_t hold_frames, uint32_t fade_frames) : hold_(hold_frames), fade_(fade_frames) {}

  // Scales one block of interleaved stereo frames in place.
  void apply(int16_t* stereo, size_t frames);

  bool done() const { return pos_ >= hold_ + fade_; }

private:
  float gain() const;

  uint32_t hold_;
  uint32_t fade_;
  uint32_t pos_ = 0;
};
