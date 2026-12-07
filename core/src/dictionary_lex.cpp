#include "quendor/dictionary.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace quendor {
namespace {

bool is_separator(const Memory& mem, const DictionaryHeader& dict, unsigned char ch) {
  for (Byte i = 0; i < dict.num_separators; ++i) {
    if (mem.read8(dict.separators_addr + i) == ch) {
      return true;
    }
  }
  return false;
}

std::uint32_t key32(const std::array<Word, 3>& enc) {
  return (static_cast<std::uint32_t>(enc[0]) << 16) | enc[1];
}

std::uint64_t key48(const std::array<Word, 3>& enc) {
  return (static_cast<std::uint64_t>(enc[0]) << 32) | (static_cast<std::uint64_t>(enc[1]) << 16) |
         enc[2];
}

std::uint32_t entry_key32(const Memory& mem, Address entry) {
  return (static_cast<std::uint32_t>(mem.read16(entry)) << 16) | mem.read16(entry + 2);
}

std::uint64_t entry_key48(const Memory& mem, Address entry) {
  return (static_cast<std::uint64_t>(mem.read16(entry)) << 32) |
         (static_cast<std::uint64_t>(mem.read16(entry + 2)) << 16) | mem.read16(entry + 4);
}

}  // namespace

Address dictionary_lookup(const Memory& mem, const DictionaryHeader& dict,
                          const std::array<Word, 3>& encoded, int encoded_words) {
  if (dict.num_entries == 0 || dict.entry_length == 0) {
    return 0;
  }
  const bool use48 = encoded_words >= 3;

  auto matches = [&](Address entry) {
    if (use48) {
      return entry_key48(mem, entry) == key48(encoded);
    }
    return entry_key32(mem, entry) == key32(encoded);
  };

  if (dict.unsorted) {
    for (Word i = 0; i < dict.num_entries; ++i) {
      const Address entry = dict.entries_addr + static_cast<Address>(i) * dict.entry_length;
      if (matches(entry)) {
        return entry;
      }
    }
    return 0;
  }

  int lo = 0;
  int hi = static_cast<int>(dict.num_entries) - 1;
  while (lo <= hi) {
    const int mid = lo + (hi - lo) / 2;
    const Address entry = dict.entries_addr + static_cast<Address>(mid) * dict.entry_length;
    int cmp = 0;
    if (use48) {
      const auto ek = entry_key48(mem, entry);
      const auto tk = key48(encoded);
      cmp = (ek < tk) ? -1 : (ek > tk) ? 1 : 0;
    } else {
      const auto ek = entry_key32(mem, entry);
      const auto tk = key32(encoded);
      cmp = (ek < tk) ? -1 : (ek > tk) ? 1 : 0;
    }
    if (cmp == 0) {
      return entry;
    }
    if (cmp < 0) {
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }
  return 0;
}

std::vector<ParseToken> lexical_analyse(const Memory& mem, const StoryHeader& hdr, Address dict_addr,
                                        const std::string& text, int text_origin) {
  const DictionaryHeader dict = read_dictionary_header(mem, dict_addr);
  std::vector<ParseToken> out;

  const int n = static_cast<int>(text.size());
  int i = 0;
  while (i < n) {
    const unsigned char ch = static_cast<unsigned char>(text[static_cast<std::size_t>(i)]);
    if (ch == 32) {
      ++i;
      continue;
    }
    if (is_separator(mem, dict, ch)) {
      ParseToken tok;
      tok.text_pos = static_cast<Byte>(text_origin + i);
      tok.length = 1;
      const std::string word(1, static_cast<char>(ch));
      int nw = 0;
      const auto enc = encode_dictionary_word(word, hdr.version, &nw);
      tok.dict_addr = dictionary_lookup(mem, dict, enc, nw);
      out.push_back(tok);
      ++i;
      continue;
    }
    const int start = i;
    while (i < n) {
      const unsigned char c = static_cast<unsigned char>(text[static_cast<std::size_t>(i)]);
      if (c == 32 || is_separator(mem, dict, c)) {
        break;
      }
      ++i;
    }
    ParseToken tok;
    tok.text_pos = static_cast<Byte>(text_origin + start);
    tok.length = static_cast<Byte>(i - start);
    const std::string word = text.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(tok.length));
    int nw = 0;
    const auto enc = encode_dictionary_word(word, hdr.version, &nw);
    tok.dict_addr = dictionary_lookup(mem, dict, enc, nw);
    out.push_back(tok);
  }
  return out;
}

void write_parse_buffer(Memory& mem, Address parse_buf, const std::vector<ParseToken>& tokens,
                        bool preserve_unknown) {
  const Byte max_words = mem.read8(parse_buf);
  Byte count = 0;
  for (const ParseToken& tok : tokens) {
    if (count >= max_words) {
      break;
    }
    const Address rec = parse_buf + 2 + static_cast<Address>(count) * 4;
    if (!(preserve_unknown && tok.dict_addr == 0)) {
      mem.write16(rec, static_cast<Word>(tok.dict_addr & 0xFFFF));
      mem.write8(rec + 2, tok.length);
      mem.write8(rec + 3, tok.text_pos);
    }
    ++count;
  }
  mem.write8(parse_buf + 1, count);
}

}  // namespace quendor
