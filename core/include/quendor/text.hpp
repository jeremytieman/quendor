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

}  // namespace quendor
