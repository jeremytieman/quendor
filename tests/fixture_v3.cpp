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

std::vector<Byte> make_v3_shell(Address code_end_hint) {
  (void)code_end_hint;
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
  return m;
}

void finalize(std::vector<Byte>& m) {
  const Word scaled = static_cast<Word>(m.size() / 2);
  write16(m, 0x1A, scaled);
  Word sum = 0;
  for (Address a = 0x40; a < m.size(); ++a) {
    sum = static_cast<Word>(sum + m[a]);
  }
  write16(m, 0x1C, sum);
}

}  // namespace

std::vector<Byte> make_hello_v3() {
  auto m = make_v3_shell(0);
  constexpr Address kCode = 0x0420;
  Address pc = kCode;
  write8(m, pc++, 0xB2);
  const auto hello = encode_ztext_v3("Hello");
  for (Word w : hello) {
    write16(m, pc, w);
    pc += 2;
  }
  write8(m, pc++, 0xBB);
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_varnum_v3() {
  auto m = make_v3_shell(0);
  constexpr Address kGlobals = 0x0040;
  constexpr Address kCode = 0x0420;

  // G00 starts at 0. If store Variable(G00) wrongly evaluated, destination becomes
  // var 0 (stack) instead of G00.
  write16(m, kGlobals, 0);
  write16(m, kGlobals + 2, 0);

  Address pc = kCode;

  // Long-form store: Variable G00 (#16), Small 42 — bit6=1,bit5=0,op=13 → 0x4D
  // First put 42 via small/small so G00 holds a tempting wrong varnum:
  // store Small 16, Small 42 → 0x0D 0x10 0x2A
  write8(m, pc++, 0x0D);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0x2A);

  // inc Variable G00 → 0xA5 0x10  (must bump G00 to 43, not var 42)
  write8(m, pc++, 0xA5);
  write8(m, pc++, 0x10);

  // Long-form store Variable G00, Small 7 — 0x4D 0x10 0x07 (G00=7)
  write8(m, pc++, 0x4D);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0x07);

  // inc Variable G00 → G00=8
  write8(m, pc++, 0xA5);
  write8(m, pc++, 0x10);

  // load Variable G00 → store to G01 (#17): 1OP load 0xAE 0x10, store byte 0x11
  write8(m, pc++, 0xAE);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0x11);

  // push #9 (VAR push): 0xC8 types=small→0x7F, 0x09
  write8(m, pc++, 0xC8);
  write8(m, pc++, 0x7F);
  write8(m, pc++, 0x09);

  // pull Variable G01 — but G01 already 8 from load; use G02 (#18)
  // pull: 0xC9 0xBF 0x12
  write8(m, pc++, 0xC9);
  write8(m, pc++, 0xBF);
  write8(m, pc++, 0x12);

  // After sequence: G00=8, G01=8 (from load), G02=9 (from pull)
  // Re-run store/inc path expectation in test — also leave G00=8 after last inc.

  write8(m, pc++, 0xBA);  // quit
  finalize(m);
  return m;
}

}  // namespace quendor::test
