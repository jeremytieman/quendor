#include "fixture_blorb.hpp"
#include "fixture_v3.hpp"

#include "quendor/host_port.hpp"
#include "quendor/version.hpp"
#include "quendor/vm.hpp"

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

std::vector<quendor::Byte> memory_of(const quendor::Vm& vm) {
  return std::vector<quendor::Byte>(vm.memory().data(), vm.memory().data() + vm.memory().size());
}

void test_session_roundtrip() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_score_probe_v3(), &err), "session load");
  vm.seed_random(12345);
  expect(vm.run(1000) == quendor::RunState::NeedInput, "session reaches the prompt");

  std::vector<quendor::Byte> blob;
  expect(vm.export_session(blob, &err) && !blob.empty(), "export session");
  const auto pc = vm.pc();
  const auto fingerprint = vm.rng_fingerprint();
  const auto mem = memory_of(vm);
  const int probes = vm.score_probe_count();

  quendor::StringHost other_host;
  quendor::Vm other(other_host);
  expect(other.load(quendor::test::make_hello_v3(), &err), "import replaces another story");
  const auto other_pc = other.pc();
  expect(!other.import_session(std::vector<quendor::Byte>{1, 2, 3, 4}, &err), "garbage is rejected");
  expect(other.pc() == other_pc, "rejected session leaves the machine");
  std::vector<quendor::Byte> truncated{'Q', 'S', 'E', 'S', 1, 0};
  expect(!other.import_session(truncated, &err), "truncated session is rejected");
  expect(other.pc() == other_pc, "truncated session leaves the machine");

  expect(other.import_session(blob, &err), "import session");
  if (other.state() != quendor::RunState::NeedInput) {
    std::fprintf(stderr, "  import err: %s\n", err.c_str());
  }
  expect(other.pc() == pc, "pc restored");
  expect(other.state() == quendor::RunState::NeedInput, "still waiting for input");
  expect(other.rng_fingerprint() == fingerprint, "rng restored");
  expect(other.score_probe_count() == probes, "score cache restored");
  expect(memory_of(other) == mem, "memory restored");

  expect(other.provide_input("look"), "resumed input");
  expect(other.run(1000) == quendor::RunState::NeedInput, "resumed turn");
  expect(other.score_probe_count() == 1, "resume does not probe again");

  quendor::StringHost control_host;
  quendor::Vm control(control_host);
  expect(control.load(quendor::test::make_score_probe_v3(), &err), "control load");
  control.seed_random(12345);
  expect(control.run(1000) == quendor::RunState::NeedInput, "control prompt");
  expect(control.provide_input("look") && control.run(1000) == quendor::RunState::NeedInput,
         "control turn");
  expect(memory_of(other) == memory_of(control), "resumed memory matches a live machine");
  expect(other.rng_fingerprint() == control.rng_fingerprint(), "resumed rng matches");
  expect(other.pc() == control.pc(), "resumed pc matches");
}

void test_display_caps() {
  auto story = quendor::test::make_score_probe_v3();
  story[0x01] = 0x02;
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  quendor::Vm::DisplayCaps caps;
  caps.status_line = true;
  caps.screen_split = false;
  caps.variable_pitch = true;
  vm.set_display_caps(caps);
  expect(vm.load(story, &err), "caps load");
  const auto flags = vm.memory().read8(0x01);
  expect((flags & 0x02) != 0, "score/time bit is left alone");
  expect((flags & 0x10) == 0, "status line is available");
  expect((flags & 0x20) == 0, "screen split is not claimed");
  expect((flags & 0x40) != 0, "variable pitch is the default");
  vm.restart();
  const auto again = vm.memory().read8(0x01);
  expect((again & 0x42) == 0x42 && (again & 0x30) == 0, "restart keeps the host caps");

  quendor::StringHost plain_host;
  quendor::Vm plain(plain_host);
  auto timed = quendor::test::make_hello_v3();
  timed[0x01] = 0x02;
  expect(plain.load(timed, &err), "unset caps load");
  expect(plain.memory().read8(0x01) == 0x02, "unset caps do not rewrite flags");
}

