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
constexpr Address kTextBuf = 0x0400;   // dynamic
constexpr Address kParseBuf = 0x0440;  // dynamic
constexpr Address kStream3 = 0x0460;   // dynamic
constexpr Address kStatic = 0x0480;
constexpr Address kHigh = 0x0480;
constexpr Address kDict = 0x0480;      // static
constexpr Address kCode = 0x04C0;
constexpr Address kSize = 0x0600;

std::vector<Byte> make_shell(Byte version) {
  std::vector<Byte> m(kSize, 0);

  write8(m, 0x00, version);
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

  // Default empty dictionary (overwritten by sread fixture).
  write8(m, kDict, 0);
  write8(m, kDict + 1, 4);
  write16(m, kDict + 2, 0);
  return m;
}

std::vector<Byte> make_v3_shell() { return make_shell(3); }

void write_dict_look_comma(std::vector<Byte>& m, ZVersion ver) {
  const int nwords = (static_cast<int>(ver) >= 4) ? 3 : 2;
  const int elen = nwords * 2;
  write8(m, kDict, 1);
  write8(m, kDict + 1, static_cast<Byte>(','));
  write8(m, kDict + 2, static_cast<Byte>(elen));
  write16(m, kDict + 3, 2);

  int nw = 0;
  const auto enc_comma = encode_dictionary_word(",", ver, &nw);
  const auto enc_look = encode_dictionary_word("look", ver, &nw);
  const bool comma_first = [&]() {
    for (int i = 0; i < nwords; ++i) {
      if (enc_comma[static_cast<std::size_t>(i)] != enc_look[static_cast<std::size_t>(i)]) {
        return enc_comma[static_cast<std::size_t>(i)] < enc_look[static_cast<std::size_t>(i)];
      }
    }
    return true;
  }();
  const auto& first = comma_first ? enc_comma : enc_look;
  const auto& second = comma_first ? enc_look : enc_comma;
  Address e = kDict + 5;
  for (const auto* enc : {&first, &second}) {
    for (int i = 0; i < nwords; ++i) {
      write16(m, e, (*enc)[static_cast<std::size_t>(i)]);
      e += 2;
    }
  }
}

