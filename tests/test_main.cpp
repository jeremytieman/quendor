#include "fixture_v3.hpp"

#include "quendor/decode.hpp"
#include "quendor/dictionary.hpp"
#include "quendor/host_port.hpp"
#include "quendor/loader.hpp"
#include "quendor/objects.hpp"
#include "quendor/stack.hpp"
#include "quendor/text.hpp"
#include "quendor/vm.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

int g_failures = 0;

void expect(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_failures;
  } else {
    std::printf("ok: %s\n", msg);
  }
}

void test_ztext_hello_words() {
  const auto words = quendor::encode_ztext_v3("Hello");
  expect(!words.empty(), "encode Hello non-empty");

  quendor::Memory mem;
  std::vector<quendor::Byte> img(64 + words.size() * 2, 0);
  img[0] = 3;
  img[0x0E] = 0;
  img[0x0F] = 0x40;
  for (std::size_t i = 0; i < words.size(); ++i) {
    img[64 + i * 2] = static_cast<quendor::Byte>((words[i] >> 8) & 0xFF);
    img[64 + i * 2 + 1] = static_cast<quendor::Byte>(words[i] & 0xFF);
  }
  mem.load_image(std::move(img));
  auto hdr = quendor::parse_header(mem);
  const std::string s = quendor::decode_ztext_string(mem, hdr, 64);
  expect(s == "Hello", "decode Hello roundtrip");
  if (s != "Hello") {
    std::fprintf(stderr, "  got \"%s\" (%zu words)\n", s.c_str(), words.size());
  }
}

void test_ztext_v1_shift_lock_path() {
  quendor::Memory mem;
  std::vector<quendor::Byte> img(66, 0);
  img[0] = 1;
  img[0x0E] = 0;
  img[0x0F] = 0x40;
  img[64] = 0x91;
  img[65] = 0xAE;
  mem.load_image(std::move(img));
  auto hdr = quendor::parse_header(mem);
  const std::string s = quendor::decode_ztext_string(mem, hdr, 64);
  expect(s == "HI", "V1 shift-lock decodes HI");
  if (s != "HI") {
    std::fprintf(stderr, "  got \"%s\"\n", s.c_str());
  }
}

void test_header_load_smoke() {
  auto bytes = quendor::test::make_hello_v3();
  quendor::Memory mem;
  const auto r = quendor::load_story_bytes(mem, bytes);
  expect(r.ok, "load hello v3 ok");
  expect(r.header.version == quendor::ZVersion::V3, "version 3");
  expect(r.header.initial_pc == 0x04C0, "initial pc");
  expect(r.header.static_memory == 0x0480, "static mem");
  expect(r.header.packed_factor() == 2, "packed factor 2");
  expect(r.header.unpack_string(0x10) == 0x20, "unpack string");
}

void test_objects_props() {
  auto bytes = quendor::test::make_hello_v3();
  quendor::Memory mem;
  const auto r = quendor::load_story_bytes(mem, bytes);
  expect(r.ok, "objects fixture load");
  quendor::ObjectTable objs(&mem, &r.header);
  expect(objs.parent(1) == 0, "obj1 parent 0");
  const auto name = quendor::decode_ztext_string(mem, r.header, objs.short_name_addr(1));
  expect(name == "box", "obj1 short name box");
  expect(objs.get_prop(1, 17) == 0x1234, "get_prop 17");
  objs.put_prop(1, 17, 0xABCD);
  expect(objs.get_prop(1, 17) == 0xABCD, "put_prop 17");
  objs.set_attr(1, 0);
  expect(objs.attr(1, 0), "attr 0 set");
  objs.clear_attr(1, 0);
  expect(!objs.attr(1, 0), "attr 0 clear");
}

void test_stack_catch_cookie() {
  quendor::Stack st;
  st.reset();
  expect(st.catch_cookie() == 0, "catch cookie 0");
  quendor::CallFrame f;
  f.num_locals = 1;
  f.locals[0] = 42;
  st.push_frame(f);
  expect(st.catch_cookie() == 1, "catch cookie 1");
  st.push_eval(7);
  expect(st.pop_eval() == 7, "eval push/pop");
  st.push_frame(f);
  expect(st.catch_cookie() == 2, "catch cookie 2");
  st.pop_frame();
  expect(st.catch_cookie() == 1, "catch cookie after pop");
}

