#pragma once

// Map terminal input bytes to ZSCII. One column of a read, not a line editor.

#include <cstdint>
#include <string>

namespace quendor {

namespace {

[[nodiscard]] inline std::uint16_t zscii_from_csi(const unsigned char* body, int body_n,
                                                  unsigned char final_byte) {
  if (final_byte == 'A') {
    return 129;
  }
  if (final_byte == 'B') {
    return 130;
  }
  if (final_byte == 'C') {
    return 132;
  }
  if (final_byte == 'D') {
    return 131;
  }
  if (final_byte == 'P') {
    return 133;
  }
  if (final_byte == 'Q') {
    return 134;
  }
  if (final_byte == 'R') {
    return 135;
  }
  if (final_byte == 'S') {
    return 136;
  }
  if (final_byte != '~') {
    return 0;
  }
  int code = 0;
  for (int i = 0; i < body_n && body[i] >= '0' && body[i] <= '9'; ++i) {
    code = code * 10 + (body[i] - '0');
  }
  if (code >= 11 && code <= 15) {
    return static_cast<std::uint16_t>(133 + (code - 11));
  }
  if (code >= 17 && code <= 21) {
    return static_cast<std::uint16_t>(138 + (code - 17));
  }
  if (code == 23) {
    return 143;
  }
  if (code == 24) {
    return 144;
  }
  return 0;
}

}  // namespace

// How many leading bytes of `bytes` form one key, and the ZSCII value.
// `used` is 0 when `n` is 0. Unknown CSI / SS3 sequences are consumed and return 0.
// A bare ESC, with no following byte, is ZSCII 27.
[[nodiscard]] inline std::uint16_t zscii_from_key(const unsigned char* bytes, int n, int& used) {
  used = 0;
  if (n <= 0 || bytes == nullptr) {
    return 0;
  }
  if (bytes[0] == 27 && n >= 2 && (bytes[1] == '[' || bytes[1] == 'O')) {
    if (bytes[1] == 'O') {
      used = n >= 3 ? 3 : n;
      if (n < 3) {
        return 0;
      }
      return zscii_from_csi(bytes + 2, 0, bytes[2]);
    }
    int end = 2;
    while (end < n && end < 16) {
      const unsigned char c = bytes[end];
      if (c >= 0x40 && c <= 0x7E) {
        used = end + 1;
        return zscii_from_csi(bytes + 2, end - 2, c);
      }
      ++end;
    }
    used = n < 16 ? n : 16;
    return 0;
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

// Style bits plus optional Z-machine colours 2–9. Colour 0 adds no SGR number.
[[nodiscard]] inline std::string ansi_sgr(int style, int foreground, int background) {
  std::string out = "\033[0";
  if ((style & 2) != 0) {
    out += ";1";
  }
  if ((style & 4) != 0) {
    out += ";3";
  }
  if ((style & 1) != 0) {
    out += ";7";
  }
  if (foreground >= 2 && foreground <= 9) {
    out += ";";
    out += std::to_string(30 + (foreground - 2));
  }
  if (background >= 2 && background <= 9) {
    out += ";";
    out += std::to_string(40 + (background - 2));
  }
  out += "m";
  return out;
}

}  // namespace quendor
