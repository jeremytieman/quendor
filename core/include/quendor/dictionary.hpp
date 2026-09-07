#pragma once

#include "quendor/header.hpp"
#include "quendor/memory.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace quendor {

struct DictionaryHeader {
  Address base = 0;
  Byte num_separators = 0;
  Address separators_addr = 0;  // first separator byte
  Byte entry_length = 0;
  Word num_entries = 0;
  Address entries_addr = 0;
  bool unsorted = false;  // negative entry count (user dict, V5+)
};

[[nodiscard]] DictionaryHeader read_dictionary_header(const Memory& mem, Address dict_addr);

/// Encode a single dictionary word: lower-case, no abbreviations, pad Z-char 5.
/// V1–3: exactly 6 Z-chars → 2 words (4 bytes). V4+: 9 Z-chars → 3 words.
[[nodiscard]] std::array<Word, 3> encode_dictionary_word(const std::string& ascii, ZVersion ver,
                                                         int* words_out = nullptr);

/// Binary (or linear if unsorted) search. Returns byte address of entry, or 0.
[[nodiscard]] Address dictionary_lookup(const Memory& mem, const DictionaryHeader& dict,
                                        const std::array<Word, 3>& encoded, int encoded_words);

struct ParseToken {
  Address dict_addr = 0;
  Byte length = 0;
  Byte text_pos = 0;  // offset into text chars (V1–4: from byte 1)
};

/// Split + encode + lookup. `text` is already lower-case characters (no max-length byte).
[[nodiscard]] std::vector<ParseToken> lexical_analyse(const Memory& mem, const StoryHeader& hdr,
                                                      Address dict_addr, const std::string& text);

/// Write parse buffer per 03b §11.1.4 / §11.1.6.
/// If `preserve_unknown` (tokenise flag): unrecognised words do not overwrite slots.
void write_parse_buffer(Memory& mem, Address parse_buf, const std::vector<ParseToken>& tokens,
                        bool preserve_unknown = false);

}  // namespace quendor
