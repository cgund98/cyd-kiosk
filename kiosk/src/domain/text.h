#pragma once

#include <cstddef>

namespace domain {

// copyTextInto writes src into a buffer of capacity cap and always terminates it.
// A string that does not fit is truncated: a long title should not fail a whole
// message.
inline void copyTextInto(char* dst, size_t cap, const char* src) {
  if (dst == nullptr || cap == 0) {
    return;
  }
  if (src == nullptr) {
    dst[0] = '\0';
    return;
  }
  size_t i = 0;
  for (; i + 1 < cap && src[i] != '\0'; ++i) {
    dst[i] = src[i];
  }
  dst[i] = '\0';
}

// copyText is the form used with a fixed buffer: the size comes from the array.
template <size_t N>
inline void copyText(char (&dst)[N], const char* src) {
  copyTextInto(dst, N, src);
}

// equalText compares two fixed buffers as C strings.
inline bool equalText(const char* a, const char* b) {
  size_t i = 0;
  for (;; ++i) {
    if (a[i] != b[i]) {
      return false;
    }
    if (a[i] == '\0') {
      return true;
    }
  }
}

}  // namespace domain
