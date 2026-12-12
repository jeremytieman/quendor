#include "quendor/decode.hpp"
#include "quendor/dictionary.hpp"
#include "quendor/header.hpp"
#include "quendor/host_port.hpp"
#include "quendor/loader.hpp"
#include "quendor/text.hpp"
#include "quendor/unicode.hpp"
#include "quendor/vm.hpp"
#include "quendor/zscii.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_fail = 0;

void expect(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_fail;
  } else {
    std::printf("ok: %s\n", msg);
  }
}

void write16(std::vector<quendor::Byte>& m, quendor::Address addr, quendor::Word v) {
  m[addr] = static_cast<quendor::Byte>((v >> 8) & 0xFF);
  m[addr + 1] = static_cast<quendor::Byte>(v & 0xFF);
}

std::vector<quendor::Byte> minimal_story(quendor::Byte version, std::size_t size) {
  std::vector<quendor::Byte> img(size, 0);
  img[0] = version;
  img[0x04] = 0x00;
  img[0x05] = 0x40;
  img[0x06] = 0x00;
  img[0x07] = 0x40;
  img[0x0E] = 0x00;
  img[0x0F] = 0x40;
  if (size > 0x40) {
    img[0x40] = 0xBA;
  }
  return img;
}

void test_v5_size_and_packed() {
  quendor::StoryHeader v5;
  v5.version = quendor::ZVersion::V5;
  expect(v5.packed_factor() == 4, "V5 packed factor is 4");
  expect(v5.unpack_routine(0x10) == 0x40, "V5 routine packed x4");
  expect(v5.unpack_string(2) == 8, "V5 string packed x4");

  quendor::Memory mem;
  auto v5_max = minimal_story(5, 256 * 1024);
  expect(quendor::load_story_bytes(mem, v5_max).ok, "V5 accepts 256KB");
  auto v5_over = minimal_story(5, 256 * 1024 + 1);
  expect(!quendor::load_story_bytes(mem, std::move(v5_over)).ok, "V5 rejects 256KB+1");

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(minimal_story(5, 128), &err), "Vm accepts a V5 story");
  expect(!vm.load(minimal_story(6, 128), &err), "Vm rejects a V6 story");
  expect(err == "story version not supported", "V6 rejection names the version");
}

