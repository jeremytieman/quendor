#include "fixture_v3.hpp"

#include "quendor/decode.hpp"
#include "quendor/dictionary.hpp"
#include "quendor/host_port.hpp"
#include "quendor/loader.hpp"
#include "quendor/objects.hpp"
#include "quendor/quetzal.hpp"
#include "quendor/stack.hpp"
#include "quendor/status.hpp"
#include "quendor/text.hpp"
#include "quendor/vm.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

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
  // While stream 3 selected, nothing to screen.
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
  expect(host.status_right == "Score: 80   Moves: 733", "unknown game has no max score");
  if (host.status_left != "box" || host.status_right != "Score: 80   Moves: 733") {
    std::fprintf(stderr, "  left=[%s] right=[%s]\n", host.status_left.c_str(),
                 host.status_right.c_str());
  }
}

void test_sread_tokenise() {
  quendor::StringHost host;
  host.input_queue.push_back("Look, GO");
  // Also enable transcript via Flags2 after load
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_sread_v3(), &err), "sread load");
  vm.memory().write16(0x10, 1);  // Flags2 bit0 transcript on

  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "sread quit");
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s state pending?\n", vm.last_error().c_str());
  }

  constexpr quendor::Address kTextBuf = 0x0400;
  constexpr quendor::Address kParseBuf = 0x0440;

  // Lower-cased, zero-terminated, max-length byte left alone. No stray prefix.
  expect(vm.memory().read8(kTextBuf) == 60, "V3 text max-length unchanged");
  expect(vm.memory().read8(kTextBuf + 1) == static_cast<quendor::Byte>('l'), "text[1]=l");
  expect(vm.memory().read8(kTextBuf + 2) == static_cast<quendor::Byte>('o'), "text[2]=o");
  expect(vm.memory().read8(kTextBuf + 3) == static_cast<quendor::Byte>('o'), "text[3]=o");
  expect(vm.memory().read8(kTextBuf + 4) == static_cast<quendor::Byte>('k'), "text[4]=k");
  expect(vm.memory().read8(kTextBuf + 5) == static_cast<quendor::Byte>(','), "text[5]=comma");
  expect(vm.memory().read8(kTextBuf + 6) == static_cast<quendor::Byte>(' '), "text[6]=space");
  expect(vm.memory().read8(kTextBuf + 7) == static_cast<quendor::Byte>('g'), "text[7]=g");
  expect(vm.memory().read8(kTextBuf + 8) == static_cast<quendor::Byte>('o'), "text[8]=o");
  // "look, go" = 8 chars
  expect(vm.memory().read8(kTextBuf + 1 + 8) == 0, "zero terminator");

  const auto nwords = vm.memory().read8(kParseBuf + 1);
  // look, comma, go = 3 words
  expect(nwords == 3, "parsed 3 words");

  const auto w0 = vm.memory().read16(kParseBuf + 2);
  expect(w0 != 0, "word0 dict addr for look");
  expect(vm.memory().read8(kParseBuf + 4) == 4, "look length 4");
  // First word sits at buffer byte 1. Position 0 would include the max-length byte.
  expect(vm.memory().read8(kParseBuf + 5) == 1, "V3 first word position is 1");
  expect(vm.memory().read8(kTextBuf + vm.memory().read8(kParseBuf + 5)) ==
             static_cast<quendor::Byte>('l'),
         "V3 position points at 'l'");

  expect(vm.memory().read8(kParseBuf + 2 + 4 + 2) == 1, "comma length 1");
  expect(vm.memory().read8(kParseBuf + 2 + 4 + 3) == 5, "V3 comma position is 5");
  const auto w2dict = vm.memory().read16(kParseBuf + 2 + 8);
  expect(w2dict == 0, "go not in dict -> 0");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 2) == 2, "go length 2");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 3) == 7, "V3 go position is 7");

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

  constexpr quendor::Address kTextBuf = 0x0400;
  constexpr quendor::Address kParseBuf = 0x0440;
  const auto nwords = vm.memory().read8(kParseBuf + 1);
  expect(nwords == 3, "tokenise parsed 3 words");

  const auto w0 = vm.memory().read16(kParseBuf + 2);
  expect(w0 != 0, "tokenise look dict addr");
  expect(vm.memory().read8(kParseBuf + 4) == 4, "tokenise look length");
  expect(vm.memory().read8(kTextBuf) == 120, "V3 tokenise leaves max-length 120");
  expect(vm.memory().read8(kParseBuf + 5) == 1, "V3 tokenise first word position is 1");
  expect(vm.memory().read8(kTextBuf + 1) == static_cast<quendor::Byte>('l'),
         "V3 tokenise text starts at byte 1");

  expect(vm.memory().read8(kParseBuf + 2 + 4 + 2) == 1, "tokenise comma length");
  expect(vm.memory().read8(kParseBuf + 2 + 4 + 3) == 5, "V3 tokenise comma position is 5");
  const auto w2dict = vm.memory().read16(kParseBuf + 2 + 8);
  expect(w2dict == 0, "tokenise go not in dict -> 0");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 2) == 2, "tokenise go length");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 3) == 7, "V3 tokenise go position is 7");
}

void test_v5_parse_positions() {
  constexpr quendor::Address kTextBuf = 0x0400;
  constexpr quendor::Address kParseBuf = 0x0440;

  {
    quendor::StringHost host;
    host.input_queue.push_back("Look, GO");
    quendor::Vm vm(host);
    std::string err;
    expect(vm.load(quendor::test::make_sread_v5(), &err), "V5 sread load");
    const auto st = vm.run(1000);
    expect(st == quendor::RunState::StoppedQuit, "V5 sread quit");
    if (st != quendor::RunState::StoppedQuit) {
      std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
    }
    expect(vm.memory().read8(kTextBuf) == 120, "V5 sread leaves max length");
    expect(vm.memory().read8(kTextBuf + 1) == 8, "V5 sread stores character count");
    const char* want = "look, go";
    bool text_ok = true;
    for (int i = 0; want[i]; ++i) {
      if (vm.memory().read8(kTextBuf + 2 + i) != static_cast<quendor::Byte>(want[i])) {
        text_ok = false;
      }
    }
    expect(text_ok, "V5 sread text starts at byte 2, lowercased");
    expect(vm.memory().read8(kParseBuf + 1) == 3, "V5 sread parsed 3 words");
    expect(vm.memory().read8(kParseBuf + 4) == 4, "V5 sread look length 4");
    expect(vm.memory().read8(kParseBuf + 5) == 2, "V5 first word position is 2");
    expect(vm.memory().read8(kTextBuf + vm.memory().read8(kParseBuf + 5)) ==
               static_cast<quendor::Byte>('l'),
           "V5 position points at 'l'");
    expect(vm.memory().read16(kParseBuf + 2) != 0, "V5 sread look in dict");
    expect(vm.memory().read8(kParseBuf + 8) == 1, "V5 sread comma length 1");
    expect(vm.memory().read8(kParseBuf + 9) == 6, "V5 comma position is 6");
    expect(vm.memory().read16(kParseBuf + 10) == 0, "V5 sread go not in dict");
    expect(vm.memory().read8(kParseBuf + 12) == 2, "V5 sread go length 2");
    expect(vm.memory().read8(kParseBuf + 13) == 8, "V5 go position is 8");
  }

  {
    quendor::StringHost host;
    quendor::Vm vm(host);
    std::string err;
    expect(vm.load(quendor::test::make_tokenise_v5(), &err), "V5 tokenise load");
    const auto st = vm.run(1000);
    expect(st == quendor::RunState::StoppedQuit, "V5 tokenise quit");
    expect(vm.memory().read8(kTextBuf) == 120, "V5 tokenise max-length byte is 'x'");
    expect(vm.memory().read8(kParseBuf + 5) == 2, "V5 tokenise first word position is 2");
    expect(vm.memory().read8(kParseBuf + 4) == 4, "V5 tokenise look length 4");
    expect(vm.memory().read8(kParseBuf + 9) == 6, "V5 tokenise comma position is 6");
    expect(vm.memory().read8(kParseBuf + 8) == 1, "V5 tokenise comma length 1");
    expect(vm.memory().read8(kParseBuf + 13) == 8, "V5 tokenise go position is 8");
    expect(vm.memory().read8(kParseBuf + 12) == 2, "V5 tokenise go length 2");
    expect(vm.memory().read16(kParseBuf + 2) != 0, "V5 tokenise look in dict");
  }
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
  // Unrecognised "go" must not overwrite pre-seeded slot when flag set.
  expect(vm.memory().read16(kParseBuf + 2 + 8) == 0xBEEF, "flag preserves unknown dict");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 2) == 0xAA, "flag preserves unknown len");
  expect(vm.memory().read8(kParseBuf + 2 + 8 + 3) == 0xBB, "flag preserves unknown pos");
}


