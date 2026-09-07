#include "fixture_v3.hpp"

#include "quendor/decode.hpp"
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
    for (auto w : words) {
      std::fprintf(stderr, "  word %04x\n", w);
    }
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
  expect(r.header.initial_pc == 0x0420, "initial pc");
  expect(r.header.static_memory == 0x0400, "static mem");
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
  if (name != "box") {
    std::fprintf(stderr, "  got \"%s\"\n", name.c_str());
  }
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
  // Spec §4.2.3: Variable-typed destinations must use the raw operand byte.
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_varnum_v3(), &err), "varnum fixture load");
  if (!err.empty()) {
    std::fprintf(stderr, "  load err: %s\n", err.c_str());
  }
  const auto st = vm.run(1000);
  expect(st == quendor::RunState::StoppedQuit, "varnum vm quit");
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  state err: %s\n", vm.last_error().c_str());
  }

  const auto g0 = vm.memory().read16(vm.header().globals + 0);
  const auto g1 = vm.memory().read16(vm.header().globals + 2);
  const auto g2 = vm.memory().read16(vm.header().globals + 4);
  // store #16,#42; inc Variable(G00) → 43; store Variable(G00),#7; inc → 8
  expect(g0 == 8, "G00 after store/inc varnum path");
  expect(g1 == 8, "G01 from load Variable(G00)");
  expect(g2 == 9, "G02 from pull");
  if (g0 != 8 || g1 != 8 || g2 != 9) {
    std::fprintf(stderr, "  G00=%u G01=%u G02=%u (bug often leaves G00=42)\n",
                 g0, g1, g2);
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
  if (g_failures) {
    std::fprintf(stderr, "%d failure(s)\n", g_failures);
    return 1;
  }
  std::printf("All tests passed.\n");
  return 0;
}
