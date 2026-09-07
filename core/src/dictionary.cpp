#include "quendor/dictionary.hpp"

#include <cctype>

namespace quendor {

DictionaryHeader read_dictionary_header(const Memory& mem, Address dict_addr) {
  DictionaryHeader d;
  d.base = dict_addr;
  d.num_separators = mem.read8(dict_addr);
  d.separators_addr = dict_addr + 1;
  d.entry_length = mem.read8(dict_addr + 1 + d.num_separators);
  const Word raw_n = mem.read16(dict_addr + 1 + d.num_separators + 1);
  if (static_cast<std::int16_t>(raw_n) < 0) {
    d.unsorted = true;
    d.num_entries = static_cast<Word>(-static_cast<std::int16_t>(raw_n));
  } else {
    d.num_entries = raw_n;
  }
  d.entries_addr = dict_addr + 1 + d.num_separators + 1 + 2;
  return d;
}

std::array<Word, 3> encode_dictionary_word(const std::string& ascii, ZVersion ver, int* words_out) {
  const int max_z = (static_cast<int>(ver) >= 4) ? 9 : 6;
  const int nwords = max_z / 3;

  std::vector<int> zchars;
  auto push_char = [&](char ch) {
    const unsigned char u = static_cast<unsigned char>(ch);
    if (u == ' ') {
      zchars.push_back(0);
      return;
    }
    if (u >= 'A' && u <= 'Z') {
      const char lower = static_cast<char>(u - 'A' + 'a');
      zchars.push_back(6 + (lower - 'a'));
      return;
    }
    if (u >= 'a' && u <= 'z') {
      zchars.push_back(6 + (u - 'a'));
      return;
    }
    static const char* a2 = "0123456789.,!?_#'\"/\\-:()";
    for (int i = 0; a2[i]; ++i) {
      if (static_cast<unsigned char>(a2[i]) == u) {
        zchars.push_back(5);
        zchars.push_back(8 + i);
        return;
      }
    }
    zchars.push_back(5);
    zchars.push_back(6);
    zchars.push_back((u >> 5) & 0x1F);
    zchars.push_back(u & 0x1F);
  };

  for (char ch : ascii) {
    push_char(ch);
    if (static_cast<int>(zchars.size()) >= max_z) {
      break;
    }
  }

  if (static_cast<int>(zchars.size()) > max_z) {
    zchars.resize(static_cast<std::size_t>(max_z));
  }
  while (static_cast<int>(zchars.size()) < max_z) {
    zchars.push_back(5);
  }

  std::array<Word, 3> words{};
  for (int w = 0; w < nwords; ++w) {
    const int i = w * 3;
    Word word = static_cast<Word>(((zchars[i] & 0x1F) << 10) | ((zchars[i + 1] & 0x1F) << 5) |
                                  (zchars[i + 2] & 0x1F));
    if (w == nwords - 1) {
      word = static_cast<Word>(word | 0x8000);
    }
    words[static_cast<std::size_t>(w)] = word;
  }
  if (words_out) {
    *words_out = nwords;
  }
  return words;
}

}  // namespace quendor
