#pragma once

// ZSCII to UTF-8 for host display. One ZSCII character is one column.
// Standards Document Table 1 covers ZSCII 155..223. Hosts share this so
// screen text does not depend on a particular UI toolkit.

#include <cstdint>
#include <string>

namespace quendor {

inline constexpr std::uint16_t kZasciiExtra[] = {
    0x00E4, 0x00F6, 0x00FC, 0x00C4, 0x00D6, 0x00DC, 0x00DF, 0x00BB, 0x00AB, 0x00EB,
    0x00EF, 0x00FF, 0x00CB, 0x00CF, 0x00E1, 0x00E9, 0x00ED, 0x00F3, 0x00FA, 0x00FD,
    0x00C1, 0x00C9, 0x00CD, 0x00D3, 0x00DA, 0x00DD, 0x00E0, 0x00E8, 0x00EC, 0x00F2,
    0x00F9, 0x00C0, 0x00C8, 0x00CC, 0x00D2, 0x00D9, 0x00E2, 0x00EA, 0x00EE, 0x00F4,
    0x00FB, 0x00C2, 0x00CA, 0x00CE, 0x00D4, 0x00DB, 0x00E5, 0x00C5, 0x00F8, 0x00D8,
    0x00E3, 0x00F1, 0x00F5, 0x00C3, 0x00D1, 0x00D5, 0x00E6, 0x00C6, 0x00E7, 0x00C7,
    0x00FE, 0x00F0, 0x00DE, 0x00D0, 0x00A3, 0x0153, 0x0152, 0x00A1, 0x00BF,
};
static_assert(sizeof(kZasciiExtra) / sizeof(kZasciiExtra[0]) == 69,
              "default ZSCII extra table is 155..223");

[[nodiscard]] inline std::string utf8_of(std::uint16_t code) {
  std::string out;
  if (code < 0x80) {
    out.push_back(static_cast<char>(code));
  } else if (code < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (code >> 6)));
    out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xE0 | (code >> 12)));
    out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
  }
  return out;
}

// One column of screen text. ASCII stays one byte. ZSCII 155..223 uses the
// default Unicode table. Anything else printable becomes '?'. Null and
// newline are empty (the host turns ZSCII 13 into a line break itself).
[[nodiscard]] inline std::string zscii_to_utf8(std::uint16_t zscii) {
  if (zscii >= 32 && zscii < 127) {
    return std::string(1, static_cast<char>(zscii));
  }
  if (zscii >= 155 && zscii <= 223) {
    return utf8_of(kZasciiExtra[zscii - 155]);
  }
  if (zscii == 0 || zscii == 13) {
    return {};
  }
  return "?";
}

}  // namespace quendor
