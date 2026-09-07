#include "fixture_v3.hpp"

#include "quendor/dictionary.hpp"
#include "quendor/text.hpp"

#include <cstring>

namespace quendor::test {
namespace {

void write16(std::vector<Byte>& m, Address addr, Word v) {
  m[addr] = static_cast<Byte>((v >> 8) & 0xFF);
  m[addr + 1] = static_cast<Byte>(v & 0xFF);
}

void write8(std::vector<Byte>& m, Address addr, Byte v) { m[addr] = v; }

constexpr Address kGlobals = 0x0040;
constexpr Address kAbbrevs = 0x0220;
constexpr Address kObjTable = 0x02E0;
constexpr Address kTextBuf = 0x0400;
constexpr Address kParseBuf = 0x0440;
constexpr Address kStream3 = 0x0460;
constexpr Address kStatic = 0x0480;
constexpr Address kHigh = 0x0480;
constexpr Address kDict = 0x0480;
constexpr Address kCode = 0x04C0;
constexpr Address kSize = 0x0600;

std::vector<Byte> make_v3_shell() {
  std::vector<Byte> m(kSize, 0);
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

void write_dict_look_comma(std::vector<Byte>& m) {
  write8(m, kDict, 1);
  write8(m, kDict + 1, static_cast<Byte>(','));
  write8(m, kDict + 2, 4);
  write16(m, kDict + 3, 2);
  int nw = 0;
  const auto enc_comma = encode_dictionary_word(",", ZVersion::V3, &nw);
  const auto enc_look = encode_dictionary_word("look", ZVersion::V3, &nw);
  Address e0 = kDict + 5;
  write16(m, e0, enc_comma[0]);
  write16(m, e0 + 2, enc_comma[1]);
  Address e1 = e0 + 4;
  write16(m, e1, enc_look[0]);
  write16(m, e1 + 2, enc_look[1]);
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
  auto m = make_v3_shell();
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
  auto m = make_v3_shell();
  write16(m, kGlobals, 0);
  write16(m, kGlobals + 2, 0);
  Address pc = kCode;
  write8(m, pc++, 0x0D);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0x2A);
  write8(m, pc++, 0xA5);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0x4D);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0x07);
  write8(m, pc++, 0xA5);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0xAE);
  write8(m, pc++, 0x10);
  write8(m, pc++, 0x11);
  write8(m, pc++, 0xE8);
  write8(m, pc++, 0x7F);
  write8(m, pc++, 0x09);
  write8(m, pc++, 0xE9);
  write8(m, pc++, 0xBF);
  write8(m, pc++, 0x12);
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_stream3_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  write8(m, pc++, 0xF3);
  write8(m, pc++, 0x4F);
  write8(m, pc++, 3);
  write16(m, pc, static_cast<Word>(kStream3));
  pc += 2;
  write8(m, pc++, 0xB2);
  const auto hi = encode_ztext_v3("Hi");
  for (Word w : hi) {
    write16(m, pc, w);
    pc += 2;
  }
  write8(m, pc++, 0xF3);
  write8(m, pc++, 0x3F);
  write16(m, pc, 0xFFFD);
  pc += 2;
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_status_v3() {
  auto m = make_v3_shell();
  write8(m, 0x01, 0);
  write16(m, kGlobals, 1);
  write16(m, kGlobals + 2, 80);
  write16(m, kGlobals + 4, 733);
  Address pc = kCode;
  write8(m, pc++, 0xBC);
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_sread_v3() {
  auto m = make_v3_shell();
  write_dict_look_comma(m);
  write8(m, kTextBuf, 60);
  write8(m, kParseBuf, 4);
  Address pc = kCode;
  write8(m, pc++, 0xE4);
  write8(m, pc++, 0x0F);
  write16(m, pc, static_cast<Word>(kTextBuf));
  pc += 2;
  write16(m, pc, static_cast<Word>(kParseBuf));
  pc += 2;
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_tokenise_v3() {
  auto m = make_v3_shell();
  write_dict_look_comma(m);
  write8(m, kTextBuf, 60);
  const char* text = "look, go";
  for (int i = 0; text[i]; ++i) {
    write8(m, kTextBuf + 1 + i, static_cast<Byte>(text[i]));
  }
  write8(m, kTextBuf + 1 + 8, 0);
  write8(m, kParseBuf, 4);
  Address pc = kCode;
  write8(m, pc++, 0xFB);
  write8(m, pc++, 0x0F);
  write16(m, pc, static_cast<Word>(kTextBuf));
  pc += 2;
  write16(m, pc, static_cast<Word>(kParseBuf));
  pc += 2;
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_tokenise_flag_v3() {
  auto m = make_v3_shell();
  write_dict_look_comma(m);
  write8(m, kTextBuf, 60);
  const char* text = "look, go";
  for (int i = 0; text[i]; ++i) {
    write8(m, kTextBuf + 1 + i, static_cast<Byte>(text[i]));
  }
  write8(m, kTextBuf + 1 + 8, 0);
  write8(m, kParseBuf, 4);
  write16(m, kParseBuf + 2 + 8, 0xBEEF);
  write8(m, kParseBuf + 2 + 8 + 2, 0xAA);
  write8(m, kParseBuf + 2 + 8 + 3, 0xBB);
  Address pc = kCode;
  write8(m, pc++, 0xFB);
  write8(m, pc++, 0x05);
  write16(m, pc, static_cast<Word>(kTextBuf));
  pc += 2;
  write16(m, pc, static_cast<Word>(kParseBuf));
  pc += 2;
  write8(m, pc++, 0);
  write8(m, pc++, 1);
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

}  // namespace quendor::test
