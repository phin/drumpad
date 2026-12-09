#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// A fixed-size byte queue. The drum chain writes decoded audio in, and the
// audio loop reads it back out one block at a time. Used from one core only, so
// there's no locking.
template <size_t N>
class ByteFifo {
public:
  size_t available() const { return count_; }
  size_t space() const { return N - count_; }
  void   clear() { head_ = count_ = 0; }

  // Stores as much of `data` as fits and returns how much that was.
  size_t write(const uint8_t* data, size_t len) {
    if (len > space()) len = space();
    size_t tail  = (head_ + count_) % N;
    size_t first = len < N - tail ? len : N - tail;
    memcpy(buf_ + tail, data, first);
    memcpy(buf_, data + first, len - first);
    count_ += len;
    return len;
  }

  // Moves up to `len` bytes into `out` and returns how many.
  size_t read(uint8_t* out, size_t len) {
    if (len > count_) len = count_;
    size_t first = len < N - head_ ? len : N - head_;
    memcpy(out, buf_ + head_, first);
    memcpy(out + first, buf_, len - first);
    head_ = (head_ + len) % N;
    count_ -= len;
    return len;
  }

private:
  uint8_t buf_[N];
  size_t  head_  = 0;
  size_t  count_ = 0;
};
