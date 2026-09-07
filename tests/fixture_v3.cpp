#include "fixture_v3.hpp"

#include "quendor/text.hpp"

#include <cstring>

namespace quendor::test {
namespace {

void write16(std::vector<Byte>& m, Address addr, Word v) {
  m[addr] = static_cast<Byte>((v >> 8) & 0xFF);
  m[addr + 1] = static_cast<Byte>(v & 0xFF);
}

void write8(std::vector<Byte>& m, Address addr, Byte v) { m[addr] = v; }

}  // namespace

std::vector<Byte> make_hello_v3() {
  constexpr Address kSize = 0x0500;
  std::vector<Byte> m(kSize, 0);

  constexpr Address kGlobals = 0x0040;
  constexpr Address kAbbrevs = 0x0220;
  constexpr Address kObjTable = 0x02E0;
  constexpr Address kDict = 0x0400;
  constexpr Address kStatic = 0x0400;
  constexpr Address kHigh = 0x0400;
  constexpr Address kCode = 0x0420;

  write8(m, 0x00, 3);
  write16(m, 0x02, 1);
  write16(m, 0x04, static_cast<Word>(kHigh));
  write16(m, 0x06, static_cast<Word>(kCode));
  write16(m, 0x08, static_cast<Word>(kDict));
  write16(m, 0x0A, static_cast<Word>(kObjTable));
  write16(m, 0x0C, static_cast<Word>(kGlobals));
  write16(m, 0x0E, static_cast<Word>(kStatic));
  write16(m, 0x10, 0);
  const char* serial = "260906";
  std::memcpy(&m[0x12], serial, 6);
  write16(m, 0x18, static_cast<Word>(kAbbrevs));

  constexpr Address kObj1 = kObjTable + 31 * 2;
  constexpr Address kPropTable = kObj1 + 9;
  write16(m, kObj1 + 7, static_cast<Word>(kPropTable));

  const auto name_words = encode_ztext_v3("box");
  write8(m, kPropTable, static_cast<Byte>(name_words.size()));
  Address p = kPropTable + 1;
  for (Word w : name_words) {
    write16(m, p, w);
    p += 2;
  }
  write8(m, p, 49);
  write16(m, p + 1, 0x1234);
  p += 3;
  write8(m, p, 0);

  write8(m, kDict, 0);
  write8(m, kDict + 1, 4);
  write16(m, kDict + 2, 0);

  Address pc = kCode;
  write8(m, pc++, 0xB2);
  const auto hello = encode_ztext_v3("Hello");
  for (Word w : hello) {
    write16(m, pc, w);
    pc += 2;
  }
  write8(m, pc++, 0xBB);
  write8(m, pc++, 0xBA);

  const Word scaled = static_cast<Word>(kSize / 2);
  write16(m, 0x1A, scaled);
  Word sum = 0;
  for (Address a = 0x40; a < kSize; ++a) {
    sum = static_cast<Word>(sum + m[a]);
  }
  write16(m, 0x1C, sum);

  return m;
}

}  // namespace quendor::test