void test_v5_header_fields() {
  auto img = minimal_story(5, 256);
  img[0x10] = 0x01;
  img[0x11] = 0xF8;  // bits 3..8 set: pictures, undo, mouse, colour, sound, menus
  write16(img, 0x2E, 0x0080);
  write16(img, 0x34, 0x0090);
  write16(img, 0x36, 0x00A0);
  write16(img, 0x00A0, 3);
  write16(img, 0x00A2, 0);
  write16(img, 0x00A4, 0);
  write16(img, 0x00A6, 0x00B0);
  img[0x2C] = 0xEE;
  img[0x2D] = 0xEF;

  quendor::Memory mem;
  mem.load_image(img);
  const auto hdr = quendor::parse_header(mem);
  expect(hdr.version == quendor::ZVersion::V5, "parsed version is 5");
  expect(hdr.terminating_chars == 0x0080, "terminating table address is $2E");
  expect(hdr.alphabet_table == 0x0090, "alphabet table address is $34");
  expect(hdr.header_ext == 0x00A0, "header extension address is $36");
  expect(quendor::header_extension_word(mem, hdr.header_ext, 0) == 3, "extension word 0 is the count");
  expect(quendor::header_extension_word(mem, hdr.header_ext, 3) == 0x00B0, "extension word 3 is read");
  expect(quendor::header_extension_word(mem, hdr.header_ext, 4) == 0, "a word past the extension is 0");
  expect(quendor::header_extension_word(mem, 0, 1) == 0, "a missing extension reads as 0");

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(img, &err), "V5 header story loads");
  expect(vm.memory().read8(0x2C) == 2, "default background is black");
  expect(vm.memory().read8(0x2D) == 9, "default foreground is white");
  expect(vm.memory().read16(0x22) == 80, "screen width in units matches characters");
  expect(vm.memory().read16(0x24) == 24, "screen height in units matches lines");
  expect(vm.memory().read8(0x26) == 1 && vm.memory().read8(0x27) == 1, "font cell is 1x1");
  expect(vm.memory().read8(0x01) == 0, "colour stays off until the host asks");
  expect((vm.memory().read16(0x10) & 0x01E8) == 0,
         "picture, mouse, colour, sound, and menu requests are cleared");
  expect((vm.memory().read16(0x10) & 0x0010) != 0, "undo request is kept");
  expect(vm.memory().read8(0x32) == 1 && vm.memory().read8(0x33) == 0, "V5 claims Standard 1.0");

  quendor::Vm::V4Header cfg = vm.v4_header();
  cfg.colours = true;
  cfg.undo = true;
  cfg.bold = true;
  cfg.italic = true;
  cfg.fixed_pitch = true;
  cfg.timed_input = true;
  cfg.screen_height_lines = 40;
  cfg.screen_width_chars = 100;
  cfg.default_background = 9;
  cfg.default_foreground = 2;
  vm.memory().write16(0x10, 0x01F8);
  vm.set_v4_header(cfg);
  expect(vm.memory().read8(0x01) == static_cast<quendor::Byte>(0x01 | 0x04 | 0x08 | 0x10 | 0x80),
         "V5 colour, bold, italic, fixed, and timed bits");
  expect((vm.memory().read8(0x01) & 0x22) == 0, "pictures and sound stay off");
  expect((vm.memory().read16(0x10) & 0x0010) != 0, "undo request survives when undo is available");
  expect((vm.memory().read16(0x10) & 0x0040) != 0, "colour request survives when colour is available");
  expect((vm.memory().read16(0x10) & 0x01A8) == 0, "picture, mouse, sound, and menu requests stay clear");
  expect((vm.memory().read16(0x10) & 0x0003) == 0, "transcript and fixed-pitch bits were not set here");
  expect(vm.memory().read8(0x2C) == 9 && vm.memory().read8(0x2D) == 2, "host default colours are written");
  expect(vm.memory().read16(0x22) == 100 && vm.memory().read16(0x24) == 40, "units follow the host screen");

  auto v4 = minimal_story(4, 128);
  v4[0x2C] = 0xAB;
  v4[0x2D] = 0xCD;
  quendor::StringHost v4host;
  quendor::Vm v4vm(v4host);
  expect(v4vm.load(v4, &err), "V4 story still loads");
  expect(v4vm.memory().read8(0x2C) == 0xAB && v4vm.memory().read8(0x2D) == 0xCD,
         "V4 header bytes $2C and $2D are left alone");
  expect(v4vm.memory().read8(0x01) == 0, "V4 capability bits still start clear");
}

