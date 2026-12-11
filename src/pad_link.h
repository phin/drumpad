#pragma once
#include <stddef.h>
#include <stdint.h>

// The line format between the child ESP32 on the guitar (env:child) and the
// pedal (env:with_child). One message per line of text, so a serial monitor on
// either end reads it:
//
//   H2,187*68   pad 2 hit, velocity 187
//   L2*7E       pad 2 held past the long-press time
//   A4095*49    alive, and the volume knob reads 4095 of 4095
//
// Pads are 1..3 on the wire, as in the logs, and 0..2 in a LinkMessage. The two
// hex digits after '*' are the XOR of every byte before it, so a line garbled
// on the cable is dropped instead of playing the wrong pad.

constexpr int      LINK_PADS      = 3;
constexpr uint16_t LINK_KNOB_MAX  = 4095;
constexpr size_t   LINK_MAX_BYTES = 10;  // "H3,255*XX\n", the longest line

enum class LinkKind : uint8_t { Hit, Hold, Alive };

struct LinkMessage {
  LinkKind kind;
  uint8_t  pad;    // 0..LINK_PADS-1; Hit and Hold only
  uint16_t value;  // Hit: velocity 1..255. Alive: knob 0..LINK_KNOB_MAX
};

// Writes one line, newline included, and returns its length. 0, with nothing
// written, if `cap` is too small or the message is out of range.
size_t encodeLink(const LinkMessage& m, char* out, size_t cap);

// Reassembles lines from the byte stream and checks them.
class LinkDecoder {
public:
  static constexpr size_t MAX_LINE = 16;  // past this a line is garbage

  // One byte off the wire. True when it ends a good line, with it in `out`.
  bool feed(char c, LinkMessage& out);

  // Lines thrown away: a bad checksum, a bad field, or too long.
  uint32_t rejected() const { return rejected_; }

private:
  bool parse(LinkMessage& out) const;

  char     line_[MAX_LINE] = {};
  size_t   len_      = 0;
  bool     overflow_ = false;
  uint32_t rejected_ = 0;
};