void finalize(std::vector<Byte>& m) {
  const Byte ver = m[0];
  int divisor = 2;
  if (ver >= 4 && ver <= 5) {
    divisor = 4;
  } else if (ver >= 6) {
    divisor = 8;
  }
  const Word scaled = static_cast<Word>(m.size() / static_cast<std::size_t>(divisor));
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

  // output_stream Small(3), Large(kStream3) — VAR:19
  write8(m, pc++, 0xF3);
  write8(m, pc++, 0x4F);  // small, large, omit, omit
  write8(m, pc++, 3);
  write16(m, pc, static_cast<Word>(kStream3));
  pc += 2;

  // print "Hi"
  write8(m, pc++, 0xB2);
  const auto hi = encode_ztext_v3("Hi");
  for (Word w : hi) {
    write16(m, pc, w);
    pc += 2;
  }

  // output_stream Large(-3) — must be 16-bit signed (small 0xFD is +253)
  write8(m, pc++, 0xF3);
  write8(m, pc++, 0x3F);  // large, omit...
  write16(m, pc, 0xFFFD);
  pc += 2;

  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_status_v3() {
  auto m = make_v3_shell();
  // G00 = object 1, G01 = 80, G02 = 733; Flags1 bit1 clear = score
  write8(m, 0x01, 0);
  write16(m, kGlobals, 1);
  write16(m, kGlobals + 2, 80);
  write16(m, kGlobals + 4, 733);

  Address pc = kCode;
  write8(m, pc++, 0xBC);  // show_status
  write8(m, pc++, 0xBA);  // quit
  finalize(m);
  return m;
}

std::vector<Byte> make_sread_v3() {
  auto m = make_v3_shell();
  write_dict_look_comma(m, ZVersion::V3);

  // text buffer max 60; parse max 4 words
  write8(m, kTextBuf, 60);
  write8(m, kParseBuf, 4);

  Address pc = kCode;
  // sread Large(text), Large(parse) — VAR:4 = 0xE4
  write8(m, pc++, 0xE4);
  write8(m, pc++, 0x0F);  // large, large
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
  write_dict_look_comma(m, ZVersion::V3);
  write8(m, kTextBuf, 120);  // 120 == 'x'; position 0 would echo this byte
  // V1–4 text: "look, go" + NUL
  const char* text = "look, go";
  for (int i = 0; text[i]; ++i) {
    write8(m, kTextBuf + 1 + i, static_cast<Byte>(text[i]));
  }
  write8(m, kTextBuf + 1 + 8, 0);
  write8(m, kParseBuf, 4);
  Address pc = kCode;
  // VAR tokenise (0xFB) with 2 large operands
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
  write_dict_look_comma(m, ZVersion::V3);
  write8(m, kTextBuf, 60);
  const char* text = "look, go";
  for (int i = 0; text[i]; ++i) {
    write8(m, kTextBuf + 1 + i, static_cast<Byte>(text[i]));
  }
  write8(m, kTextBuf + 1 + 8, 0);
  write8(m, kParseBuf, 4);
  // Pre-seed word records: slot 2 (third word "go") dict addr = 0xBEEF
  write16(m, kParseBuf + 2 + 8, 0xBEEF);
  write8(m, kParseBuf + 2 + 8 + 2, 0xAA);
  write8(m, kParseBuf + 2 + 8 + 3, 0xBB);
  Address pc = kCode;
  // tokenise text, parse, dictionary=0, flag=1
  write8(m, pc++, 0xFB);
  write8(m, pc++, 0x05);  // Large, Large, Small, Small
  write16(m, pc, static_cast<Word>(kTextBuf));
  pc += 2;
  write16(m, pc, static_cast<Word>(kParseBuf));
  pc += 2;
  write8(m, pc++, 0);  // dictionary → main
  write8(m, pc++, 1);  // flag set
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}


std::vector<Byte> make_save_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  // save; branch on true offset 3 → skip quit
  write8(m, pc++, 0xB5);
  write8(m, pc++, 0xC3);  // on-true, 1-byte, offset 3
  write8(m, pc++, 0xBA);  // quit on failure
  // print "S"
  write8(m, pc++, 0xB2);
  const auto words = encode_ztext_v3("S");
  for (Word w : words) {
    write16(m, pc, w);
    pc += 2;
  }
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_save_in_call_v3() {
  auto m = make_v3_shell();
  // Routine at packed addr: byte addr = kCode + 0x20 → packed = (kCode+0x20)/2
  constexpr Address kRoutine = kCode + 0x20;
  const Word packed = static_cast<Word>(kRoutine / 2);

  Address pc = kCode;
  // call routine (VAR:224 / 0xE0) with store to G00
  write8(m, pc++, 0xE0);
  write8(m, pc++, 0x3F);  // Large, omit...
  write16(m, pc, packed);
  pc += 2;
  write8(m, pc++, 16);  // store G00
  write8(m, pc++, 0xBA);  // quit after return

  // Routine: 1 local (init 0), save, rtrue
  Address r = kRoutine;
  write8(m, r++, 1);       // 1 local
  write16(m, r, 0);        // local init
  r += 2;
  write8(m, r++, 0xB5);    // save
  write8(m, r++, 0xC3);    // branch success skip quit
  write8(m, r++, 0xBA);    // quit on save fail
  write8(m, r++, 0xB0);    // rtrue

  finalize(m);
  return m;
}

std::vector<Byte> make_sread_v5() {
  auto m = make_shell(5);
  write_dict_look_comma(m, ZVersion::V5);
  write8(m, kTextBuf, 120);
  write8(m, kParseBuf, 4);
  Address pc = kCode;
  write8(m, pc++, 0xE4);
  write8(m, pc++, 0x0F);
  write16(m, pc, static_cast<Word>(kTextBuf));
  pc += 2;
  write16(m, pc, static_cast<Word>(kParseBuf));
  pc += 2;
  write8(m, pc++, 16);  // V5 read stores the terminator (G00)
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_tokenise_v5() {
  auto m = make_shell(5);
  write_dict_look_comma(m, ZVersion::V5);
  // Max length 120 == 'x'. Text lives at byte 2; a position of 0 would read 'x'.
  write8(m, kTextBuf, 120);
  const char* text = "look, go";
  write8(m, kTextBuf + 1, 8);
  for (int i = 0; text[i]; ++i) {
    write8(m, kTextBuf + 2 + i, static_cast<Byte>(text[i]));
  }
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

std::vector<Byte> make_restore_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  // restore; branch on true over the failure path. Branch byte is kCode+1
  // (0x04C1) — tests that resume a save into this story depend on that.
  write8(m, pc++, 0xB6);
  // Two-byte branch (bit 6 clear) so the offset is not limited to 63.
  const Address branch_byte = pc;
  write8(m, pc++, 0);
  write8(m, pc++, 0);
  const Address fail_at = pc;

  write8(m, pc++, 0xB2);
  const auto nword = encode_ztext_v3("N");
  for (Word w : nword) {
    write16(m, pc, w);
    pc += 2;
  }
  write8(m, pc++, 0xBA);

  const Address success_at = pc;
  const int delta = static_cast<int>(success_at - fail_at);
  const int offset = delta + 2;  // pc = next_pc + offset - 2
  write8(m, branch_byte, static_cast<Byte>(0x80 | ((offset >> 8) & 0x3F)));
  write8(m, branch_byte + 1, static_cast<Byte>(offset & 0xFF));

  write8(m, pc++, 0xB2);
  const auto yword = encode_ztext_v3("Y");
  for (Word w : yword) {
    write16(m, pc, w);
    pc += 2;
  }
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

void emit_random_large(std::vector<Byte>& m, Address& pc, Word operand, Byte store_var) {
  write8(m, pc++, 0xE7);
  write8(m, pc++, 0x3F);  // one large constant
  write16(m, pc, operand);
  pc += 2;
  write8(m, pc++, store_var);
}

void emit_random_var(std::vector<Byte>& m, Address& pc, Byte var, Byte store_var) {
  write8(m, pc++, 0xE7);
  write8(m, pc++, 0xBF);  // one variable
  write8(m, pc++, var);
  write8(m, pc++, store_var);
}

std::vector<Byte> make_random_seq_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  emit_random_large(m, pc, static_cast<Word>(static_cast<std::int16_t>(-4)), 16);  // G00
  for (int i = 0; i < 5; ++i) {
    emit_random_large(m, pc, 4, static_cast<Byte>(17 + i));  // G01..G05
  }
  emit_random_large(m, pc, 0, 22);       // G06 = random 0
  emit_random_large(m, pc, 7, 23);       // G07
  emit_random_large(m, pc, 7, 24);       // G08
  emit_random_large(m, pc, 0x8000, 25);  // G09 = random -32768
  emit_random_large(m, pc, 5, 26);       // G10
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_random_draws_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  for (int i = 0; i < 8; ++i) {
    emit_random_large(m, pc, 4, static_cast<Byte>(16 + i));
  }
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_random_fixed_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  for (int i = 0; i < 6; ++i) {
    emit_random_large(m, pc, 10, static_cast<Byte>(16 + i));
  }
  for (int i = 0; i < 6; ++i) {
    emit_random_large(m, pc, 100, static_cast<Byte>(22 + i));
  }
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_random_hist_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  // Predictable PRNG seed |S|=5000 (>= 1000, so not the 1..S cycle).
  emit_random_large(m, pc, static_cast<Word>(static_cast<std::int16_t>(-5000)), 31);  // G15

  const Address loop = pc;
  // random G01 -> G02
  emit_random_var(m, pc, 17, 18);
  // sub G02, #1 -> G02
  write8(m, pc++, 0xD5);
  write8(m, pc++, 0x9F);
  write8(m, pc++, 18);
  write8(m, pc++, 1);
  write8(m, pc++, 18);
  // loadw $0100, G02 -> G04
  write8(m, pc++, 0xCF);
  write8(m, pc++, 0x2F);
  write16(m, pc, 0x0100);
  pc += 2;
  write8(m, pc++, 18);
  write8(m, pc++, 20);
  // add G04, #1 -> G04
  write8(m, pc++, 0xD4);
  write8(m, pc++, 0x9F);
  write8(m, pc++, 20);
  write8(m, pc++, 1);
  write8(m, pc++, 20);
  // storew $0100, G02, G04
  write8(m, pc++, 0xE1);
  write8(m, pc++, 0x2B);
  write16(m, pc, 0x0100);
  pc += 2;
  write8(m, pc++, 18);
  write8(m, pc++, 20);
  // dec_chk G00, #0 ?loop (branch when the new value is not < 0)
  write8(m, pc++, 0xC4);
  write8(m, pc++, 0x9F);
  write8(m, pc++, 16);
  write8(m, pc++, 0);
  const Address branch_at = pc;
  write8(m, pc++, 0);
  write8(m, pc++, 0);
  const Address next_pc = pc;
  const int offset = static_cast<int>(loop) - static_cast<int>(next_pc) + 2;
  const int enc = offset & 0x3FFF;
  write8(m, branch_at, static_cast<Byte>((enc >> 8) & 0x3F));
  write8(m, branch_at + 1, static_cast<Byte>(enc & 0xFF));
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_random_restore_v3() {
  auto m = make_v3_shell();
  Address pc = kCode;
  emit_random_large(m, pc, static_cast<Word>(static_cast<std::int16_t>(-6)), 16);
  emit_random_large(m, pc, 6, 17);  // G01 = 1
  // restore; branch on true over the failure path
  write8(m, pc++, 0xB6);
  const Address branch_at = pc;
  write8(m, pc++, 0);
  write8(m, pc++, 0);
  const Address fail_at = pc;
  emit_random_large(m, pc, 6, 18);  // G02 continues the sequence
  write8(m, pc++, 0xBA);
  const Address success_at = pc;
  write8(m, pc++, 0xBA);
  const int offset = static_cast<int>(success_at - fail_at) + 2;
  const int enc = offset & 0x3FFF;
  write8(m, branch_at, static_cast<Byte>(0x80 | ((enc >> 8) & 0x3F)));
  write8(m, branch_at + 1, static_cast<Byte>(enc & 0xFF));
  finalize(m);
  return m;
}

// Branch-on-true (1-byte offset 9) skips "store 0; jump" onto "store 1".
void emit_flag_from_branch(std::vector<Byte>& m, Address& pc, Byte result_var) {
  write8(m, pc++, 0xC9);  // on true, short offset 9
  // store result, #0
  write8(m, pc++, 0xCD);
  write8(m, pc++, 0x9F);
  write8(m, pc++, result_var);
  write8(m, pc++, 0);
  // jump over the store-1 (offset 6: next_pc + 6 - 2 = next_pc + 4)
  write8(m, pc++, 0x8C);
  write16(m, pc, 6);
  pc += 2;
  write8(m, pc++, 0xCD);
  write8(m, pc++, 0x9F);
  write8(m, pc++, result_var);
  write8(m, pc++, 1);
}

std::vector<Byte> make_signed_ops_v3() {
  auto m = make_v3_shell();
  write16(m, kGlobals + 10 * 2, 0xFFFF);  // G10 = -1
  write16(m, kGlobals + 11 * 2, 0);
  write16(m, kGlobals + 12 * 2, 0x8000);  // G12 = -32768
  write16(m, kGlobals + 13 * 2, 0x7FFF);
  write16(m, kGlobals + 5 * 2, 0x7FFF);  // G05
  write16(m, kGlobals + 6 * 2, 0);       // G06

  Address pc = kCode;
  // jl G10, G11  (-1 < 0)
  write8(m, pc++, 0x62);
  write8(m, pc++, 0x1A);
  write8(m, pc++, 0x1B);
  emit_flag_from_branch(m, pc, 16);  // G00

  // jg G12, G13  (-32768 > 32767) — false
  write8(m, pc++, 0x63);
  write8(m, pc++, 0x1C);
  write8(m, pc++, 0x1D);
  emit_flag_from_branch(m, pc, 17);  // G01

  // inc_chk G05, #0  — 32767+1 = -32768, not > 0
  write8(m, pc++, 0xC5);
  write8(m, pc++, 0x9F);
  write8(m, pc++, 21);
  write8(m, pc++, 0);
  emit_flag_from_branch(m, pc, 18);  // G02

  // dec_chk G06, #0  — 0-1 = -1 < 0
  write8(m, pc++, 0xC4);
  write8(m, pc++, 0x9F);
  write8(m, pc++, 22);
  write8(m, pc++, 0);
  emit_flag_from_branch(m, pc, 19);  // G03

  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_call_locals_v3() {
  auto m = make_v3_shell();
  constexpr Address kRoutine = kCode + 0x30;
  const Word packed = static_cast<Word>(kRoutine / 2);

  Address pc = kCode;
  // call 0 -> G00
  write8(m, pc++, 0xE0);
  write8(m, pc++, 0x3F);
  write16(m, pc, 0);
  pc += 2;
  write8(m, pc++, 16);
  // call routine -> G01
  write8(m, pc++, 0xE0);
  write8(m, pc++, 0x3F);
  write16(m, pc, packed);
  pc += 2;
  write8(m, pc++, 17);
  // call routine, #7 -> G02
  write8(m, pc++, 0xE0);
  write8(m, pc++, 0x1F);  // large, small
  write16(m, pc, packed);
  pc += 2;
  write8(m, pc++, 7);
  write8(m, pc++, 18);
  write8(m, pc++, 0xBA);

  Address r = kRoutine;
  write8(m, r++, 1);
  write16(m, r, 0x0042);
  r += 2;
  // ret local 0 (variable 1)
  write8(m, r++, 0xAB);
  write8(m, r++, 0x01);
  finalize(m);
  return m;
}

void prepare_score_game(std::vector<Byte>& m) {
  write8(m, kTextBuf, 60);
  write8(m, kParseBuf, 4);
  write16(m, kGlobals, 1);
  write16(m, kGlobals + 2, 10);
  write16(m, kGlobals + 4, 5);
}

void emit_sread_bufs(std::vector<Byte>& m, Address& pc) {
  write8(m, pc++, 0xE4);
  write8(m, pc++, 0x0F);
  write16(m, pc, static_cast<Word>(kTextBuf));
  pc += 2;
  write16(m, pc, static_cast<Word>(kParseBuf));
  pc += 2;
}

void emit_print_text(std::vector<Byte>& m, Address& pc, const char* text) {
  write8(m, pc++, 0xB2);
  for (Word w : encode_ztext_v3(text)) {
    write16(m, pc, w);
    pc += 2;
  }
}

std::vector<Byte> make_score_probe_v3() {
  auto m = make_v3_shell();
  prepare_score_game(m);
  Address pc = kCode;
  // Select stream 4 before the first sread so a leaked probe line would be logged.
  write8(m, pc++, 0xF3);
  write8(m, pc++, 0x7F);
  write8(m, pc++, 4);
  emit_sread_bufs(m, pc);
  emit_print_text(m, pc, "Your score is ten out of a possible ");
  write8(m, pc++, 0xE6);  // print_num 400
  write8(m, pc++, 0x3F);
  write16(m, pc, 400);
  pc += 2;
  write8(m, pc++, 0xBB);  // new_line
  emit_sread_bufs(m, pc);
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_score_probe_nomatch_v3() {
  auto m = make_v3_shell();
  prepare_score_game(m);
  Address pc = kCode;
  emit_sread_bufs(m, pc);
  emit_print_text(m, pc, "You have some points.");
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_score_probe_loop_v3() {
  auto m = make_v3_shell();
  prepare_score_game(m);
  Address pc = kCode;
  emit_sread_bufs(m, pc);
  // jump -1: lands back on this instruction.
  write8(m, pc++, 0x8C);
  write16(m, pc, 0xFFFF);
  finalize(m);
  return m;
}

std::vector<Byte> make_score_probe_quit_v3() {
  auto m = make_v3_shell();
  prepare_score_game(m);
  Address pc = kCode;
  emit_sread_bufs(m, pc);
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_score_probe_save_v3() {
  auto m = make_v3_shell();
  prepare_score_game(m);
  Address pc = kCode;
  emit_sread_bufs(m, pc);
  write8(m, pc++, 0xB5);
  write8(m, pc++, 0xC3);
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

std::vector<Byte> make_score_probe_fatal_v3() {
  auto m = make_v3_shell();
  prepare_score_game(m);
  Address pc = kCode;
  emit_sread_bufs(m, pc);
  write8(m, pc++, 0x17);
  write8(m, pc++, 0x01);
  write8(m, pc++, 0x00);
  finalize(m);
  return m;
}

std::vector<Byte> make_score_probe_rng_v3() {
  auto m = make_v3_shell();
  prepare_score_game(m);
  Address pc = kCode;
  emit_sread_bufs(m, pc);
  emit_random_large(m, pc, 100, 19);  // G03
  emit_print_text(m, pc, "out of a possible ");
  write8(m, pc++, 0xE6);
  write8(m, pc++, 0x3F);
  write16(m, pc, 400);
  pc += 2;
  write8(m, pc++, 0xBA);
  finalize(m);
  return m;
}

}  // namespace quendor::test
