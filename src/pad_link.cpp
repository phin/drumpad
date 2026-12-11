#include "pad_link.h"

#include <stdio.h>

namespace {

uint8_t checksum(const char* s, size_t len) {
  uint8_t x = 0;
  for (size_t i = 0; i < len; ++i) x ^= (uint8_t)s[i];
  return x;
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool padDigit(char c, uint8_t& pad) {
  if (c < '1' || c >= '1' + LINK_PADS) return false;
  pad = (uint8_t)(c - '1');
  return true;
}

// 1 to 4 decimal digits filling [s, end), no more than `max`.
bool number(const char* s, const char* end, uint16_t max, uint16_t& out) {
  if (end <= s || end - s > 4) return false;
  uint32_t v = 0;
  for (; s < end; ++s) {
    if (*s < '0' || *s > '9') return false;
    v = v * 10 + (uint32_t)(*s - '0');
  }
  if (v > max) return false;
  out = (uint16_t)v;
  return true;
}

}  // namespace

size_t encodeLink(const LinkMessage& m, char* out, size_t cap) {
  char body[LINK_MAX_BYTES];
  int  n = -1;
  switch (m.kind) {
    case LinkKind::Hit:
      if (m.pad < LINK_PADS && m.value >= 1 && m.value <= 255) n = snprintf(body, sizeof body, "H%d,%u", m.pad + 1, m.value);
      break;
    case LinkKind::Hold:
      if (m.pad < LINK_PADS) n = snprintf(body, sizeof body, "L%d", m.pad + 1);
      break;
    case LinkKind::Alive:
      if (m.value <= LINK_KNOB_MAX) n = snprintf(body, sizeof body, "A%u", m.value);
      break;
  }
  if (n <= 0) return 0;
  size_t len = (size_t)n + 4;  // "*XX\n"
  if (len > cap) return 0;
  static const char HEX[] = "0123456789ABCDEF";
  uint8_t sum = checksum(body, (size_t)n);
  for (int i = 0; i < n; ++i) out[i] = body[i];
  out[n]     = '*';
  out[n + 1] = HEX[sum >> 4];
  out[n + 2] = HEX[sum & 0xF];
  out[n + 3] = '\n';
  return len;
}

bool LinkDecoder::feed(char c, LinkMessage& out) {
  if (c == '\r') return false;
  if (c != '\n') {
    if (len_ < MAX_LINE) line_[len_++] = c;
    else overflow_ = true;
    return false;
  }
  bool blank = len_ == 0 && !overflow_;
  bool good  = !overflow_ && parse(out);
  len_       = 0;
  overflow_  = false;
  if (!good && !blank) ++rejected_;
  return good;
}

bool LinkDecoder::parse(LinkMessage& out) const {
  if (len_ < 4 || line_[len_ - 3] != '*') return false;
  size_t body = len_ - 3;
  int    hi = hexDigit(line_[len_ - 2]), lo = hexDigit(line_[len_ - 1]);
  if (hi < 0 || lo < 0 || checksum(line_, body) != (uint8_t)(hi << 4 | lo)) return false;

  const char* end = line_ + body;
  LinkMessage m{};
  switch (line_[0]) {
    case 'H': {
      if (body < 4 || line_[2] != ',' || !padDigit(line_[1], m.pad)) return false;
      if (!number(line_ + 3, end, 255, m.value) || m.value == 0) return false;
      m.kind = LinkKind::Hit;
      break;
    }
    case 'L':
      if (body != 2 || !padDigit(line_[1], m.pad)) return false;
      m.kind = LinkKind::Hold;
      break;
    case 'A':
      if (!number(line_ + 1, end, LINK_KNOB_MAX, m.value)) return false;
      m.kind = LinkKind::Alive;
      break;
    default:
      return false;
  }
  out = m;
  return true;
}
