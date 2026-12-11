#pragma once

// Map terminal input bytes to ZSCII. One column of a read, not a line editor.

#include <cstdint>

namespace quendor {

// How many leading bytes of `bytes` form one key, and the ZSCII value.
// `used` is 0 when `n` is 0. Unknown CSI sequences are consumed and return 0.
[[nodiscard]] inline std::uint16_t zscii_from_key(const unsigned char* bytes, int n, int& used) {
  used = 0;
  if (n <= 0 || bytes == nullptr) {
    return 0;
  }
  if (n >= 3 && bytes[0] == 27 && bytes[1] == '[') {
    used = 3;
    switch (bytes[2]) {
      case 'A':
        return 129;  // cursor up
      case 'B':
        return 130;  // cursor down
      case 'C':
        return 132;  // cursor right
      case 'D':
        return 131;  // cursor left
      default:
        return 0;
    }
  }
  used = 1;
  const unsigned char c = bytes[0];
  if (c == '\n' || c == '\r') {
    return 13;
  }
  if (c == 8 || c == 127) {
    return 8;
  }
  if (c == 27) {
    return 27;
  }
  if (c >= 32 && c < 127) {
    return c;
  }
  return 0;
}

// Style bits: 1 reverse, 2 bold, 4 italic, 8 fixed. Fixed is the terminal font.
[[nodiscard]] inline const char* ansi_text_style(int style) {
  const bool reverse = (style & 1) != 0;
  const bool bold = (style & 2) != 0;
  const bool italic = (style & 4) != 0;
  if (!reverse && !bold && !italic) {
    return "\033[0m";
  }
  if (reverse && bold && italic) {
    return "\033[0;1;3;7m";
  }
  if (reverse && bold) {
    return "\033[0;1;7m";
  }
  if (reverse && italic) {
    return "\033[0;3;7m";
  }
  if (bold && italic) {
    return "\033[0;1;3m";
  }
  if (reverse) {
    return "\033[0;7m";
  }
  if (bold) {
    return "\033[0;1m";
  }
  return "\033[0;3m";
}

}  // namespace quendor