void test_fixed_pitch_accessor() {
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_hello_v3(), &err), "fixed pitch load");
  expect(!vm.fixed_pitch(), "flags 2 bit 1 starts clear");
  vm.memory().write16(0x10, 0x0002);
  expect(vm.fixed_pitch(), "flags 2 bit 1 selects fixed pitch");
}

std::vector<quendor::Byte> hello_v5() {
  std::vector<quendor::Byte> story(256, 0);
  story[0] = 5;
  story[0x04] = 0x00;
  story[0x05] = 0x40;
  story[0x06] = 0x00;
  story[0x07] = 0x40;
  story[0x0E] = 0x00;
  story[0x0F] = 0x40;
  story[0x1A] = 0x00;
  story[0x1B] = 0x40;  // 64 * 4 = 256
  story[0x40] = 0xBA;
  return story;
}

std::vector<quendor::Byte> sound_companion() {
  std::vector<quendor::test::BlorbPiece> pieces;
  quendor::test::BlorbPiece aiff;
  aiff.type = "FORM";
  aiff.data = quendor::test::make_aiff_form(1, 1, 8, 22050, {0x10});
  pieces.push_back(aiff);
  return quendor::test::make_blorb(pieces, {quendor::test::BlorbIndexSpec{"Snd ", 3, 0}});
}

std::vector<quendor::Byte> sound_zblorb(const std::vector<quendor::Byte>& story) {
  std::vector<quendor::test::BlorbPiece> pieces;
  quendor::test::BlorbPiece zcod;
  zcod.type = "ZCOD";
  zcod.data = story;
  pieces.push_back(zcod);
  quendor::test::BlorbPiece aiff;
  aiff.type = "FORM";
  aiff.data = quendor::test::make_aiff_form(1, 1, 8, 22050, {0x10});
  pieces.push_back(aiff);
  return quendor::test::make_blorb(
      pieces, {quendor::test::BlorbIndexSpec{"Exec", 0, 0}, quendor::test::BlorbIndexSpec{"Snd ", 3, 1}});
}

void test_blorb_session_roundtrip() {
  const auto story = hello_v5();
  const auto companion = sound_companion();
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load_with_blorb(story, companion, &err), "companion session load");
  expect(vm.has_blorb() && vm.blorb().sound(3) != nullptr, "companion sound is indexed");
  std::vector<quendor::Byte> blob;
  expect(vm.export_session(blob, &err), "companion session exports");

  quendor::StringHost other_host;
  quendor::Vm other(other_host);
  expect(other.import_session(blob, &err), "companion session imports");
  if (!other.has_blorb()) {
    std::fprintf(stderr, "  companion import err: %s\n", err.c_str());
  }
  expect(other.has_blorb() && other.blorb().sound(3) != nullptr,
         "companion session restores the Blorb sound");

  const auto zblorb = sound_zblorb(story);
  quendor::StringHost zhost;
  quendor::Vm zvm(zhost);
  expect(zvm.load(zblorb, &err), "zblorb session load");
  expect(zvm.has_blorb() && zvm.blorb().has_exec, "zblorb keeps its executable");
  std::vector<quendor::Byte> zblob;
  expect(zvm.export_session(zblob, &err), "zblorb session exports");

  quendor::StringHost zother_host;
  quendor::Vm zother(zother_host);
  const bool imported = zother.import_session(zblob, &err);
  if (!imported) {
    std::fprintf(stderr, "  zblorb import err: %s\n", err.c_str());
  }
  expect(imported, "zblorb session imports");
  expect(zother.has_blorb() && zother.blorb().has_exec && zother.blorb().sound(3) != nullptr,
         "zblorb session restores the embedded story and sound");
}

void test_story_version_accepted() {
  expect(quendor::story_version_accepted(1) && quendor::story_version_accepted(3) &&
             quendor::story_version_accepted(4) && quendor::story_version_accepted(5),
         "versions 1 through 5 are accepted");
  expect(!quendor::story_version_accepted(0) && !quendor::story_version_accepted(6) &&
             !quendor::story_version_accepted(8),
         "version 0 and V6+ stay outside this stage");
}

}  // namespace

int run_session_tests() {
  test_session_roundtrip();
  test_display_caps();
  test_fixed_pitch_accessor();
  test_blorb_session_roundtrip();
  test_story_version_accepted();
  return g_fail;
}