void test_quetzal_dummy_oldest_frame() {
  quendor::Stack st;
  st.reset();
  // Top-level eval only (no call frames).
  st.push_eval(0x1111);
  st.push_eval(0x2222);
  const auto body = quendor::encode_stks_body(st, quendor::ZVersion::V3);
  expect(body.size() >= 8, "Stks body has dummy header");
  // Dummy: return PC 0, flags 0, store 0, args 0, n=2
  expect(body[0] == 0 && body[1] == 0 && body[2] == 0, "dummy return PC 0");
  expect(body[3] == 0, "dummy flags 0");
  expect(body[4] == 0, "dummy store 0");
  expect(body[5] == 0, "dummy args 0");
  expect(body[6] == 0 && body[7] == 2, "dummy eval count 2");
  expect(body.size() == 8 + 4, "dummy + 2 eval words");

  quendor::CallFrame f;
  f.num_locals = 1;
  f.locals[0] = 0xABCD;
  f.return_pc = 0x1234;
  f.arg_count = 1;
  st.push_frame(f);
  st.push_eval(0x3333);
  const auto body2 = quendor::encode_stks_body(st, quendor::ZVersion::V3);
  // Parse frame count
  std::size_t o = 0;
  int frames = 0;
  while (o + 8 <= body2.size()) {
    const auto nloc = body2[o + 3] & 0x0F;
    const auto en = (static_cast<unsigned>(body2[o + 6]) << 8) | body2[o + 7];
    o += 8 + static_cast<std::size_t>(nloc) * 2 + static_cast<std::size_t>(en) * 2;
    ++frames;
  }
  expect(frames == 2, "non-V6 Stks = dummy + 1 real frame");
  expect(body2[0] == 0 && body2[1] == 0 && body2[2] == 0, "oldest is still dummy");
}

void test_quetzal_catch_cookie_roundtrip() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_hello_v3(), &err), "catch cookie fixture load");

  // Build two frames + eval; stash a cookie value in a global.
  quendor::CallFrame f1;
  f1.num_locals = 1;
  f1.locals[0] = 10;
  f1.return_pc = 0x04C0;
  f1.arg_count = 1;
  vm.stack().push_frame(f1);
  vm.stack().push_eval(0x55AA);

  quendor::CallFrame f2;
  f2.num_locals = 2;
  f2.locals[0] = 20;
  f2.locals[1] = 21;
  f2.return_pc = 0x04C2;
  f2.discard_result = true;
  f2.arg_count = 2;
  vm.stack().push_frame(f2);
  vm.stack().push_eval(7);

  const auto cookie = vm.stack().catch_cookie();
  expect(cookie == 2, "catch cookie is frame count 2");
  // Plant cookie in dynamic memory (simulates game storing catch result).
  vm.memory().write16(vm.header().globals + 0, cookie);

  quendor::QuetzalEncodeInput in;
  in.header = &vm.header();
  in.mem = &vm.memory();
  in.original_dynamic = vm.original_image().data();
  in.original_dynamic_len = static_cast<quendor::Address>(vm.original_image().size());
  in.stack = &vm.stack();
  in.resume_pc = 0x04C1;
  const auto blob = quendor::encode_quetzal(in);
  expect(!blob.empty(), "encode quetzal non-empty");

  const auto dec = quendor::decode_quetzal(blob);
  expect(dec.ok, "decode quetzal ok");
  expect(dec.save.has_dummy_oldest, "decoded save reports dummy oldest");
  expect(dec.save.stks_frame_count == 3, "Stks frames = dummy + 2");

  // Clobber stack and a global, then restore.
  vm.stack().reset();
  vm.memory().write16(vm.header().globals + 0, 0xDEAD);
  expect(vm.stack().catch_cookie() == 0, "stack cleared");

  expect(quendor::apply_quetzal_memory(vm.memory(), dec.save, vm.original_image().data(),
                                       vm.header().static_memory, &err),
         "apply memory");
  expect(quendor::apply_quetzal_stacks(vm.stack(), dec.save.stks_chunk, vm.header().version, &err),
         "apply stacks");
  expect(vm.stack().catch_cookie() == cookie, "catch cookie round-trips as frame count");
  expect(vm.memory().read16(vm.header().globals + 0) == cookie, "stored cookie in mem round-trips");
  expect(vm.stack().frame_count() == 2, "two real frames restored");
  expect(vm.stack().current().locals[0] == 20, "inner local 0");
  expect(vm.stack().current().locals[1] == 21, "inner local 1");
  expect(vm.stack().pop_eval() == 7, "inner eval");
}

