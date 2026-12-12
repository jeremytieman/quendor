#include "quendor/dictionary.hpp"
#include "quendor/text.hpp"

#include <cctype>
#include <vector>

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
  StoryHeader hdr;
  hdr.version = ver;
  Memory empty;
  return encode_dictionary_word(empty, hdr, ascii, words_out);
}

std::array<Word, 3> encode_dictionary_word(const Memory& mem, const StoryHeader& hdr,
                                           const std::string& ascii, int* words_out) {
  const ZVersion ver = hdr.version;
  const int max_z = (static_cast<int>(ver) >= 4) ? 9 : 6;
  const int nwords = max_z / 3;

  auto find_slot = [&](Word zscii, int& alphabet, int& slot) {
    const int order[3] = {0, 2, 1};
    for (int alphabet_i : order) {
      const int begin = (alphabet_i == 2) ? 2 : 0;
      for (int s = begin; s < 26; ++s) {
        if (alphabet_slot(&mem, &hdr, alphabet_i, s) == zscii) {
          alphabet = alphabet_i;
          slot = s;
          return true;
        }
      }
    }
    return false;
  };

  std::vector<int> zchars;
  auto push_char = [&](unsigned char u) {
    const Word raw = u;
    if (raw == 32) {
      zchars.push_back(0);
      return;
    }
    Word use = raw;
    if (raw >= 'A' && raw <= 'Z') {
      const Word lower = static_cast<Word>(raw - 'A' + 'a');
      int alphabet = 0;
      int slot = 0;
      if (find_slot(lower, alphabet, slot) && alphabet != 1) {
        use = lower;
      }
    }
    if (use == 13 && static_cast<int>(ver) >= 2) {
      zchars.push_back(5);
      zchars.push_back(7);
      return;
    }
    int alphabet = 0;
    int slot = 0;
    if (!find_slot(use, alphabet, slot)) {
      zchars.push_back(5);
      zchars.push_back(6);
      zchars.push_back((use >> 5) & 0x1F);
      zchars.push_back(use & 0x1F);
      return;
    }
    if (alphabet == 1) {
      zchars.push_back(4);
    } else if (alphabet == 2) {
      zchars.push_back(5);
    }
    zchars.push_back(6 + slot);
  };

  for (unsigned char ch : ascii) {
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
