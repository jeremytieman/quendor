#include "quendor/text.hpp"

#include <array>

namespace quendor {
namespace {

constexpr const char* kA0 = "abcdefghijklmnopqrstuvwxyz";
constexpr const char* kA1 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
constexpr const char* kA2 = "\0\n0123456789.,!?_#'\"/\\-:()";  // Z-chars 6..31 -> indices 0..25

}  // namespace

Word alphabet_slot(const Memory* mem, const StoryHeader* hdr, int alphabet, int index) {
  if (index < 0 || index > 25 || alphabet < 0 || alphabet > 2) {
    return '?';
  }
  const ZVersion ver = hdr != nullptr ? hdr->version : ZVersion::V3;
  if (alphabet == 2 && ver != ZVersion::V1) {
    if (index == 0) {
      return 0;
    }
    if (index == 1) {
      return 13;
    }
  }
  if (hdr != nullptr && mem != nullptr && static_cast<int>(ver) >= 5 && hdr->alphabet_table != 0) {
    const Address addr =
        hdr->alphabet_table + static_cast<Address>(alphabet) * 26u + static_cast<Address>(index);
    if (addr < mem->size()) {
      return mem->read8(addr);
    }
  }
  if (alphabet == 0) {
    return static_cast<Word>(static_cast<unsigned char>(kA0[index]));
  }
  if (alphabet == 1) {
    return static_cast<Word>(static_cast<unsigned char>(kA1[index]));
  }
  if (ver == ZVersion::V1) {
    static const char* v1a2 = " 0123456789.,!?_#'\"/\\<-:()";
    return static_cast<Word>(static_cast<unsigned char>(v1a2[index]));
  }
  return static_cast<Word>(static_cast<unsigned char>(kA2[index]));
}

Address decode_ztext(const Memory& mem, const StoryHeader& hdr, Address addr,
                     const CharSink& out) {
  const ZVersion ver = hdr.version;
  const bool shift_lock = (ver == ZVersion::V1 || ver == ZVersion::V2);

  int alphabet = 0;
  int shift = -1;
  bool abbrev_pending = false;
  int abbrev_z = 0;
  bool zscii_pending = false;
  int zscii_hi = -1;

  auto emit = [&](Word z) {
    if (z != 0) {
      out(z);
    }
  };

  auto print_abbrev = [&](int table_index) {
    if (hdr.abbreviations == 0) {
      return;
    }
    const Address entry = hdr.abbreviations + static_cast<Address>(table_index) * 2;
    const Word wa = mem.read16(entry);
    const Address str = static_cast<Address>(wa) * 2;
    decode_ztext(mem, hdr, str, out);
  };

  bool ended = false;
  while (!ended) {
    const Word w = mem.read16(addr);
    addr += 2;
    ended = (w & 0x8000) != 0;
    const int zc[3] = {(w >> 10) & 0x1F, (w >> 5) & 0x1F, w & 0x1F};

    for (int zi = 0; zi < 3; ++zi) {
      const int z = zc[zi];

      if (zscii_pending) {
        if (zscii_hi < 0) {
          zscii_hi = z;
        } else {
          const Word code = static_cast<Word>(((zscii_hi & 0x1F) << 5) | (z & 0x1F));
          emit(code);
          zscii_hi = -1;
          zscii_pending = false;
        }
        continue;
      }

      if (abbrev_pending) {
        const int idx = 32 * (abbrev_z - 1) + z;
        abbrev_pending = false;
        print_abbrev(idx);
        shift = -1;
        continue;
      }

      if (ver == ZVersion::V1) {
        if (z == 1) {
          emit(13);
          shift = -1;
          continue;
        }
      } else if (ver == ZVersion::V2) {
        if (z == 1) {
          abbrev_pending = true;
          abbrev_z = 1;
          continue;
        }
      } else {
        if (z >= 1 && z <= 3) {
          abbrev_pending = true;
          abbrev_z = z;
          continue;
        }
      }

      if (z == 0) {
        emit(32);
        shift = -1;
        continue;
      }

      if (shift_lock) {
        if (z == 2 || z == 3) {
          if (z == 2) {
            shift = (alphabet + 1) % 3;
          } else {
            shift = (alphabet + 2) % 3;
          }
          continue;
        }
        if (z == 4 || z == 5) {
          if (z == 4) {
            alphabet = (alphabet + 1) % 3;
          } else {
            alphabet = (alphabet + 2) % 3;
          }
          shift = -1;
          continue;
        }
      } else {
        if (z == 4) {
          shift = 1;
          continue;
        }
        if (z == 5) {
          shift = 2;
          continue;
        }
      }

      if (z < 6) {
        shift = -1;
        continue;
      }

      const int alpha = (shift >= 0) ? shift : alphabet;
      shift = -1;

      if (alpha == 2 && z == 6) {
        zscii_pending = true;
        zscii_hi = -1;
        continue;
      }

      emit(alphabet_slot(&mem, &hdr, alpha, z - 6));
    }
  }

  return addr;
}

std::string decode_ztext_string(const Memory& mem, const StoryHeader& hdr, Address addr,
                                Address* end_out) {
  std::string s;
  const Address end = decode_ztext(mem, hdr, addr, [&](Word z) {
    if (z == 13) {
      s.push_back('\n');
    } else if (z >= 32 && z < 127) {
      s.push_back(static_cast<char>(z));
    } else if (z != 0) {
      s.push_back('?');
    }
  });
  if (end_out) {
    *end_out = end;
  }
  return s;
}

std::vector<Word> encode_ztext_v3(const std::string& ascii) {
  std::vector<int> zchars;
  auto emit_alpha = [&](int alphabet, char ch) {
    const char* table = (alphabet == 0) ? kA0 : (alphabet == 1) ? kA1 : nullptr;
    if (alphabet == 2) {
      static const char* punct = "0123456789.,!?_#'\"/\\-:()";
      for (int i = 0; punct[i]; ++i) {
        if (punct[i] == ch) {
          zchars.push_back(4);
          (void)i;
        }
      }
    }
    if (table) {
      for (int i = 0; i < 26; ++i) {
        if (table[i] == ch) {
          if (alphabet == 1) {
            zchars.push_back(4);
          } else if (alphabet == 2) {
            zchars.push_back(5);
          }
          zchars.push_back(6 + i);
          return true;
        }
      }
    }
    if (alphabet == 2) {
      static const char* a2 = "0123456789.,!?_#'\"/\\-:()";
      for (int i = 0; a2[i]; ++i) {
        if (a2[i] == ch) {
          zchars.push_back(5);
          zchars.push_back(8 + i);
          return true;
        }
      }
      if (ch == '\n') {
        zchars.push_back(5);
        zchars.push_back(7);
        return true;
      }
    }
    return false;
  };

  for (char ch : ascii) {
    if (ch == ' ') {
      zchars.push_back(0);
      continue;
    }
    if (ch >= 'a' && ch <= 'z') {
      zchars.push_back(6 + (ch - 'a'));
      continue;
    }
    if (ch >= 'A' && ch <= 'Z') {
      zchars.push_back(4);
      zchars.push_back(6 + (ch - 'A'));
      continue;
    }
    if (ch == '\n') {
      zchars.push_back(5);
      zchars.push_back(7);
      continue;
    }
    static const char* a2 = "0123456789.,!?_#'\"/\\-:()";
    bool found = false;
    for (int i = 0; a2[i]; ++i) {
      if (a2[i] == ch) {
        zchars.push_back(5);
        zchars.push_back(8 + i);
        found = true;
        break;
      }
    }
    if (!found) {
      const unsigned u = static_cast<unsigned char>(ch);
      zchars.push_back(5);
      zchars.push_back(6);
      zchars.push_back((u >> 5) & 0x1F);
      zchars.push_back(u & 0x1F);
    }
    (void)emit_alpha;
  }

  while (zchars.size() % 3 != 0) {
    zchars.push_back(5);
  }
  if (zchars.empty()) {
    zchars = {5, 5, 5};
  }

  std::vector<Word> words;
  for (std::size_t i = 0; i < zchars.size(); i += 3) {
    Word w = static_cast<Word>(((zchars[i] & 0x1F) << 10) | ((zchars[i + 1] & 0x1F) << 5) |
                               (zchars[i + 2] & 0x1F));
    if (i + 3 >= zchars.size()) {
      w = static_cast<Word>(w | 0x8000);
    }
    words.push_back(w);
  }
  return words;
}

}  // namespace quendor