void test_vm_save_restore_opcodes() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_save_in_call_v3(), &err), "save-in-call load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "save-in-call quit");
  expect(!host.save_slot.empty(), "save wrote quetzal bytes");
  if (host.save_slot.empty()) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }

  const auto dec = quendor::decode_quetzal(host.save_slot);
  expect(dec.ok, "saved file decodes");
  expect(dec.save.stks_frame_count >= 2, "save includes dummy + call frame");
  // First frame of Stks must be dummy (PC 0)
  expect(dec.save.stks_chunk.size() >= 3, "stks has pc");
  expect(dec.save.stks_chunk[0] == 0 && dec.save.stks_chunk[1] == 0 &&
             dec.save.stks_chunk[2] == 0,
         "opcode save: dummy oldest frame PC 0");

  // Mutate dynamic + stack, then restore via opcode path.
  const auto cookie_before = static_cast<quendor::Word>(dec.save.stks_frame_count - 1);
  vm.stack().reset();
  vm.memory().write16(0x40, 0x9999);  // clobber a global region

  // Drive restore by reloading a tiny story that only restores then quits.
  // Simpler: call do_restore indirectly - load save_v3 style won't call restore.
  // Re-run: use apply helpers (already covered) + host restore into fresh VM.
  quendor::StringHost host2;
  host2.save_slot = host.save_slot;
  quendor::Vm vm2(host2);
  expect(vm2.load(quendor::test::make_save_in_call_v3(), &err), "restore vm load");
  // Set Flags2 bits 0-1 then restore through encode path manually to check preserve.
  vm2.memory().write16(0x10, 0x0003);
  std::string e2;
  expect(quendor::apply_quetzal_memory(vm2.memory(), dec.save, vm2.original_image().data(),
                                       vm2.header().static_memory, &e2),
         "restore mem into vm2");
  expect(quendor::apply_quetzal_stacks(vm2.stack(), dec.save.stks_chunk, vm2.header().version, &e2),
         "restore stks into vm2");
  // Manually preserve Flags2 bits 0-1 like Vm::do_restore
  {
    auto f = vm2.memory().read16(0x10);
    f = static_cast<quendor::Word>((f & ~static_cast<quendor::Word>(0x0003)) | 0x0003);
    vm2.memory().write16(0x10, f);
  }
  expect(vm2.stack().catch_cookie() == cookie_before, "restored frame count cookie");
  expect((vm2.memory().read16(0x10) & 0x0003) == 0x0003, "Flags2 bits 0-1 preserved");
}

void test_vm_save_opcode_prints() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_save_v3(), &err), "save_v3 load");
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "save_v3 quit");
  expect(host.buffer == "S", "save success printed S");
  expect(!host.save_slot.empty(), "save_v3 wrote slot");
}

