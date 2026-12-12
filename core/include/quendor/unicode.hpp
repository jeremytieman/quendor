#pragma once

// Unicode translation (Standards §3.8.5) and the V5 terminating-characters table.

#include "quendor/header.hpp"
#include "quendor/memory.hpp"
#include "quendor/zscii.hpp"
#include "quendor/zscii_utf8.hpp"

#include <vector>

namespace quendor {

/// ZSCII 155 … 155+N-1 from the story table, or the default table when the
/// story does not supply one. Returns 0 when the code is undefined.
/// The custom table is one length byte N, then N big-endian Unicode words
/// (Standards §3.8.5.2.1). It replaces the default; it does not extend it.
[[nodiscard]] inline std::uint16_t unicode_for_zscii(const Memory& mem, const StoryHeader& hdr,
                                                     Word zscii) {
  if (zscii >= 32 && zscii < 127) {
    return zscii;
  }
  const int ver = static_cast<int>(hdr.version);
  Address table = 0;
  if (ver >= 5 && hdr.header_ext != 0) {
    table = header_extension_word(mem, hdr.header_ext, 3);
  }
  if (table != 0 && table < mem.size()) {
    const Byte n = mem.read8(table);
    const int index = static_cast<int>(zscii) - 155;
    if (index >= 0 && index < static_cast<int>(n)) {
      const Address word = table + 1 + static_cast<Address>(index) * 2;
      if (word + 1 < mem.size()) {
        return mem.read16(word);
      }
    }
    return 0;
  }
  if (zscii >= 155 && zscii <= 223) {
    return kZasciiExtra[zscii - 155];
  }
  return 0;
}

/// Inverse of `unicode_for_zscii` for the active table, plus ASCII 32–126.
/// Returns 0 when no ZSCII code maps to `unicode`.
[[nodiscard]] inline Word zscii_for_unicode(const Memory& mem, const StoryHeader& hdr,
                                            std::uint16_t unicode) {
  if (unicode >= 32 && unicode < 127) {
    return unicode;
  }
  if (unicode == 0) {
    return 0;
  }
  const int ver = static_cast<int>(hdr.version);
  Address table = 0;
  if (ver >= 5 && hdr.header_ext != 0) {
    table = header_extension_word(mem, hdr.header_ext, 3);
  }
  if (table != 0 && table < mem.size()) {
    const Byte n = mem.read8(table);
    for (int i = 0; i < static_cast<int>(n); ++i) {
      const Address word = table + 1 + static_cast<Address>(i) * 2;
      if (word + 1 >= mem.size()) {
        break;
      }
      if (mem.read16(word) == unicode) {
        return static_cast<Word>(155 + i);
      }
    }
    return 0;
  }
  for (int i = 0; i < 69; ++i) {
    if (kZasciiExtra[i] == unicode) {
      return static_cast<Word>(155 + i);
    }
  }
  return 0;
}

/// Bytes of the terminating-characters table at header `$2E`, not including
/// the 0 that ends the list. Empty when the table is absent. Version 1–4
/// stories have no table.
[[nodiscard]] inline std::vector<Byte> terminating_characters(const Memory& mem) {
  std::vector<Byte> out;
  if (mem.size() < 0x30 || mem.read8(0x00) < 5) {
    return out;
  }
  const Address table = mem.read16(0x2E);
  if (table == 0) {
    return out;
  }
  for (int i = 0; i < 256; ++i) {
    const Address addr = table + static_cast<Address>(i);
    if (addr >= mem.size()) {
      break;
    }
    const Byte code = mem.read8(addr);
    if (code == 0) {
      break;
    }
    out.push_back(code);
  }
  return out;
}

/// Codes the story listed at `$2E`. A 255 entry expands to the input-only
/// range 129–154 and 252–254 (Standards §3.8 / §15). The wildcard byte itself
/// is not a key.
[[nodiscard]] inline std::vector<int> expanded_terminator_codes(const std::vector<Byte>& table) {
  std::vector<int> out;
  for (const Byte code : table) {
    if (code == kZsciiTerminatorWildcard) {
      for (int z = static_cast<int>(kZsciiCursorUp); z <= static_cast<int>(kZsciiKeypad9); ++z) {
        out.push_back(z);
      }
      for (int z = static_cast<int>(kZsciiMenuClick); z <= static_cast<int>(kZsciiMouseSingle); ++z) {
        out.push_back(z);
      }
    } else if (code != 0) {
      out.push_back(static_cast<int>(code));
    }
  }
  return out;
}

[[nodiscard]] inline std::vector<int> expanded_terminator_codes(const Memory& mem) {
  return expanded_terminator_codes(terminating_characters(mem));
}

/// Newline always ends a line. A listed code ends it too. 255 means every
/// input-only code (cursor, function, keypad, menu, mouse), not ZSCII 155–251.
[[nodiscard]] inline bool is_input_terminator(const Memory& mem, Word zscii) {
  if (zscii == kZsciiNewline) {
    return true;
  }
  for (const Byte code : terminating_characters(mem)) {
    if (code == kZsciiTerminatorWildcard) {
      if (zscii_is_input_only(zscii)) {
        return true;
      }
    } else if (code == zscii) {
      return true;
    }
  }
  return false;
}

}  // namespace quendor
