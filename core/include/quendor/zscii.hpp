#pragma once

#include "quendor/types.hpp"

namespace quendor {

/// Input and output codes from Standards §3.8. Output codes below 128 are ASCII.
constexpr Word kZsciiNull = 0;
constexpr Word kZsciiDelete = 8;
constexpr Word kZsciiNewline = 13;
constexpr Word kZsciiEscape = 27;

constexpr Word kZsciiCursorUp = 129;
constexpr Word kZsciiCursorDown = 130;
constexpr Word kZsciiCursorLeft = 131;
constexpr Word kZsciiCursorRight = 132;
constexpr Word kZsciiFunction1 = 133;
constexpr Word kZsciiFunction12 = 144;
constexpr Word kZsciiKeypad0 = 145;
constexpr Word kZsciiKeypad9 = 154;

/// Input only. Menu clicks are Version 6; mouse clicks may be offered in V5.
constexpr Word kZsciiMenuClick = 252;
constexpr Word kZsciiMouseDouble = 253;
constexpr Word kZsciiMouseSingle = 254;

/// Terminating-characters table only. Not a key and not printable.
constexpr Word kZsciiTerminatorWildcard = 255;

/// Cursor, function, keypad, menu, and mouse codes. Not the extra-character range.
[[nodiscard]] constexpr bool zscii_is_input_only(Word zscii) noexcept {
  return (zscii >= kZsciiCursorUp && zscii <= kZsciiKeypad9) ||
         (zscii >= kZsciiMenuClick && zscii <= kZsciiMouseSingle);
}

[[nodiscard]] constexpr Word zscii_function_key(int index) noexcept {
  return static_cast<Word>(kZsciiFunction1 + index);
}

[[nodiscard]] constexpr Word zscii_keypad_digit(int digit) noexcept {
  return static_cast<Word>(kZsciiKeypad0 + digit);
}

}  // namespace quendor