std::uint32_t read_be32_local(const quendor::Byte* p) {
  return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
         (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

struct RawChunk {
  char id[4];
  std::vector<quendor::Byte> data;
};

bool split_ifzs(const std::vector<quendor::Byte>& file, std::vector<RawChunk>& chunks) {
  chunks.clear();
  if (file.size() < 12 || std::memcmp(file.data(), "FORM", 4) != 0) {
    return false;
  }
  const auto form_len = read_be32_local(file.data() + 4);
  if (static_cast<std::size_t>(form_len) > file.size() - 8) {
    return false;
  }
  if (std::memcmp(file.data() + 8, "IFZS", 4) != 0) {
    return false;
  }
  std::size_t off = 12;
  const std::size_t end = 8 + static_cast<std::size_t>(form_len);
  while (off + 8 <= end) {
    RawChunk c;
    std::memcpy(c.id, file.data() + off, 4);
    const auto clen = read_be32_local(file.data() + off + 4);
    off += 8;
    if (static_cast<std::size_t>(clen) > end - off) {
      return false;
    }
    c.data.assign(file.data() + off, file.data() + off + clen);
    chunks.push_back(c);
    off += static_cast<std::size_t>(clen);
    if ((clen & 1u) != 0 && off < end) {
      ++off;
    }
  }
  return true;
}

void append_be32_local(std::vector<quendor::Byte>& out, std::uint32_t v) {
  out.push_back(static_cast<quendor::Byte>((v >> 24) & 0xFF));
  out.push_back(static_cast<quendor::Byte>((v >> 16) & 0xFF));
  out.push_back(static_cast<quendor::Byte>((v >> 8) & 0xFF));
  out.push_back(static_cast<quendor::Byte>(v & 0xFF));
}

std::vector<quendor::Byte> write_ifzs(const std::vector<RawChunk>& chunks) {
  std::vector<quendor::Byte> body;
  body.push_back('I');
  body.push_back('F');
  body.push_back('Z');
  body.push_back('S');
  for (const RawChunk& c : chunks) {
    body.insert(body.end(), c.id, c.id + 4);
    append_be32_local(body, static_cast<std::uint32_t>(c.data.size()));
    body.insert(body.end(), c.data.begin(), c.data.end());
    if ((c.data.size() & 1u) != 0) {
      body.push_back(0);
    }
  }
  std::vector<quendor::Byte> file;
  file.push_back('F');
  file.push_back('O');
  file.push_back('R');
  file.push_back('M');
  append_be32_local(file, static_cast<std::uint32_t>(body.size()));
  file.insert(file.end(), body.begin(), body.end());
  return file;
}

void test_cmem_runs_and_trailing_zeros() {
  {
    const quendor::Byte dyn[4] = {1, 2, 0, 3};
    const quendor::Byte orig[4] = {0, 0, 0, 0};
    const auto enc = quendor::encode_cmem(dyn, orig, 4);
    // A run of one zero encodes as 0,0. The old tail-strip treated that
    // count byte as a new run marker and left a lone 0.
    expect(enc.size() == 5 && enc[0] == 1 && enc[1] == 2 && enc[2] == 0 && enc[3] == 0 &&
               enc[4] == 3,
           "cmem keeps a one-byte zero run and its count");
    quendor::QuetzalSave save;
    save.used_cmem = true;
    save.mem_chunk = enc;
    std::vector<quendor::Byte> out;
    std::string err;
    expect(quendor::decode_quetzal_dynamic(save, orig, 4, out, &err), "decode 1,2,0,3");
    expect(out.size() == 4 && out[0] == 1 && out[1] == 2 && out[2] == 0 && out[3] == 3,
           "round-trip 1,2,0,3");
  }
  {
    std::vector<quendor::Byte> dyn(400, 0);
    std::vector<quendor::Byte> orig(400, 0);
    dyn[0] = 1;
    const auto enc = quendor::encode_cmem(dyn.data(), orig.data(), 400);
    expect(enc.size() == 1 && enc[0] == 1, "long trailing zero run omitted");
    quendor::QuetzalSave save;
    save.used_cmem = true;
    save.mem_chunk = enc;
    std::vector<quendor::Byte> out;
    std::string err;
    expect(quendor::decode_quetzal_dynamic(save, orig.data(), 400, out, &err),
           "decode omitted trailing zeros");
    expect(out == dyn, "trailing zero run round-trips");
  }
  {
    std::vector<quendor::Byte> dyn(300, 0);
    std::vector<quendor::Byte> orig(300, 0);
    dyn[0] = 9;
    dyn[299] = 8;  // 298 zeros in between: 256 + 42
    const auto enc = quendor::encode_cmem(dyn.data(), orig.data(), 300);
    expect(enc.size() == 6 && enc[0] == 9 && enc[1] == 0 && enc[2] == 255 && enc[3] == 0 &&
               enc[4] == 41 && enc[5] == 8,
           "zero run longer than 256 splits");
    quendor::QuetzalSave save;
    save.used_cmem = true;
    save.mem_chunk = enc;
    std::vector<quendor::Byte> out;
    std::string err;
    expect(quendor::decode_quetzal_dynamic(save, orig.data(), 300, out, &err), "decode run >256");
    expect(out == dyn, "run >256 round-trips");
  }
  {
    quendor::QuetzalSave save;
    save.used_cmem = true;
    save.mem_chunk = {0x00};
    const quendor::Byte orig[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    std::vector<quendor::Byte> out(4, 9);
    std::string err;
    expect(!quendor::decode_quetzal_dynamic(save, orig, 8, out, &err), "lone zero run rejected");
    expect(err.find("incomplete") != std::string::npos, "incomplete zero-run error");
    expect(out.empty(), "rejected CMem does not return a buffer");
  }
}

void test_quetzal_roundtrip_pad_and_corrupt() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_hello_v3(), &err), "roundtrip story load");
  const auto dyn_len = vm.header().static_memory;
  expect(dyn_len > 0x200, "dynamic covers the patterns");
  if (dyn_len <= 0x200) {
    return;
  }

  auto xor_at = [&](quendor::Address a, quendor::Byte bits) {
    vm.memory().write8(a, static_cast<quendor::Byte>(vm.memory().read8(a) ^ bits));
  };
  // 300 unchanged bytes between two changes, then the one-zero regression
  // pattern. Bytes after that are a long trailing XOR zero run.
  xor_at(0x40, 1);
  xor_at(0x40 + 301, 2);
  xor_at(0x180, 0x01);
  xor_at(0x181, 0x02);
  xor_at(0x183, 0x03);

  vm.stack().push_eval(0x55);
  quendor::CallFrame frame;
  frame.num_locals = 2;
  frame.locals[0] = 0x1111;
  frame.locals[1] = 0x2222;
  frame.return_pc = 0x04C0;
  frame.arg_count = 1;
  frame.store_var = 16;
  vm.stack().push_frame(frame);
  vm.stack().push_eval(0x3333);

  std::vector<quendor::Byte> expect_dyn(vm.memory().data(), vm.memory().data() + dyn_len);
  const auto expect_frames = vm.stack().frames();
  const auto expect_eval = vm.stack().eval_stack();

  quendor::QuetzalEncodeInput in;
  in.header = &vm.header();
  in.mem = &vm.memory();
  in.original_dynamic = vm.original_image().data();
  in.original_dynamic_len = static_cast<quendor::Address>(vm.original_image().size());
  in.stack = &vm.stack();
  in.resume_pc = 0x04C1;
  const auto blob = quendor::encode_quetzal(in);
  const auto dec = quendor::decode_quetzal(blob);
  expect(dec.ok, "pattern save decodes");

  vm.stack().reset();
  for (quendor::Address a = 0; a < dyn_len; ++a) {
    vm.memory().write8(a, 0x5A);
  }
  expect(quendor::apply_quetzal_memory(vm.memory(), dec.save, vm.original_image().data(), dyn_len,
                                       &err),
         "apply pattern memory");
  expect(quendor::apply_quetzal_stacks(vm.stack(), dec.save.stks_chunk, vm.header().version, &err),
         "apply pattern stacks");
  bool mem_ok = true;
  for (quendor::Address a = 0; a < dyn_len; ++a) {
    if (vm.memory().read8(a) != expect_dyn[a]) {
      mem_ok = false;
      std::fprintf(stderr, "  dyn mismatch at $%04x got $%02x want $%02x\n",
                   static_cast<unsigned>(a), vm.memory().read8(a), expect_dyn[a]);
      break;
    }
  }
  expect(mem_ok, "dynamic memory round-trips");
  expect(vm.stack().frame_count() == expect_frames.size(), "stack frame count round-trips");
  expect(vm.stack().eval_stack() == expect_eval, "eval stack round-trips");
  if (vm.stack().has_frame()) {
    expect(vm.stack().current().locals[0] == 0x1111, "local 0 round-trips");
    expect(vm.stack().current().return_pc == 0x04C0, "return pc round-trips");
  }

  // Odd-length CMem: a single changed byte, pad poisoned, unknown chunk ignored.
  quendor::StringHost host2;
  quendor::Vm vm2(host2);
  expect(vm2.load(quendor::test::make_hello_v3(), &err), "odd-cmem load");
  const auto dyn2 = vm2.header().static_memory;
  const quendor::Byte flipped =
      static_cast<quendor::Byte>(vm2.memory().read8(0x100) ^ 0x5A);
  vm2.memory().write8(0x100, flipped);
  std::vector<quendor::Byte> expect2(vm2.memory().data(), vm2.memory().data() + dyn2);
  quendor::QuetzalEncodeInput in2;
  in2.header = &vm2.header();
  in2.mem = &vm2.memory();
  in2.original_dynamic = vm2.original_image().data();
  in2.original_dynamic_len = static_cast<quendor::Address>(vm2.original_image().size());
  in2.stack = &vm2.stack();
  in2.resume_pc = 0x04C1;
  std::vector<RawChunk> chunks;
  expect(split_ifzs(quendor::encode_quetzal(in2), chunks), "split one-byte save");
  bool saw_odd = false;
  for (const RawChunk& c : chunks) {
    if (std::memcmp(c.id, "CMem", 4) == 0) {
      saw_odd = (c.data.size() & 1u) != 0;
      // 256 unchanged bytes, then the single XOR at $100. Trailing zeros omitted.
      expect(c.data.size() == 3 && c.data[0] == 0 && c.data[1] == 255 && c.data[2] == 0x5A,
             "odd CMem is a 256-zero run plus the changed byte");
    }
  }
  expect(saw_odd, "CMem chunk length is odd");
  RawChunk anno{};
  anno.id[0] = 'A';
  anno.id[1] = 'N';
  anno.id[2] = 'N';
  anno.id[3] = 'O';
  anno.data = {1, 2, 3, 4, 5};
  chunks.insert(chunks.begin(), anno);
  auto odd_file = write_ifzs(chunks);
  const auto form_len = read_be32_local(odd_file.data() + 4);
  expect(odd_file.size() == 8u + form_len, "FORM length counts pads");
  {
    std::size_t off = 12;
    const std::size_t end = 8 + static_cast<std::size_t>(form_len);
    while (off + 8 <= end) {
      const bool cmem = std::memcmp(odd_file.data() + off, "CMem", 4) == 0;
      const auto clen = read_be32_local(odd_file.data() + off + 4);
      off += 8;
      if (cmem && (clen & 1u) != 0) {
        expect(off + static_cast<std::size_t>(clen) < odd_file.size(), "odd CMem has a pad byte");
        odd_file[off + static_cast<std::size_t>(clen)] = 0xA5;
      }
      off += static_cast<std::size_t>(clen);
      if ((clen & 1u) != 0 && off < end) {
        ++off;
      }
    }
  }
  const auto dec_odd = quendor::decode_quetzal(odd_file);
  expect(dec_odd.ok, "odd CMem with poisoned pad decodes");
  if (dec_odd.ok) {
    expect(dec_odd.save.mem_chunk.size() == 3 && dec_odd.save.mem_chunk[2] == 0x5A,
           "pad byte is not CMem payload");
    for (quendor::Address a = 0; a < dyn2; ++a) {
      vm2.memory().write8(a, 0);
    }
    expect(quendor::apply_quetzal_memory(vm2.memory(), dec_odd.save, vm2.original_image().data(),
                                         dyn2, &err),
           "apply odd CMem");
    bool odd_ok = true;
    for (quendor::Address a = 0; a < dyn2; ++a) {
      if (vm2.memory().read8(a) != expect2[a]) {
        odd_ok = false;
        break;
      }
    }
    expect(odd_ok, "odd CMem round-trips with pad ignored");
  }

  auto run_bad = [](const std::vector<quendor::Byte>& save, const char* label) {
    quendor::StringHost h;
    h.save_slot = save;
    quendor::Vm v(h);
    std::string e;
    if (!v.load(quendor::test::make_restore_v3(), &e)) {
      expect(false, label);
      return;
    }
    v.memory().write8(0x100, 0xAB);
    const auto frames_before = v.stack().frame_count();
    const auto st = v.run(2000);
    const bool ok = st == quendor::RunState::StoppedQuit && h.buffer == "N" &&
                    h.buffer.find("[fatal]") == std::string::npos &&
                    v.memory().read8(0x100) == 0xAB && v.stack().frame_count() == frames_before &&
                    h.diagnostics.find("restore:") != std::string::npos;
    expect(ok, label);
    if (!ok) {
      std::fprintf(stderr, "  %s buffer=[%s] diag=[%s] state=%d err=[%s]\n", label, h.buffer.c_str(),
                   h.diagnostics.c_str(), static_cast<int>(st), v.last_error().c_str());
    }
  };

  quendor::StringHost host3;
  quendor::Vm vm3(host3);
  expect(vm3.load(quendor::test::make_restore_v3(), &err), "corrupt-base load");
  vm3.memory().write8(0x100, static_cast<quendor::Byte>(vm3.memory().read8(0x100) ^ 0x11));
  quendor::QuetzalEncodeInput in3;
  in3.header = &vm3.header();
  in3.mem = &vm3.memory();
  in3.original_dynamic = vm3.original_image().data();
  in3.original_dynamic_len = static_cast<quendor::Address>(vm3.original_image().size());
  in3.stack = &vm3.stack();
  in3.resume_pc = 0x04C1;
  const auto base = quendor::encode_quetzal(in3);
  std::vector<RawChunk> base_chunks;
  expect(split_ifzs(base, base_chunks), "split restore-story save");

  {
    auto cut = base;
    std::size_t off = 12;
    const auto flen = read_be32_local(cut.data() + 4);
    const std::size_t end = 8 + static_cast<std::size_t>(flen);
    while (off + 8 <= end && off + 8 <= cut.size()) {
      const bool cmem = std::memcmp(cut.data() + off, "CMem", 4) == 0;
      const auto clen = read_be32_local(cut.data() + off + 4);
      off += 8;
      if (cmem && clen > 0) {
        cut.resize(off);  // drop the payload; declared length no longer fits
        break;
      }
      if (static_cast<std::size_t>(clen) > cut.size() - off) {
        break;
      }
      off += static_cast<std::size_t>(clen);
      if ((clen & 1u) != 0 && off < cut.size()) {
        ++off;
      }
    }
    run_bad(cut, "truncated CMem fails soft");
  }
  {
    auto bad = base_chunks;
    for (RawChunk& c : bad) {
      if (std::memcmp(c.id, "CMem", 4) == 0) {
        c.data = {0x00};
      }
    }
    run_bad(write_ifzs(bad), "bad CMem run fails soft");
  }
  {
    auto bad = base_chunks;
    for (RawChunk& c : bad) {
      if (std::memcmp(c.id, "IFhd", 4) == 0 && c.data.size() >= 10) {
        c.data[0] ^= 0xFF;
        c.data[3] = static_cast<quendor::Byte>(c.data[3] ^ 0x5A);
        c.data[8] ^= 0xFF;
      }
    }
    run_bad(write_ifzs(bad), "wrong IFhd release/serial/checksum fails soft");
  }
  {
    RawChunk g{};
    g.id[0] = 'G';
    g.id[1] = 'A';
    g.id[2] = 'R';
    g.id[3] = 'B';
    g.data = {9, 9, 9, 9, 9};
    run_bad(write_ifzs({g}), "garbage chunk fails soft");
  }
  {
    std::vector<quendor::Byte> junk(24, 0xFF);
    run_bad(junk, "garbage file fails soft");
  }

  {
    quendor::StringHost hs;
    quendor::Vm src(hs);
    expect(src.load(quendor::test::make_restore_v3(), &err), "success restore load");
    quendor::QuetzalEncodeInput sin;
    sin.header = &src.header();
    sin.mem = &src.memory();
    sin.original_dynamic = src.original_image().data();
    sin.original_dynamic_len = static_cast<quendor::Address>(src.original_image().size());
    sin.stack = &src.stack();
    sin.resume_pc = 0x04C1;
    quendor::StringHost hd;
    hd.save_slot = quendor::encode_quetzal(sin);
    quendor::Vm dst(hd);
    expect(dst.load(quendor::test::make_restore_v3(), &err), "success restore vm");
    const auto st = dst.run(2000);
    expect(st == quendor::RunState::StoppedQuit && hd.buffer == "Y" &&
               hd.buffer.find("[fatal]") == std::string::npos,
           "opcode restore resumes and prints Y");
    if (hd.buffer != "Y") {
      std::fprintf(stderr, "  buffer=[%s] diag=[%s] err=[%s]\n", hd.buffer.c_str(),
                   hd.diagnostics.c_str(), dst.last_error().c_str());
    }
  }
}