void test_vm_run_hello() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_hello_v3(), &err), "vm load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "vm quit");
  expect(host.buffer == "Hello\n", "vm printed Hello");
  if (host.buffer != "Hello\n") {
    std::fprintf(stderr, "  buffer: [%s] err: %s\n", host.buffer.c_str(),
                 vm.last_error().c_str());
  }
}

void test_vm_varnum_operands() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_varnum_v3(), &err), "varnum fixture load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "varnum vm quit");
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  state err: %s\n", vm.last_error().c_str());
  }

  const auto g0 = vm.memory().read16(vm.header().globals + 0);
  const auto g1 = vm.memory().read16(vm.header().globals + 2);
  const auto g2 = vm.memory().read16(vm.header().globals + 4);
  expect(g0 == 8, "G00 after store/inc varnum path");
  expect(g1 == 8, "G01 from load Variable(G00)");
  expect(g2 == 9, "G02 from pull");
  if (g0 != 8 || g1 != 8 || g2 != 9) {
    std::fprintf(stderr, "  G00=%u G01=%u G02=%u\n", g0, g1, g2);
  }
}

void test_decode_print_quit() {
  auto bytes = quendor::test::make_hello_v3();
  quendor::Memory mem;
  const auto r = quendor::load_story_bytes(mem, bytes);
  const auto insn = quendor::decode_instruction(mem, r.header, r.header.initial_pc);
  expect(insn.count == quendor::OpCount::ZeroOP, "print is 0OP");
  expect(insn.opcode == 2, "print opcode");
  expect(insn.text_addr != 0, "embedded text");
}

void test_dict_encode_and_lookup() {
  int nw = 0;
  const auto enc = quendor::encode_dictionary_word("look", quendor::ZVersion::V3, &nw);
  expect(nw == 2, "V3 dict encode is 2 words");
  expect((enc[1] & 0x8000) != 0, "end bit on last dict word");

  auto bytes = quendor::test::make_sread_v3();
  quendor::Memory mem;
  const auto r = quendor::load_story_bytes(mem, bytes);
  expect(r.ok, "sread fixture load for dict");
  const auto dict = quendor::read_dictionary_header(mem, r.header.dictionary);
  expect(dict.num_entries == 2, "dict has 2 entries");
  expect(dict.num_separators == 1, "one separator");

  const quendor::Address found = quendor::dictionary_lookup(mem, dict, enc, nw);
  expect(found != 0, "lookup look");
  const auto enc_comma = quendor::encode_dictionary_word(",", quendor::ZVersion::V3, &nw);
  expect(quendor::dictionary_lookup(mem, dict, enc_comma, nw) != 0, "lookup comma");
  const auto enc_miss = quendor::encode_dictionary_word("xyzzy", quendor::ZVersion::V3, &nw);
  expect(quendor::dictionary_lookup(mem, dict, enc_miss, nw) == 0, "miss xyzzy");
}

void test_stream3_memory() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_stream3_v3(), &err), "stream3 load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "stream3 quit");
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }
  expect(host.buffer.empty(), "stream3 suppresses screen");
  constexpr quendor::Address kStream3 = 0x0460;
  const auto count = vm.memory().read16(kStream3);
  expect(count == 2, "stream3 char count == 2");
  expect(vm.memory().read8(kStream3 + 2) == static_cast<quendor::Byte>('H'), "stream3 'H'");
  expect(vm.memory().read8(kStream3 + 3) == static_cast<quendor::Byte>('i'), "stream3 'i'");
  if (count != 2) {
    std::fprintf(stderr, "  count=%u buffer=[%s]\n", count, host.buffer.c_str());
  }
}

void test_show_status() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_status_v3(), &err), "status load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "status quit");
  expect(host.status_left == "box", "status left short name");
  expect(host.status_right == "80/733", "status right score/turns");
  if (host.status_left != "box" || host.status_right != "80/733") {
    std::fprintf(stderr, "  left=[%s] right=[%s]\n", host.status_left.c_str(),
                 host.status_right.c_str());
  }
}