void test_custom_alphabet_and_unicode() {
  std::vector<quendor::Byte> img(256, 0);
  img[0] = 5;
  constexpr quendor::Address kAlpha = 0x40;
  for (int i = 0; i < 26; ++i) {
    img[kAlpha + i] = static_cast<quendor::Byte>('A' + i);
    img[kAlpha + 26 + i] = static_cast<quendor::Byte>('a' + i);
    img[kAlpha + 52 + i] = static_cast<quendor::Byte>('X');
  }
  img[kAlpha + 52] = 'Q';
  img[kAlpha + 53] = 'Y';
  write16(img, 0x34, static_cast<quendor::Word>(kAlpha));

  quendor::Memory mem;
  mem.load_image(img);
  auto hdr = quendor::parse_header(mem);
  hdr.alphabet_table = kAlpha;

  // Z-char 6 of A0, then two shifts that print nothing. End bit set.
  const quendor::Word word =
      static_cast<quendor::Word>(0x8000 | (6 << 10) | (5 << 5) | 5);
  write16(img, 0x80, word);
  mem.load_image(img);
  const std::string decoded = quendor::decode_ztext_string(mem, hdr, 0x80);
  expect(decoded == "A", "custom A0 replaces the default lower-case alphabet");

  const quendor::Word newline =
      static_cast<quendor::Word>(0x8000 | (5 << 10) | (7 << 5) | 5);
  write16(img, 0x82, newline);
  mem.load_image(img);
  const std::string nl = quendor::decode_ztext_string(mem, hdr, 0x82);
  expect(nl == "\n", "custom A2 still treats Z-char 7 as newline");

  int nw = 0;
  const auto encoded = quendor::encode_dictionary_word(mem, hdr, "A", &nw);
  expect(nw == 3, "V5 dictionary encoding is still 9 Z-characters");
  expect(encoded[0] == static_cast<quendor::Word>((6 << 10) | (5 << 5) | 5),
         "custom A0 encodes its first letter as Z-char 6");

  const auto lower = quendor::encode_dictionary_word("Look", quendor::ZVersion::V5, &nw);
  quendor::StoryHeader plain;
  plain.version = quendor::ZVersion::V5;
  quendor::Memory empty;
  const auto plain_enc = quendor::encode_dictionary_word(empty, plain, "Look", &nw);
  expect(plain_enc == lower, "default alphabet encoding is unchanged");

  expect(quendor::unicode_for_zscii(mem, hdr, 155) == 0x00E4, "missing Unicode table uses ä");
  expect(quendor::unicode_for_zscii(mem, hdr, 223) == 0x00BF, "default table covers ZSCII 223");
  expect(quendor::unicode_for_zscii(mem, hdr, 224) == 0, "ZSCII 224 is undefined in the default table");
  expect(quendor::zscii_for_unicode(mem, hdr, 0x00E4) == 155, "ä maps back to ZSCII 155");

  constexpr quendor::Address kExt = 0xC0;
  constexpr quendor::Address kUni = 0xC8;
  write16(img, kExt, 3);
  write16(img, kExt + 6, static_cast<quendor::Word>(kUni));
  img[kUni] = 1;
  write16(img, kUni + 1, 0x03B1);
  write16(img, 0x36, static_cast<quendor::Word>(kExt));
  mem.load_image(img);
  hdr = quendor::parse_header(mem);
  expect(quendor::unicode_for_zscii(mem, hdr, 155) == 0x03B1, "custom Unicode table maps ZSCII 155");
  expect(quendor::unicode_for_zscii(mem, hdr, 156) == 0, "a short custom table does not fall through");
  expect(quendor::zscii_for_unicode(mem, hdr, 0x03B1) == 155, "custom Unicode maps back to ZSCII");

  img[0x80] = quendor::kZsciiCursorUp;
  img[0x81] = quendor::kZsciiNewline;
  img[0x82] = quendor::kZsciiTerminatorWildcard;
  img[0x83] = 0;
  write16(img, 0x2E, 0x0080);
  mem.load_image(img);
  const auto terms = quendor::terminating_characters(mem);
  expect(terms.size() == 3, "terminating table stops at the zero byte");
  expect(quendor::is_input_terminator(mem, quendor::kZsciiCursorUp), "listed cursor key terminates");
  expect(quendor::is_input_terminator(mem, quendor::zscii_function_key(0)),
         "wildcard 255 terminates function keys");
  expect(quendor::is_input_terminator(mem, quendor::zscii_keypad_digit(0)),
         "wildcard 255 terminates the keypad");
  expect(quendor::is_input_terminator(mem, quendor::kZsciiMouseSingle),
         "wildcard 255 terminates a mouse click");
  expect(!quendor::is_input_terminator(mem, 155), "wildcard 255 does not swallow extra characters");
  expect(quendor::is_input_terminator(mem, quendor::kZsciiNewline), "newline always terminates");
  expect(quendor::kZsciiCursorUp == 129 && quendor::kZsciiCursorRight == 132, "arrow codes are 129-132");
  expect(quendor::kZsciiFunction12 == 144 && quendor::kZsciiKeypad9 == 154, "function and keypad ranges");
  expect(quendor::kZsciiMenuClick == 252 && quendor::kZsciiMouseDouble == 253, "menu and mouse codes");
}