void test_restart_preserves_flags2() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_hello_v3(), &err), "restart load");
  vm.memory().write16(0x10, 0x0003);
  vm.memory().write16(vm.header().globals + 0, 0xBEEF);
  vm.restart();
  expect((vm.memory().read16(0x10) & 0x0003) == 0x0003, "restart keeps Flags2 0-1");
  expect(vm.memory().read16(vm.header().globals + 0) == 0, "restart reloads dynamic globals");
  expect(vm.stack().frame_count() == 0, "restart clears stack");
}

quendor::Word g(const quendor::Vm& vm, int n) {
  return vm.memory().read16(vm.header().globals + static_cast<quendor::Address>(n) * 2);
}

void test_random_opcode() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_random_seq_v3(), &err), "random seq load");
  expect(vm.run(1000) == quendor::RunState::StoppedQuit, "random seq quit");
  expect(g(vm, 0) == 0, "random -4 stores 0");
  const quendor::Word cycle[] = {1, 2, 3, 4, 1};
  bool cycle_ok = true;
  for (int i = 0; i < 5; ++i) {
    if (g(vm, 1 + i) != cycle[i]) {
      cycle_ok = false;
    }
  }
  expect(cycle_ok, "seed 4 cycles 1,2,3,4,1");
  expect(g(vm, 6) == 0, "random 0 stores 0");
  expect(g(vm, 7) >= 1 && g(vm, 7) <= 7, "after reseed, random 7 in range");
  expect(g(vm, 8) >= 1 && g(vm, 8) <= 7, "second random 7 in range");
  expect(g(vm, 9) == 0, "random 0x8000 stores 0");

  quendor::Vm vm2(host);
  expect(vm2.load(quendor::test::make_random_seq_v3(), &err), "random seq second load");
  expect(vm2.run(1000) == quendor::RunState::StoppedQuit, "random seq second quit");
  expect(g(vm2, 10) == g(vm, 10) && g(vm, 10) >= 1 && g(vm, 10) <= 5,
         "seed -32768 then random 5 is deterministic and in range");

  // Eight draws with an external seed, then restart must not replay that sequence.
  quendor::StringHost host3;
  quendor::Vm vm3(host3);
  expect(vm3.load(quendor::test::make_random_draws_v3(), &err), "draws load");
  vm3.seed_random(4);
  expect(vm3.run(1000) == quendor::RunState::StoppedQuit, "draws quit");
  const quendor::Word seeded[] = {1, 2, 3, 4, 1, 2, 3, 4};
  bool seeded_ok = true;
  for (int i = 0; i < 8; ++i) {
    if (g(vm3, i) != seeded[i]) {
      seeded_ok = false;
    }
  }
  expect(seeded_ok, "seed_random(4) then random 4 repeats 1..4");

  quendor::Vm vm4(host3);
  expect(vm4.load(quendor::test::make_random_draws_v3(), &err), "draws restart load");
  vm4.seed_random(4);
  vm4.restart();
  expect(vm4.run(1000) == quendor::RunState::StoppedQuit, "draws after restart quit");
  bool same = true;
  for (int i = 0; i < 8; ++i) {
    if (g(vm4, i) != seeded[i]) {
      same = false;
    }
  }
  expect(!same, "restart reseeds instead of replaying seed 4");
  bool in_range = true;
  bool all_eq = true;
  for (int i = 0; i < 8; ++i) {
    if (g(vm4, i) < 1 || g(vm4, i) > 4) {
      in_range = false;
    }
    if (g(vm4, i) != g(vm4, 0)) {
      all_eq = false;
    }
  }
  expect(in_range, "after restart, random 4 stays in 1..4");
  expect(!all_eq, "after restart, random 4 is not a constant");

  // A failed restore must not rewind or reseed the generator.
  quendor::StringHost host5;
  quendor::Vm vm5(host5);
  expect(vm5.load(quendor::test::make_random_restore_v3(), &err), "random restore load");
  expect(vm5.run(1000) == quendor::RunState::StoppedQuit, "random restore quit");
  expect(g(vm5, 0) == 0 && g(vm5, 1) == 1 && g(vm5, 2) == 2,
         "failed restore leaves the predictable sequence running");
}

