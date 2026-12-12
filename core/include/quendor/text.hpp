#pragma once

#include "quendor/header.hpp"
#include "quendor/memory.hpp"

#include <functional>
#include <string>

namespace quendor {

using CharSink = std::function<void(Word zscii)>;

/// Decode Z-encoded text at byte address; returns address of first byte after the string.
Address decode_ztext(const Memory& mem, const StoryHeader& hdr, Address addr, const CharSink& out);

/// Convenience: decode to std::string (ZSCII 13 -> '\n', printable ASCII as-is).
[[nodiscard]] std::string decode_ztext_string(const Memory& mem, const StoryHeader& hdr,
                                              Address addr, Address* end_out = nullptr);

/// Encode ASCII (lowercase/uppercase/punct from default alphabets) to Z-words for tests.
/// Pads with Z-char 5; sets end bit on the last word. V3+ single-shift encoding.
[[nodiscard]] std::vector<Word> encode_ztext_v3(const std::string& ascii);

/// ZSCII for one alphabet slot. `index` 0..25 is Z-character 6..31.
/// A custom V5 table is used when `hdr->alphabet_table` is non-zero.
/// A2 slots 0 and 1 stay escape (0) and newline (13) even if the table says otherwise.
[[nodiscard]] Word alphabet_slot(const Memory* mem, const StoryHeader* hdr, int alphabet,
                                 int index);

}  // namespace quendor