void test_sread_tokenise() {
  quendor::StringHost host;
  host.input_queue.push_back("Look, GO");
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_sread_v3(), &err), "sread load");
  vm.memory().write16(0x10, 1);

  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "sread quit");
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s state pending?\n", vm.last_error().c_str());
  }

  constexpr quendor::Address kTextBuf = 0x0400;
  constexpr quendor::Address kParseBuf = 0x0440;

  expect(vm.memory().read8(kTextBuf + 1) == static_cast<quendor::Byte>('l'), "text[0]=l");
  expect(vm.memory().read8(kTextBuf + 2) == static_cast<quendor::Byte>('o'), "text[1]=o");
  expect(vm.memory().read8(kTextBuf + 1 + 8) == 0, "zero terminator");

  const auto nwords = vm.memory().read8(kParseBuf + 1);
  expect(nwords == 3, "parsed 3 words");

  const auto w0 = vm.memory().read16(kParseBuf + 2);
  expect(w0 != 0, "word0 dict addr for look");
  expect(vm.memory().read8(kParseBuf + 4) == 4, "look length 4");
  expect(vm.memory().read8(kParseBuf + 5) == 0, "look pos 0");

  expect(vm.memory().read8(kParseBuf + 2 + 4 + 2) == 1, "comma length 1");
  const auto w2dict = vm.memory().read16(kParseBuf + 2 + 8);
  expect(w2dict == 0, "go not in dict -> 0");

  expect(host.transcript.find("look, go") != std::string::npos ||
             host.transcript.find("look, go\n") != std::string::npos ||
             host.transcript == "look, go\n",
         "transcript got input");
  if (host.transcript != "look, go\n") {
    std::fprintf(stderr, "  transcript=[%s] nwords=%u\n", host.transcript.c_str(), nwords);
  }
}

void test_tokenise_opcode() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_tokenise_v3(), &err), "tokenise fixture load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "tokenise quit");
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }

  constexpr quendor::Address kParseBuf = 0x0440;
  const auto nwords = vm.memory().read8(kParseBuf + 1);
  expect(nwords == 3, "tokenise parsed 3 words");

  const auto w0 = vm.memory().read16(kParseBuf + 2);
  expect(w0 != 0, "tokenise look dict addr");
  expect(vm.memory().read8(kParseBuf + 4) == 4, "tokenise look length");
  expect(vm.memory().read8(kParseBuf + 5) == 0, "tokenise look pos");

  expect(vm.memory().read8(kParseBuf + 2 + 4 + 2) == 1, "tokenise comma length");
  const auto w2dict = vm.memory().read16(kParseBuf + 2 + 8);
  expect(w2dict == 0, "tokenise go not in dict -> 0");
}

void test_tokenise_flag_preserves_unknown() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_tokenise_flag_v3(), &err), "tokenise flag load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "tokenise flag quit");
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }

  constexpr quendor::Address kParseBuf = 0x0440;
  expect(vm.memory().read8(kParseBuf + 1) == 3, "flag path word count 3");
  expect(vm.memory().read16(kParseBuf + 2) != 0, "flag path look found");
  expect(vm.memory().read16(kParseBuf + 2 + 8) == 0xBEEF, "flag preserves unknown dict");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 2) == 0xAA, "flag preserves unknown len");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 3) == 0xBB, "flag preserves unknown pos");
}

}  // namespace

int main() {
  test_ztext_hello_words();
  test_ztext_v1_shift_lock_path();
  test_header_load_smoke();
  test_objects_props();
  test_stack_catch_cookie();
  test_decode_print_quit();
  test_vm_run_hello();
  test_vm_varnum_operands();
  test_dict_encode_and_lookup();
  test_stream3_memory();
  test_show_status();
  test_sread_tokenise();
  test_tokenise_opcode();
  test_tokenise_flag_preserves_unknown();
  if (g_failures) {
    std::fprintf(stderr, "%d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("All tests passed.\n");
  return 0;
}