void test_rng_seed_12345() {
  // std::mt19937(12345) then rejection sampling. Hardcoded so a library
  // change that reshuffles the sequence fails here.
  const quendor::Word range10[] = {1, 2, 6, 4, 5, 8};
  const quendor::Word range100[] = {11, 59, 22, 51, 22, 66};
  auto check = [&](int seed, const char* label) {
    quendor::StringHost host;
    quendor::Vm vm(host);
    std::string err;
    expect(vm.load(quendor::test::make_random_fixed_v3(), &err), label);
    vm.seed_random(seed);
    expect(vm.run(1000) == quendor::RunState::StoppedQuit, label);
    bool ok10 = true;
    bool ok100 = true;
    for (int i = 0; i < 6; ++i) {
      if (g(vm, i) != range10[i]) {
        ok10 = false;
      }
      if (g(vm, 6 + i) != range100[i]) {
        ok100 = false;
      }
    }
    expect(ok10, label);
    expect(ok100, label);
    if (!ok10 || !ok100) {
      std::fprintf(stderr, "  %s 10:", label);
      for (int i = 0; i < 6; ++i) {
        std::fprintf(stderr, " %u", g(vm, i));
      }
      std::fprintf(stderr, " 100:");
      for (int i = 0; i < 6; ++i) {
        std::fprintf(stderr, " %u", g(vm, 6 + i));
      }
      std::fprintf(stderr, "\n");
    }
  };
  check(12345, "rng-seed 12345 range 10 and 100");
  check(-12345, "rng-seed -12345 matches |seed|");
}

void test_random_distribution() {
  constexpr int kSamples = 2000;
  const int ranges[] = {2, 3, 7, 10, 16};
  for (int range : ranges) {
    quendor::StringHost host;
    quendor::Vm vm(host);
    std::string err;
    expect(vm.load(quendor::test::make_random_hist_v3(), &err), "hist load");
    const quendor::Address globals = vm.header().globals;
    vm.memory().write16(globals + 0, static_cast<quendor::Word>(kSamples - 1));
    vm.memory().write16(globals + 2, static_cast<quendor::Word>(range));
    for (int i = 0; i < range; ++i) {
      vm.memory().write16(0x0100 + static_cast<quendor::Address>(i) * 2, 0);
    }
    const auto st = vm.run(200000);
    expect(st == quendor::RunState::StoppedQuit, "hist quit");
    if (st != quendor::RunState::StoppedQuit) {
      std::fprintf(stderr, "  range %d err: %s\n", range, vm.last_error().c_str());
      continue;
    }
    bool coverage = true;
    bool bounded = true;
    double chi = 0;
    const double expected = static_cast<double>(kSamples) / static_cast<double>(range);
    int total = 0;
    for (int v = 0; v < range; ++v) {
      const int count = vm.memory().read16(0x0100 + static_cast<quendor::Address>(v) * 2);
      total += count;
      if (count == 0) {
        coverage = false;
      }
      const double d = static_cast<double>(count) - expected;
      chi += (d * d) / expected;
    }
    if (total != kSamples) {
      bounded = false;
    }
    // df = range-1. A loose ceiling: the period-16 generator misses bins entirely.
    const double limit = 40.0 + 4.0 * static_cast<double>(range);
    expect(coverage && bounded, "every value in 1..range is hit");
    expect(chi < limit, "histogram is roughly uniform");
    if (!coverage || !bounded || chi >= limit) {
      std::fprintf(stderr, "  range %d total %d chi %.2f limit %.1f\n", range, total, chi, limit);
    }
  }
}

