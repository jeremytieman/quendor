#include "fixture_v3.hpp"

#include "quendor/dictionary.hpp"
#include "quendor/host_port.hpp"
#include "quendor/loader.hpp"
#include "quendor/objects.hpp"
#include "quendor/vm.hpp"

#include <cstdio>
#include <stdexcept>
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

quendor::StoryHeader header_with_version(quendor::ZVersion ver, quendor::Address obj) {
  quendor::StoryHeader h;
  h.version = ver;
  h.object_table = obj;
  return h;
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

void test_packed_addresses_and_file_length() {
  quendor::StoryHeader v4;
  v4.version = quendor::ZVersion::V4;
  expect(v4.packed_factor() == 4, "V4 packed factor is 4");
  expect(v4.unpack_routine(0x10) == 0x40, "V4 routine packed x4");
  expect(v4.unpack_string(1) == 4, "V4 string packed x4");

  quendor::StoryHeader v3;
  v3.version = quendor::ZVersion::V3;
  expect(v3.packed_factor() == 2, "V3 packed factor stays 2");
  expect(v3.unpack_routine(0x10) == 0x20, "V3 routine packed x2");
  expect(v3.unpack_string(0x10) == 0x20, "V3 string packed x2");

  auto scaled = minimal_story(4, 64);
  write16(scaled, 0x1A, 10);
  quendor::Memory mem;
  mem.load_image(scaled);
  const auto h4 = quendor::parse_header(mem);
  expect(h4.file_length == 40, "V4 file length scales by 4");

  scaled[0] = 3;
  mem.load_image(scaled);
  const auto h3 = quendor::parse_header(mem);
  expect(h3.file_length == 20, "V3 file length scales by 2");
}

void test_story_size_limits() {
  quendor::Memory mem;
  auto v4_mid = minimal_story(4, 128 * 1024 + 1);
  expect(quendor::load_story_bytes(mem, v4_mid).ok, "V4 accepts a story past the V3 128KB cap");

  auto v4_max = minimal_story(4, 256 * 1024);
  expect(quendor::load_story_bytes(mem, std::move(v4_max)).ok, "V4 accepts 256KB");

  auto v4_over = minimal_story(4, 256 * 1024 + 1);
  const auto over = quendor::load_story_bytes(mem, std::move(v4_over));
  expect(!over.ok, "V4 rejects 256KB+1");

  auto v3_max = minimal_story(3, 128 * 1024);
  expect(quendor::load_story_bytes(mem, std::move(v3_max)).ok, "V3 still accepts 128KB");
  auto v3_over = minimal_story(3, 128 * 1024 + 1);
  expect(!quendor::load_story_bytes(mem, std::move(v3_over)).ok, "V3 still rejects 128KB+1");
}

void test_v4_objects_and_properties() {
  constexpr quendor::Address kObj = 0x40;
  constexpr quendor::Address kProps = 0x1200;
  auto img = std::vector<quendor::Byte>(0x1400, 0);
  write16(img, kObj, 0xBEEF);

  const quendor::Address objects = kObj + 63 * 2;
  const quendor::Address obj1 = objects;
  const quendor::Address obj300 = objects + 299 * 14;
  expect(obj300 + 14 < img.size(), "fixture covers object 300");
  write16(img, obj1 + 12, static_cast<quendor::Word>(kProps));
  write16(img, obj300 + 12, static_cast<quendor::Word>(kProps));

  quendor::Address p = kProps;
  img[p++] = 0;
  img[p++] = static_cast<quendor::Byte>(0x00 | 10);
  img[p++] = 0xAB;
  img[p++] = static_cast<quendor::Byte>(0x40 | 9);
  img[p++] = 0x12;
  img[p++] = 0x34;
  img[p++] = static_cast<quendor::Byte>(0x80 | 8);
  img[p++] = static_cast<quendor::Byte>(0x80 | 3);
  img[p++] = 0x01;
  img[p++] = 0x02;
  img[p++] = 0x03;
  img[p++] = static_cast<quendor::Byte>(0x80 | 7);
  img[p++] = static_cast<quendor::Byte>(0x80 | 0);
  const quendor::Address long_data = p;
  for (int i = 0; i < 64; ++i) {
    img[p++] = 0x5A;
  }
  img[p++] = 0;

  quendor::Memory mem;
  mem.load_image(std::move(img));
  const auto hdr = header_with_version(quendor::ZVersion::V4, kObj);
  quendor::ObjectTable objs(&mem, &hdr);

  expect(objs.get_prop(1, 1) == 0xBEEF, "V4 missing property reads the 63-word default");
  expect(objs.get_prop(1, 10) == 0x00AB, "V4 1-byte property is a low byte");
  expect(objs.get_prop(1, 9) == 0x1234, "V4 2-byte property is a word");
  int len = 0;
  const auto data3 = objs.prop_data_addr(1, 8, &len);
  expect(len == 3 && data3 != 0, "V4 two-byte size header length 3");
  expect(objs.get_prop_len(data3) == 3, "get_prop_len sees the second size byte");
  expect(objs.get_prop_len(long_data) == 64, "V4 length 0 in the size byte means 64");
  bool threw = false;
  try {
    (void)objs.get_prop(1, 7);
  } catch (const std::runtime_error&) {
    threw = true;
  }
  expect(threw, "V4 get_prop rejects a 64-byte property");

  objs.put_prop(1, 10, 0xABCD);
  expect(objs.get_prop(1, 10) == 0x00CD, "V4 put_prop length 1 stores the low byte");

  expect(objs.get_next_prop(1, 0) == 10, "V4 first property is the highest number");
  expect(objs.get_next_prop(1, 10) == 9, "V4 next property follows descending order");
  expect(objs.get_next_prop(1, 8) == 7, "V4 next walks a two-byte size header");
  expect(objs.get_next_prop(1, 7) == 0, "V4 property list ends at the zero size byte");

  objs.set_attr(300, 0);
  objs.set_attr(300, 47);
  expect(objs.attr(300, 0), "V4 attribute 0 is the top bit of byte 0");
  expect(objs.attr(300, 47), "V4 attribute 47 is the last of 48");
  expect(mem.read8(obj300 + 5) == 0x01, "attribute 47 lives in the sixth attribute byte");
  objs.clear_attr(300, 47);
  expect(!objs.attr(300, 47), "V4 attribute 47 clears");

  objs.set_parent(1, 300);
  objs.set_sibling(1, 300);
  objs.set_child(1, 300);
  expect(objs.parent(1) == 300, "V4 parent is a word");
  expect(objs.sibling(1) == 300, "V4 sibling is a word");
  expect(objs.child(1) == 300, "V4 child is a word");
  expect(mem.read8(obj1 + 6) == 0x01 && mem.read8(obj1 + 7) == 0x2C, "parent 300 is two bytes");

  objs.insert_obj(300, 1);
  expect(objs.parent(300) == 1 && objs.child(1) == 300, "insert_obj links a 2-byte object number");
  objs.insert_obj(2, 1);
  expect(objs.child(1) == 2 && objs.sibling(2) == 300, "insert_obj keeps the old child as sibling");
  objs.remove_obj(2);
  expect(objs.parent(2) == 0 && objs.child(1) == 300, "remove_obj unlinks a 2-byte sibling");
}

void test_v3_object_regression() {
  auto bytes = quendor::test::make_hello_v3();
  quendor::Memory mem;
  const auto loaded = quendor::load_story_bytes(mem, bytes);
  expect(loaded.ok, "V3 object fixture still loads");
  quendor::ObjectTable objs(&mem, &loaded.header);
  expect(objs.get_prop(1, 17) == 0x1234, "V3 get_prop still reads a 9-byte object");
  objs.set_parent(1, 0x0102);
  expect(objs.parent(1) == 0x02, "V3 parent stays a single byte");
  objs.set_attr(1, 31);
  expect(objs.attr(1, 31), "V3 attribute 31 still fits in four attribute bytes");
  objs.clear_attr(1, 31);
  expect(!objs.attr(1, 31), "V3 attribute 31 clears");
}

void test_v4_dictionary() {
  int nw = 0;
  const auto look = quendor::encode_dictionary_word("look", quendor::ZVersion::V4, &nw);
  expect(nw == 3, "V4 dictionary word is 3 words / 6 bytes");
  expect((look[2] & 0x8000) != 0, "V4 end bit sits on the third word");
  expect((look[2] & 0x7FFF) == static_cast<quendor::Word>((5 << 10) | (5 << 5) | 5),
         "V4 short word is padded with Z-character 5");
  const auto full = quendor::encode_dictionary_word("encyclope", quendor::ZVersion::V4, &nw);
  const auto longer = quendor::encode_dictionary_word("encyclopedia", quendor::ZVersion::V4, &nw);
  expect(full == longer, "V4 encoding keeps nine Z-characters");

  const auto v3 = quendor::encode_dictionary_word("look", quendor::ZVersion::V3, &nw);
  expect(nw == 2, "V3 dictionary word stays 2 words / 4 bytes");
  expect((v3[1] & 0x8000) != 0 && v3[2] == 0, "V3 end bit stays on the second word");

  constexpr quendor::Address kDict = 0x80;
  auto img = minimal_story(4, 256);
  const int nwords = 3;
  const auto enc_comma = quendor::encode_dictionary_word(",", quendor::ZVersion::V4, &nw);
  const auto enc_look = look;
  const bool comma_first = [&]() {
    for (int i = 0; i < nwords; ++i) {
      if (enc_comma[static_cast<std::size_t>(i)] != enc_look[static_cast<std::size_t>(i)]) {
        return enc_comma[static_cast<std::size_t>(i)] < enc_look[static_cast<std::size_t>(i)];
      }
    }
    return true;
  }();
  img[kDict] = 1;
  img[kDict + 1] = static_cast<quendor::Byte>(',');
  img[kDict + 2] = 6;
  write16(img, kDict + 3, 2);
  quendor::Address e = kDict + 5;
  for (const auto* enc : {comma_first ? &enc_comma : &enc_look, comma_first ? &enc_look : &enc_comma}) {
    for (int i = 0; i < nwords; ++i) {
      write16(img, e, (*enc)[static_cast<std::size_t>(i)]);
      e += 2;
    }
  }
  write16(img, 0x08, static_cast<quendor::Word>(kDict));

  quendor::Memory mem;
  mem.load_image(img);
  const auto hdr = quendor::parse_header(mem);
  const auto dict = quendor::read_dictionary_header(mem, kDict);
  expect(dict.entry_length == 6, "V4 dictionary entry is at least 6 bytes");
  expect(dict.num_entries == 2, "V4 dictionary entry count");
  expect(quendor::dictionary_lookup(mem, dict, enc_look, 3) != 0, "V4 lookup finds a 6-byte entry");
  const auto tokens = quendor::lexical_analyse(mem, hdr, kDict, "look,go", 1);
  expect(tokens.size() == 3, "V4 lexical split keeps the separator");
  expect(tokens[0].dict_addr != 0 && tokens[1].dict_addr != 0 && tokens[2].dict_addr == 0,
         "V4 lookup hits look and comma and misses go");
  expect(tokens[0].text_pos == 1 && tokens[1].text_pos == 5, "V4 token positions start at buffer byte 1");

  auto v3_story = quendor::test::make_sread_v3();
  quendor::Memory v3mem;
  const auto v3load = quendor::load_story_bytes(v3mem, v3_story);
  expect(v3load.ok, "V3 dictionary fixture still loads");
  const auto v3dict = quendor::read_dictionary_header(v3mem, v3load.header.dictionary);
  expect(v3dict.entry_length == 4, "V3 dictionary entry stays 4 bytes");
}

void test_v4_header_fields() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(minimal_story(4, 128), &err), "V4 header story loads");
  expect(vm.memory().read8(0x1E) == 6, "default interpreter number is 6");
  expect(vm.memory().read8(0x1F) == 1, "default interpreter version is 1");
  expect(vm.memory().read8(0x20) == 24, "default screen height is 24 lines");
  expect(vm.memory().read8(0x21) == 80, "default screen width is 80 characters");
  expect(vm.memory().read8(0x01) == 0, "V4 capability bits start clear");
  expect(vm.memory().read8(0x32) == 0 && vm.memory().read8(0x33) == 0,
         "revision stays 0.0 until 1.1 behaviours exist");

  quendor::Vm::V4Header cfg;
  cfg.interpreter_number = 6;
  cfg.interpreter_version = 4;
  cfg.screen_height_lines = 255;
  cfg.screen_width_chars = 60;
  cfg.bold = true;
  cfg.italic = true;
  cfg.fixed_pitch = true;
  cfg.timed_input = true;
  vm.set_v4_header(cfg);
  expect(vm.memory().read8(0x1E) == 6, "interpreter number writes $1E");
  expect(vm.memory().read8(0x1F) == 4, "interpreter version writes $1F");
  expect(vm.memory().read8(0x20) == 255, "infinite height writes 255");
  expect(vm.memory().read8(0x21) == 60, "width writes $21");
  expect(vm.memory().read8(0x01) == static_cast<quendor::Byte>(0x04 | 0x08 | 0x10 | 0x80),
         "V4 flags are bold, italic, fixed-pitch, and timed input");

  vm.memory().write8(0x1E, 0);
  vm.memory().write8(0x01, 0xFF);
  vm.restart();
  expect(vm.memory().read8(0x1E) == 6, "restart rewrites the interpreter number");
  expect(vm.memory().read8(0x01) == static_cast<quendor::Byte>(0x04 | 0x08 | 0x10 | 0x80),
         "restart rewrites V4 capability bits");
  expect(vm.memory().read8(0x20) == 255, "restart keeps the host screen height");

  quendor::StringHost v3host;
  quendor::Vm v3(v3host);
  auto story = quendor::test::make_hello_v3();
  story[0x01] = 0x02;
  story[0x1E] = 0x11;
  story[0x1F] = 0x22;
  story[0x20] = 0x33;
  story[0x21] = 0x44;
  expect(v3.load(story, &err), "V3 header regression loads");
  expect(v3.memory().read8(0x01) == 0x02, "V3 flags 1 are not rewritten as V4 capabilities");
  expect(v3.memory().read8(0x1E) == 0x11 && v3.memory().read8(0x21) == 0x44,
         "V3 leaves $1E-$21 alone");
  v3.set_v4_header(cfg);
  expect(v3.memory().read8(0x01) == 0x02, "set_v4_header does not touch a V3 story");
  expect(v3.memory().read8(0x20) == 0x33, "set_v4_header does not write a V3 screen size");

  const auto st = vm.run(10);
  expect(st == quendor::RunState::StoppedQuit, "V4 quit still runs");
}

}  // namespace

int run_v4_structure_tests() {
  test_packed_addresses_and_file_length();
  test_story_size_limits();
  test_v4_objects_and_properties();
  test_v3_object_regression();
  test_v4_dictionary();
  test_v4_header_fields();
  return g_fail;
}
