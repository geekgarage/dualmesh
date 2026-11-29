// SPDX-License-Identifier: MIT
// appendf: printf to the end of a string in a fixed buffer. Unlike "n += snprintf(buf + n, size - n, ...)",
// the length never passes the buffer: snprintf returns the length it WANTED to write, so after one truncation
// the next "size - n" would wrap around and the following call would write past the buffer.
#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdio>

namespace dm {

// Appends at buf[len] and returns the new length, at most size - 1 (the text is cut if it does not fit).
// buf must hold a string of length len (len < size).
inline size_t appendf(char* buf, size_t size, size_t len, const char* fmt, ...)
    __attribute__((format(printf, 4, 5)));

inline size_t appendf(char* buf, size_t size, size_t len, const char* fmt, ...) {
  if (size == 0) return 0;
  if (len >= size) return size - 1;
  va_list ap;
  va_start(ap, fmt);
  const int w = vsnprintf(buf + len, size - len, fmt, ap);
  va_end(ap);
  if (w < 0) {
    buf[len] = 0;
    return len;
  }
  const size_t end = len + size_t(w);
  return end < size ? end : size - 1;
}

}  // namespace dm