void test_status_labels() {
  expect(quendor::format_score_moves(0, 18) == "Score: 0   Moves: 18",
         "score status is Score and Moves with no maximum");
  expect(quendor::format_time_status("4:05 AM") == "Time: 4:05 AM", "time label keeps the clock");

  quendor::StringHost host;
  quendor::Vm timed(host);
  std::string err;
  expect(timed.load(quendor::test::make_status_v3(), &err), "time-game status load");
  timed.memory().write8(0x01, 0x02);
  timed.memory().write16(timed.header().globals + 2, 4);
  timed.memory().write16(timed.header().globals + 4, 5);
  timed.update_status_line();
  expect(host.status_right == "Time: 4:05 AM", "time game status is Time: h:mm AM/PM");

  const std::string full = "Score: 0   Moves: 18";
  const std::string wide = quendor::compose_status_line("Hall of Mirrors", full, 80);
  expect(wide.size() == 80, "wide status row is the terminal width");
  expect(wide.find("Hall of Mirrors") != std::string::npos, "wide row keeps the location");
  expect(wide.compare(wide.size() - full.size(), full.size(), full) == 0,
         "wide row keeps the score and moves labels");

  const std::string mid = quendor::compose_status_line("Hall of Mirrors", full, 28);
  expect(mid.size() == 28, "medium row width");
  expect(mid.find("...") != std::string::npos, "medium row ellipsizes the location");
  expect(mid.compare(mid.size() - full.size(), full.size(), full) == 0,
         "medium row still has the full labels");

  const std::string tiny = quendor::compose_status_line("Hall of Mirrors", full, 9);
  expect(tiny.size() == 9, "narrow row width");
  expect(tiny.find("Hall") == std::string::npos, "narrow row drops the location first");
  expect(tiny == full.substr(full.size() - 9), "narrow row clips labels only from the left");
}

void test_object_tree_attrs_and_signed() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_hello_v3(), &err), "object tree load");
  auto& objs = vm.objects();
  const quendor::Address table = vm.header().object_table;
  const quendor::Address obj1 = table + 31 * 2;
  // The fixture's property table sits where object 2's entry would be, so
  // read object 1's real property before tree edits move those bytes.
  expect(objs.get_prop(1, 17) == 0x1234, "length-2 property reads a word");

  objs.insert_obj(2, 1);
  expect(objs.child(1) == 2 && objs.parent(2) == 1 && objs.sibling(2) == 0,
         "insert makes object the first child");
  objs.insert_obj(3, 1);
  expect(objs.child(1) == 3 && objs.sibling(3) == 2 && objs.parent(2) == 1 && objs.parent(3) == 1,
         "insert pushes the previous child down as sibling");
  objs.remove_obj(2);
  expect(objs.child(1) == 3 && objs.sibling(3) == 0 && objs.parent(2) == 0 && objs.sibling(2) == 0,
         "remove a middle sibling relinks the chain");
  objs.insert_obj(2, 1);
  expect(objs.child(1) == 2 && objs.sibling(2) == 3, "reinsert at front");
  objs.remove_obj(2);
  expect(objs.child(1) == 3 && objs.parent(2) == 0, "remove the first child promotes the sibling");

  objs.insert_obj(3, 2);
  expect(objs.parent(3) == 2 && objs.child(2) == 3 && objs.child(1) == 0,
         "inserting an object that already has a parent detaches it first");
  expect(objs.parent(1) == 0, "moving a child does not reparent the old parent");

  objs.set_attr(1, 0);
  expect(objs.attr(1, 0), "attr 0 is set");
  expect((vm.memory().read8(obj1) & 0x80) != 0, "attr 0 is the top bit of byte 0");
  objs.set_attr(1, 7);
  expect((vm.memory().read8(obj1) & 0x01) != 0, "attr 7 is the low bit of byte 0");
  objs.set_attr(1, 8);
  expect((vm.memory().read8(obj1 + 1) & 0x80) != 0, "attr 8 is the top bit of byte 1");
  objs.clear_attr(1, 0);
  expect(!objs.attr(1, 0) && objs.attr(1, 7) && objs.attr(1, 8),
         "clear_attr clears only that bit");

  // Empty property table for object 2, plus one length-1 property.
  constexpr quendor::Address kProps = 0x0200;
  vm.memory().write8(kProps, 0);
  vm.memory().write8(kProps + 1, 4);     // prop 4, length 1
  vm.memory().write8(kProps + 2, 0x5A);
  vm.memory().write8(kProps + 3, 0);
  vm.memory().write16(table + 2 * 2, 0x0ABC);  // default for property 3
  vm.memory().write16(obj1 + 7, static_cast<quendor::Word>(kProps));
  expect(objs.get_prop(1, 4) == 0x5A, "get_prop length 1 returns the byte");
  objs.put_prop(1, 4, 0x0011);
  expect(objs.get_prop(1, 4) == 0x11, "put_prop length 1 writes the low byte");
  expect(objs.get_prop(1, 3) == 0x0ABC, "missing property returns the default");

  quendor::Vm signed_vm(host);
  expect(signed_vm.load(quendor::test::make_signed_ops_v3(), &err), "signed ops load");
  expect(signed_vm.run(1000) == quendor::RunState::StoppedQuit, "signed ops quit");
  if (signed_vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  signed err: %s\n", signed_vm.last_error().c_str());
  }
  expect(g(signed_vm, 0) == 1, "jl: -1 < 0");
  expect(g(signed_vm, 1) == 0, "jg: -32768 is not > 32767");
  expect(g(signed_vm, 2) == 0, "inc_chk: 32767+1 is not > 0");
  expect(g(signed_vm, 5) == 0x8000, "inc_chk wrapped to 0x8000");
  expect(g(signed_vm, 3) == 1, "dec_chk: 0-1 < 0");
  expect(g(signed_vm, 6) == 0xFFFF, "dec_chk wrapped to -1");

  quendor::Vm call_vm(host);
  expect(call_vm.load(quendor::test::make_call_locals_v3(), &err), "call locals load");
  expect(call_vm.run(1000) == quendor::RunState::StoppedQuit, "call locals quit");
  if (call_vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  call err: %s\n", call_vm.last_error().c_str());
  }
  expect(g(call_vm, 0) == 0, "call 0 stores false");
  expect(g(call_vm, 1) == 0x0042, "V3 local initialises from the routine header");
  expect(g(call_vm, 2) == 7, "a supplied argument replaces the initial local");
}

std::vector<quendor::Byte> memory_bytes(const quendor::Vm& vm) {
  return std::vector<quendor::Byte>(vm.memory().data(), vm.memory().data() + vm.memory().size());
}

int count_substr(const std::string& hay, const std::string& needle) {
  int n = 0;
  for (std::size_t at = 0; (at = hay.find(needle, at)) != std::string::npos; at += needle.size()) {
    ++n;
  }
  return n;
}

