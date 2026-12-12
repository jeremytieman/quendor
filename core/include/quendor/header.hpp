#pragma once

#include "quendor/types.hpp"

namespace quendor {

class Memory;

/// Parsed story header fields needed for V1-3 (and packed-addr factors for later).
struct StoryHeader {
  ZVersion version = ZVersion::V3;
  Word release = 0;
  Address high_memory = 0;
  Address initial_pc = 0;       // byte address (V!=6); packed main for V6
  Address dictionary = 0;
  Address object_table = 0;
  Address globals = 0;
  Address static_memory = 0;
  Word flags2 = 0;
  char serial[7]{};             // 6 ASCII + NUL
  Address abbreviations = 0;
  Address file_length = 0;      // reconstructed byte length (0 if unknown)
  Word checksum = 0;
  Address routines_offset = 0;  // V6-7: header $28 * 8
  Address strings_offset = 0;   // V6-7: header $2A * 8
  Address alphabet_table = 0;      // V5+ word $34; 0 means the default alphabet
  Address header_ext = 0;          // V5+ word $36
  Address terminating_chars = 0;   // V5+ word $2E

  [[nodiscard]] int packed_factor() const noexcept;
  [[nodiscard]] Address unpack_routine(Word packed) const noexcept;
  [[nodiscard]] Address unpack_string(Word packed) const noexcept;
};

[[nodiscard]] StoryHeader parse_header(const Memory& mem);

/// Header-extension word `word_index`. Word 0 is the count of further words.
/// A missing table, or an index past that count, reads as 0.
[[nodiscard]] Word header_extension_word(const Memory& mem, Address table, int word_index);

}  // namespace quendor