void test_extended_dispatch_and_v5_locals() {
  auto img = minimal_story(5, 256);
  // EXT:2 log_shift, small 1, small 2, store G00. Next byte is not consumed as an operand.
  img[0x40] = 0xBE;
  img[0x41] = 2;
  img[0x42] = 0x5F;  // small, small, omit, omit
  img[0x43] = 1;
  img[0x44] = 2;
  img[0x45] = 16;
  img[0x46] = 0xBA;
  quendor::Memory mem;
  mem.load_image(img);
  const auto hdr = quendor::parse_header(mem);
  const auto shift = quendor::decode_instruction(mem, hdr, 0x40);
  expect(shift.form == quendor::OpForm::Extended && shift.count == quendor::OpCount::EXT,
         "0xBE decodes as an extended opcode");
  expect(shift.opcode == 2 && shift.operand_count == 2, "log_shift keeps both operands");
  expect(shift.operands[0] == 1 && shift.operands[1] == 2, "log_shift operand bytes");
  expect(shift.has_store && shift.store_var == 16, "log_shift stores");
  expect(shift.next_pc == 0x46, "store byte is consumed and quit is next");

  img[0x50] = 0xBE;
  img[0x51] = 11;  // print_unicode
  img[0x52] = 0x7F;  // small, omit, omit, omit
  img[0x53] = 65;
  img[0x54] = 0xBA;
  mem.load_image(img);
  const auto printed = quendor::decode_instruction(mem, hdr, 0x50);
  expect(printed.opcode == 11 && printed.operand_count == 1 && !printed.has_store,
         "print_unicode does not take a store byte");
  expect(printed.next_pc == 0x54, "the byte after print_unicode is the next opcode");

  img[0x60] = 0xBE;
  img[0x61] = 29;  // buffer_screen, ignored
  img[0x62] = 0xFF;
  img[0x63] = 16;
  img[0x64] = 0xBA;
  // V5 routine at 0x70: one local, no initial word, return that local.
  // Main calls it with argument 0x42 and stores the result, then the EXT above is separate.
  img[0x04] = 0x01;
  img[0x05] = 0x00;  // high memory $100
  img[0x0C] = 0x00;
  img[0x0D] = 0x40;  // globals in dynamic memory
  img[0x0E] = 0x01;
  img[0x0F] = 0x00;  // static $100
  img[0x06] = 0x00;
  img[0x07] = 0x80;
  img[0x70] = 1;
  img[0x71] = 0xAB;  // ret (variable)
  img[0x72] = 1;     // local 1
  img[0x80] = 0xE0;  // call
  img[0x81] = 0x1F;  // large, small
  img[0x82] = 0x00;
  img[0x83] = 0x1C;  // packed 0x70 / 4
  img[0x84] = 0x42;
  img[0x85] = 16;
  img[0x86] = 0xBA;
  mem.load_image(img);
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(img, &err), "extended and call story loads");
  // Point the machine at the ignored extended opcode by running from 0x60 via a fresh image
  // whose initial PC is 0x60. The call test uses PC 0x80, so run that image as loaded.
  expect(vm.run(20) == quendor::RunState::StoppedQuit, "V5 call returns");
  expect(vm.memory().read16(0x40) == 0x42, "V5 local is the argument, with no initial word");

  img[0x06] = 0x00;
  img[0x07] = 0x60;
  quendor::StringHost host2;
  quendor::Vm vm2(host2);
  expect(vm2.load(img, &err), "buffer_screen story loads");
  expect(vm2.run(20) == quendor::RunState::StoppedQuit, "EXT:29 is ignored and does not halt");
  expect(vm2.last_error().empty(), "ignored extended opcode leaves no error");
  expect(vm2.memory().read16(0x40) == 0, "buffer_screen stores 0");
}

}  // namespace

int run_v5_structure_tests() {
  test_v5_size_and_packed();
  test_v5_header_fields();
  test_custom_alphabet_and_unicode();
  test_extended_dispatch_and_v5_locals();
  return g_fail;
}