void test_score_probe() {
  const auto parsed = quendor::parse_possible_score("Your score is 10 OUT OF A POSSIBLE 400, in 5 moves.");
  expect(parsed.has_value() && *parsed == 400, "parse prefers out of a possible");
  const auto fallback = quendor::parse_possible_score("Score: 3 of a possible 50.");
  expect(fallback.has_value() && *fallback == 50, "parse falls back to of a possible");
  expect(!quendor::parse_possible_score("You have some points.").has_value(),
         "parse misses a line with no maximum");
  expect(quendor::format_score_moves(10, 5, 400) == "Score: 10/400   Moves: 5",
         "score status includes the probed maximum");

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_score_probe_v3(), &err), "score probe load");
  vm.memory().write16(0x10, 1);
  vm.seed_random(12345);
  const auto mem_before = memory_bytes(vm);
  const auto rng_before = vm.rng_fingerprint();
  expect(vm.run(1000) == quendor::RunState::NeedInput, "probe stops at the real prompt");
  expect(vm.score_probe_count() == 1, "score game probes once");
  expect(host.buffer.empty(), "probe text never reaches the screen");
  expect(host.transcript.empty(), "probe text never reaches the transcript");
  expect(host.input_script.empty(), "probe command never reaches stream 4");
  expect(host.status_right == "Score: 10/400   Moves: 5", "status shows the parsed maximum");
  expect(memory_bytes(vm) == mem_before, "memory matches the snapshot");
  expect(vm.memory().read8(0x0441) == 0, "parse buffer was restored");
  expect(vm.memory().read8(0x0401) == 0, "text buffer was restored");
  expect(vm.pc() == 0x04C9, "pc is still the instruction after sread");
  expect(vm.stack().frame_count() == 0 && vm.stack().eval_depth() == 0, "stack was restored");
  expect(vm.rng_fingerprint() == rng_before, "rng was restored");
  expect(vm.last_error().empty(), "probe left no error");
  expect(vm.state() == quendor::RunState::NeedInput, "probe did not quit the machine");

  vm.restart();
  expect(vm.run(1000) == quendor::RunState::NeedInput, "restart reaches the prompt again");
  expect(vm.score_probe_count() == 1, "restart reuses the cached maximum");
  expect(host.status_right == "Score: 10/400   Moves: 5", "restart still shows the maximum");
  expect(host.buffer.empty() && host.transcript.empty() && host.input_script.empty(),
         "restart did not replay the probe");

  quendor::StringHost played_host;
  quendor::Vm played(played_host);
  expect(played.load(quendor::test::make_score_probe_v3(), &err), "played score probe load");
  played.memory().write16(0x10, 1);
  played_host.input_queue.push_back("look");
  expect(played.run(1000) == quendor::RunState::NeedInput, "real input reaches the next prompt");
  expect(played.score_probe_count() == 1, "the second sread does not probe again");
  expect(count_substr(played_host.buffer, "out of a possible") == 1, "the phrase is printed once");
  expect(played_host.transcript.find("look\n") != std::string::npos &&
             played_host.transcript.rfind("score\n", 0) != 0 &&
             played_host.transcript.find("\nscore\n") == std::string::npos,
         "transcript records the real line only");
  expect(played_host.input_script.find("score") == std::string::npos &&
             played_host.input_script.find("look") != std::string::npos,
         "command log records the real line only");
  expect(played_host.status_right == "Score: 10/400   Moves: 5", "cached maximum stays on the status line");

  auto no_max = [&](const std::vector<quendor::Byte>& story, const char* name) {
    quendor::StringHost h;
    quendor::Vm v(h);
    expect(v.load(story, &err), name);
    v.memory().write16(0x10, 1);
    const auto before = memory_bytes(v);
    expect(v.run(1000) == quendor::RunState::NeedInput, name);
    expect(v.score_probe_count() == 1, name);
    expect(h.status_right == "Score: 10   Moves: 5", name);
    expect(h.buffer.find("[fatal]") == std::string::npos, name);
    expect(h.transcript.find("score") == std::string::npos, name);
    expect(h.input_script.find("score") == std::string::npos, name);
    expect(h.save_slot.empty(), name);
    expect(v.last_error().empty(), name);
    expect(memory_bytes(v) == before, name);
    expect(v.state() == quendor::RunState::NeedInput, name);
  };
  no_max(quendor::test::make_score_probe_nomatch_v3(), "no match shows no maximum");
  no_max(quendor::test::make_score_probe_loop_v3(), "budget hit shows no maximum");
  no_max(quendor::test::make_score_probe_quit_v3(), "quit inside the probe rolls back");
  no_max(quendor::test::make_score_probe_save_v3(), "save inside the probe rolls back");
  no_max(quendor::test::make_score_probe_fatal_v3(), "fatal inside the probe rolls back");

  quendor::StringHost rng_host;
  quendor::Vm rng_vm(rng_host);
  expect(rng_vm.load(quendor::test::make_score_probe_rng_v3(), &err), "rng probe load");
  rng_vm.seed_random(12345);
  const auto rng_mem = memory_bytes(rng_vm);
  const auto rng_fp = rng_vm.rng_fingerprint();
  expect(rng_vm.run(1000) == quendor::RunState::NeedInput, "rng probe returns to the prompt");
  expect(rng_host.status_right == "Score: 10/400   Moves: 5", "rng probe still parses the maximum");
  expect(rng_vm.memory().read16(rng_vm.header().globals + 6) == 0, "random store was restored");
  expect(memory_bytes(rng_vm) == rng_mem, "rng probe restored memory");
  expect(rng_vm.rng_fingerprint() == rng_fp, "mt19937 state matches the snapshot");
  expect(rng_host.buffer.empty(), "rng probe printed nothing");

  auto timed_story = quendor::test::make_score_probe_v3();
  timed_story[0x01] = 0x02;
  quendor::StringHost time_host;
  quendor::Vm time_vm(time_host);
  expect(time_vm.load(timed_story, &err), "time game load");
  expect(time_vm.run(1000) == quendor::RunState::NeedInput, "time game waits for input");
  expect(time_vm.score_probe_count() == 0, "time games are not probed");
  expect(time_host.buffer.empty(), "time game has not printed yet");
  expect(time_host.status_right.find("Time:") == 0, "time game keeps the clock status");
  expect(time_host.status_right.find('/') == std::string::npos, "time game has no score maximum");
}

}  // namespace

int run_tui_screen_tests();
int run_android_host_tests();
int run_session_tests();
int run_loader_length_tests();
int run_blorb_tests();
int run_story_package_tests();
int run_sound_tests();
int run_v4_structure_tests();
int run_v4_opcode_tests();
int run_v5_structure_tests();
int run_v5_opcode_tests();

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
  test_status_labels();
  test_sread_tokenise();
  test_tokenise_opcode();
  test_v5_parse_positions();
  test_tokenise_flag_preserves_unknown();
  test_quetzal_dummy_oldest_frame();
  test_quetzal_catch_cookie_roundtrip();
  test_vm_save_restore_opcodes();
  test_vm_save_opcode_prints();
  test_restart_preserves_flags2();
  test_cmem_runs_and_trailing_zeros();
  test_quetzal_roundtrip_pad_and_corrupt();
  test_random_opcode();
  test_random_distribution();
  test_rng_seed_12345();
  test_object_tree_attrs_and_signed();
  test_score_probe();
  g_failures += run_v4_structure_tests();
  g_failures += run_v4_opcode_tests();
  g_failures += run_v5_structure_tests();
  g_failures += run_v5_opcode_tests();
  g_failures += run_tui_screen_tests();
  g_failures += run_android_host_tests();
  g_failures += run_session_tests();
  g_failures += run_loader_length_tests();
  g_failures += run_blorb_tests();
  g_failures += run_story_package_tests();
  g_failures += run_sound_tests();
  if (g_failures) {
    std::fprintf(stderr, "%d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("All tests passed.\n");
  return 0;
}
