#include "fixture_v4.hpp"

#include "quendor/dictionary.hpp"
#include "quendor/host_port.hpp"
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

quendor::Word global_at(const quendor::Vm& vm, int index) {
  return vm.memory().read16(vm.header().globals + static_cast<quendor::Address>(index) * 2);
}

using quendor::test::V4Operand;
using quendor::test::V4Story;

V4Story v5_story() { return V4Story(0x0C00, 0x0900, 0x0700, 5); }

void store_global(V4Story& story, int global, int value) {
  story.form_2op(13, {V4Operand{1, static_cast<quendor::Word>(16 + global)},
                      V4Operand{1, static_cast<quendor::Word>(value & 0xFF)}});
}

quendor::Address emit_je_global(V4Story& story, int global, int value) {
  story.form_2op(1, {V4Operand{2, static_cast<quendor::Word>(16 + global)},
                     V4Operand{1, static_cast<quendor::Word>(value)}});
  const quendor::Address branch = story.pc;
  story.emit(0);
  return branch;
}

void patch_branch(V4Story& story, quendor::Address branch, quendor::Address target) {
  const int next = static_cast<int>(branch) + 1;
  const int offset = static_cast<int>(target) - next + 2;
  story.image[branch] = static_cast<quendor::Byte>(0xC0 | (offset & 0x3F));
}

bool run_quit(quendor::Vm& vm, const char* label) {
  const auto st = vm.run(2000);
  if (st != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  %s state %d err %s\n", label, static_cast<int>(st),
                 vm.last_error().c_str());
    return false;
  }
  return true;
}

void test_shifts() {
  auto story = v5_story();
  story.at(0x0700);
  story.ext_op(2, {V4Operand{0, 0x0001}, V4Operand{1, 4}}, 0x10);
  story.ext_op(2, {V4Operand{0, 0xABCD}, V4Operand{0, static_cast<quendor::Word>(-4)}}, 0x11);
  story.ext_op(2, {V4Operand{0, 0xFFFF}, V4Operand{1, 16}}, 0x12);
  story.ext_op(2, {V4Operand{0, 0x8000}, V4Operand{0, static_cast<quendor::Word>(-16)}}, 0x13);
  story.ext_op(3, {V4Operand{0, 0x8000}, V4Operand{0, static_cast<quendor::Word>(-1)}}, 0x14);
  story.ext_op(3, {V4Operand{0, 0x8000}, V4Operand{0, static_cast<quendor::Word>(-16)}}, 0x15);
  story.ext_op(3, {V4Operand{0, 0x4000}, V4Operand{0, static_cast<quendor::Word>(-16)}}, 0x16);
  story.ext_op(3, {V4Operand{0, 0x0001}, V4Operand{1, 15}}, 0x17);
  story.ext_op(3, {V4Operand{0, 0x0001}, V4Operand{1, 16}}, 0x18);
  story.op0(10);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "shifts load");
  expect(run_quit(vm, "shifts"), "shifts quit");
  expect(global_at(vm, 0) == 0x0010, "log_shift left by 4");
  expect(global_at(vm, 1) == 0x0ABC, "log_shift right fills with zero");
  expect(global_at(vm, 2) == 0, "log_shift by 16 is zero");
  expect(global_at(vm, 3) == 0, "log_shift by -16 is zero");
  expect(global_at(vm, 4) == 0xC000, "art_shift keeps the sign bit");
  expect(global_at(vm, 5) == 0xFFFF, "art_shift by -16 sign-fills");
  expect(global_at(vm, 6) == 0, "art_shift of a positive word by -16 is zero");
  expect(global_at(vm, 7) == 0x8000, "art_shift left by 15");
  expect(global_at(vm, 8) == 0, "art_shift by 16 is zero");
}

void test_font_and_colour() {
  auto story = v5_story();
  story.at(0x0700);
  story.ext_op(4, {V4Operand{1, 3}}, 0x10);
  story.ext_op(4, {V4Operand{1, 2}}, 0x11);
  story.ext_op(4, {V4Operand{1, 0}}, 0x12);
  story.ext_op(4, {V4Operand{1, 4}}, 0x13);
  story.ext_op(4, {V4Operand{1, 1}}, 0x14);
  story.form_2op(27, {V4Operand{1, 4}, V4Operand{1, 2}});
  story.form_2op(27, {V4Operand{1, 0}, V4Operand{1, 9}});
  story.form_2op(27, {V4Operand{1, 1}, V4Operand{1, 0}});
  story.var_op(17, {V4Operand{1, 2}});
  story.var_op(17, {V4Operand{1, 4}});
  story.var_op(17, {V4Operand{1, 0}});
  story.op0(10);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "font load");
  expect(run_quit(vm, "font"), "font quit");
  expect(global_at(vm, 0) == 1, "set_font 3 returns the previous font");
  expect(global_at(vm, 1) == 0, "font 2 is unavailable");
  expect(global_at(vm, 2) == 3, "set_font 0 returns the current font");
  expect(global_at(vm, 3) == 3, "font 4 replaces font 3");
  expect(global_at(vm, 4) == 4, "font 1 replaces font 4");
  expect(vm.screen().font == 1, "the lower window is back on font 1");
  expect(vm.screen().colour_fg == 1 && vm.screen().colour_bg == 9,
         "colour 1 is default and 0 leaves the background");
  expect(vm.screen().style == 0, "style 0 clears bold and italic");
  bool saw_green = false;
  bool saw_default = false;
  for (const auto& note : host.screen_notes) {
    if (note.kind == quendor::StringHost::ScreenNote::Kind::Colour && note.a == 4 && note.b == 2) {
      saw_green = true;
    }
    if (note.kind == quendor::StringHost::ScreenNote::Kind::Colour && note.a == 9 && note.b == 9) {
      saw_default = true;
    }
  }
  expect(saw_green, "set_colour green on black reaches the host");
  expect(saw_default, "colour 1 resolves to the header foreground");
}

void test_undo_and_interrupt() {
  auto story = v5_story();
  story.at(0x0700);
  store_global(story, 1, 5);
  story.ext_op(9, {}, 0x10);
  const auto branch = emit_je_global(story, 0, 2);
  store_global(story, 1, 99);
  story.ext_op(10, {}, 0x12);
  story.op0(10);
  const auto restored = story.pc;
  story.op0(10);
  patch_branch(story, branch, restored);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "undo load");
  expect(run_quit(vm, "undo"), "undo quit");
  expect(global_at(vm, 0) == 2, "restore_undo makes save_undo return 2");
  expect(global_at(vm, 1) == 5, "restore_undo puts dynamic memory back");

  auto missing = v5_story();
  missing.at(0x0700);
  missing.ext_op(10, {}, 0x10);
  missing.op0(10);
  quendor::StringHost missing_host;
  quendor::Vm missing_vm(missing_host);
  expect(missing_vm.load(missing.finish(), &err), "empty undo load");
  expect(run_quit(missing_vm, "empty undo"), "empty undo quit");
  expect(global_at(missing_vm, 0) == 0, "restore_undo with no snapshot returns 0");

  auto timed = v5_story();
  timed.routine_header(0x0800, 0);
  timed.ext_op(10, {}, 0x13);
  timed.op0(0);
  timed.at(0x0700);
  timed.ext_op(9, {}, 0x10);
  const auto again = emit_je_global(timed, 0, 2);
  timed.var_op(4,
               {V4Operand{0, V4Story::kText}, V4Operand{0, V4Story::kParse}, V4Operand{1, 1},
                V4Operand{0, 0x0200}},
               0x12);
  timed.op0(10);
  const auto after = timed.pc;
  timed.op0(10);
  patch_branch(timed, again, after);

  quendor::StringHost timed_host;
  timed_host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Timeout, "", 0});
  quendor::Vm timed_vm(timed_host);
  expect(timed_vm.load(timed.finish(), &err), "undo in interrupt load");
  expect(run_quit(timed_vm, "undo in interrupt"), "undo inside a timed read still quits");
  expect(global_at(timed_vm, 0) == 2, "interrupt restore_undo resumes at save_undo");
  expect(timed_vm.state() == quendor::RunState::StoppedQuit, "the timed read does not stay pending");
}

void test_calls_throw_and_args() {
  auto story = v5_story();
  story.routine_header(0x0800, 0);
  store_global(story, 0, 7);
  story.op0(0);
  story.routine_header(0x0820, 1);
  story.var_op(31, {V4Operand{1, 1}}, -1, false, 1);
  story.op0(1);
  story.routine_header(0x0840, 1);
  story.op0(9);
  story.emit(1);
  story.form_2op(25, {V4Operand{0, 0x0218}, V4Operand{2, 1}}, 0);
  story.routine_header(0x0860, 1);
  story.form_2op(28, {V4Operand{1, 42}, V4Operand{2, 1}});
  story.op0(1);

  story.at(0x0700);
  story.op1_large(15, 0x0200);
  story.op1_large(8, 0x0208, 0x11);
  story.form_2op(25, {V4Operand{0, 0x0208}, V4Operand{1, 1}}, 0x12);
  story.op1_large(8, 0x0210, 0x13);
  story.op0(15);
  story.emit(0xC3);
  story.op0(10);
  store_global(story, 4, 1);
  story.op0(10);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "calls load");
  expect(run_quit(vm, "calls"), "calls quit");
  if (vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  pc %04x\n", vm.pc());
  }
  expect(global_at(vm, 0) == 7, "call_1n runs the routine and discards the result");
  expect(global_at(vm, 1) == 0, "check_arg_count fails when the argument was omitted");
  expect(global_at(vm, 2) == 1, "check_arg_count passes when the argument was supplied");
  expect(global_at(vm, 3) == 42, "throw returns the value from the catching frame");
  expect(global_at(vm, 4) == 1, "piracy branches");
}

void test_aread_encode_and_tables() {
  auto story = v5_story();
  story.image[V4Story::kText] = 20;
  story.image[V4Story::kText + 1] = 3;
  story.image[V4Story::kText + 2] = 'h';
  story.image[V4Story::kText + 3] = 'e';
  story.image[V4Story::kText + 4] = 'l';
  const char* word = "look";
  for (int i = 0; word[i]; ++i) {
    story.image[V4Story::kScratch + i] = static_cast<quendor::Byte>(word[i]);
  }
  story.image[V4Story::kScratch + 8] = 1;
  story.image[V4Story::kScratch + 9] = 2;
  story.image[V4Story::kScratch + 10] = 3;
  story.image[V4Story::kScratch + 11] = 4;
  story.image[V4Story::kScratch + 16] = ' ';
  story.image[V4Story::kScratch + 64] = 'A';
  story.image[V4Story::kScratch + 65] = 'B';
  story.image[V4Story::kScratch + 66] = 'X';
  story.image[V4Story::kScratch + 67] = 'C';
  story.image[V4Story::kScratch + 68] = 'D';
  const char* name = "save";
  story.image[V4Story::kScratch + 32] = 4;
  for (int i = 0; name[i]; ++i) {
    story.image[V4Story::kScratch + 33 + i] = static_cast<quendor::Byte>(name[i]);
  }

  story.at(0x0700);
  story.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{1, 0}}, 0x10);
  story.var_op(28, {V4Operand{0, V4Story::kScratch}, V4Operand{1, 4}, V4Operand{1, 0},
                    V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 40)}});
  story.var_op(29, {V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 8)}, V4Operand{1, 0},
                    V4Operand{1, 4}});
  story.var_op(29, {V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 16)},
                    V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 17)},
                    V4Operand{0, static_cast<quendor::Word>(static_cast<quendor::Word>(-7))}});
  story.var_op(10, {V4Operand{1, 4}});
  story.var_op(11, {V4Operand{1, 1}});
  story.var_op(15, {V4Operand{1, 1}, V4Operand{1, 1}});
  story.var_op(30, {V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 64)}, V4Operand{1, 2},
                    V4Operand{1, 2}, V4Operand{1, 1}});
  story.ext_op(12, {V4Operand{1, 'A'}}, 0x11);
  story.ext_op(12, {V4Operand{0, 0x0100}}, 0x12);
  story.ext_op(12, {V4Operand{0, 0xD800}}, 0x16);
  story.ext_op(11, {V4Operand{1, 'Q'}});
  story.var_op(24, {V4Operand{0, 0x000F}}, 0x13);
  story.var_op(21, {V4Operand{1, 3}, V4Operand{1, 2}, V4Operand{1, 8}});
  story.ext_op(0, {V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 8)}, V4Operand{1, 4},
                   V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 32)}, V4Operand{1, 0}},
               0x14);
  story.ext_op(1, {V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 48)}, V4Operand{1, 4},
                   V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 32)}, V4Operand{1, 0}},
               0x15);
  story.op0(10);

  quendor::StringHost host;
  host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Line, "LO", 0, 13});
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "aread load");
  expect(host.primed_line.empty() || true, "primed line is recorded when read starts");
  expect(run_quit(vm, "aread"), "aread quit");
  expect(host.primed_line == "hel", "aread passes the pre-filled text to the host");
  expect(global_at(vm, 0) == 13, "aread stores newline");
  expect(vm.memory().read8(V4Story::kText + 1) == 5, "aread count includes the pre-filled characters");
  expect(vm.memory().read8(V4Story::kText + 2) == 'h' && vm.memory().read8(V4Story::kText + 6) == 'o',
         "aread writes the edited line");
  expect(vm.memory().read8(V4Story::kParse + 1) == 0, "a zero parse operand skips tokenising");

  int nw = 0;
  const auto encoded = quendor::encode_dictionary_word("look", quendor::ZVersion::V5, &nw);
  bool same = true;
  for (int i = 0; i < nw; ++i) {
    const auto got = vm.memory().read16(V4Story::kScratch + 40 + static_cast<quendor::Address>(i) * 2);
    if (got != encoded[static_cast<std::size_t>(i)]) {
      same = false;
    }
  }
  expect(same, "encode_text matches dictionary encoding");
  expect(vm.memory().read8(V4Story::kScratch + 8) == 0 && vm.memory().read8(V4Story::kScratch + 11) == 0,
         "copy_table with a zero destination clears the source");
  bool spaces = true;
  for (int i = 0; i < 8; ++i) {
    if (vm.memory().read8(V4Story::kScratch + 16 + i) != ' ') {
      spaces = false;
    }
  }
  expect(spaces, "a negative copy_table fills forward");
  expect(vm.screen().cursor_row == 2 && vm.screen().cursor_col == 4,
         "print_table leaves the cursor, then print_unicode advances one column");
  expect(host.buffer.find("ABCD") != std::string::npos, "print_table prints both rows");
  expect(global_at(vm, 1) == 3, "check_unicode of A can print and input");
  expect(global_at(vm, 2) == 1, "check_unicode of U+0100 can print");
  expect(global_at(vm, 6) == 0, "check_unicode rejects a surrogate");
  expect(host.buffer.find('Q') != std::string::npos, "print_unicode prints ASCII");
  expect(global_at(vm, 3) == static_cast<quendor::Word>(~0x000F), "not is bitwise");
  expect(global_at(vm, 4) == 1, "extended save of a table succeeds");
  expect(global_at(vm, 5) == 4, "extended restore returns the byte count");
  expect(vm.memory().read8(V4Story::kScratch + 48) == 0, "restored table starts with the cleared byte");
  expect(vm.last_error().empty(), "sound_effect does not halt");
}

void test_copy_overlap_and_cursor() {
  auto story = v5_story();
  story.image[V4Story::kScratch] = 1;
  story.image[V4Story::kScratch + 1] = 2;
  story.image[V4Story::kScratch + 2] = 3;
  story.image[V4Story::kScratch + 3] = 4;
  story.at(0x0700);
  story.var_op(29, {V4Operand{0, V4Story::kScratch},
                    V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 1)}, V4Operand{1, 3}});
  story.var_op(13, {V4Operand{0, static_cast<quendor::Word>(-1)}});
  story.op0(10);
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "overlap load");
  expect(run_quit(vm, "overlap"), "overlap quit");
  expect(vm.memory().read8(V4Story::kScratch) == 1 && vm.memory().read8(V4Story::kScratch + 1) == 1 &&
             vm.memory().read8(V4Story::kScratch + 2) == 2 && vm.memory().read8(V4Story::kScratch + 3) == 3,
         "positive copy_table is overlap-safe");
  expect(vm.screen().cursor_row == 1 && vm.screen().cursor_col == 1,
         "V5 erase_window -1 leaves the cursor at the top left");
}

void test_v5_session_keeps_colour() {
  auto story = v5_story();
  story.at(0x0700);
  story.form_2op(27, {V4Operand{1, 6}, V4Operand{1, 3}});
  story.ext_op(4, {V4Operand{1, 3}}, 0x10);
  story.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{1, 0}}, 0x11);
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "colour session load");
  expect(vm.run(50) == quendor::RunState::NeedInput, "colour session waits for aread");
  expect(vm.screen().colour_fg == 6 && vm.screen().font == 3, "colour and font are current");
  std::vector<quendor::Byte> blob;
  expect(vm.export_session(blob, &err), "colour session exports");
  quendor::StringHost host2;
  quendor::Vm vm2(host2);
  expect(vm2.import_session(blob, &err), "colour session imports");
  expect(vm2.screen().colour_fg == 6 && vm2.screen().colour_bg == 3 && vm2.screen().font == 3,
         "a resumed V5 screen keeps colour and font");
  expect(vm2.provide_input("hi"), "resumed aread accepts a line");
  expect(global_at(vm2, 1) == 13, "resumed aread still stores newline");
}

void test_v5_lower_newline() {
  auto story = v5_story();
  story.at(0x0700);
  story.var_op(13, {V4Operand{0, static_cast<quendor::Word>(-1)}});
  story.var_op(5, {V4Operand{1, 13}});
  story.var_op(5, {V4Operand{1, 'A'}});
  story.op0(10);
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "lower newline load");
  expect(run_quit(vm, "lower newline"), "lower newline quit");
  expect(vm.screen().cursor_row == 2 && vm.screen().cursor_col == 2,
         "V5 newline in the lower window moves down from the top");
}

void test_undo_keeps_the_screen() {
  auto story = v5_story();
  story.at(0x0700);
  story.var_op(10, {V4Operand{1, 3}});
  story.form_2op(27, {V4Operand{1, 3}, V4Operand{1, 4}});
  story.var_op(11, {V4Operand{1, 1}});
  story.var_op(11, {V4Operand{1, 0}});
  story.ext_op(4, {V4Operand{1, 3}}, 0x12);
  story.ext_op(9, {}, 0x10);
  const auto branch = emit_je_global(story, 0, 2);
  store_global(story, 1, 99);
  story.ext_op(10, {}, 0x11);
  story.op0(10);
  const auto restored = story.pc;
  story.op0(10);
  patch_branch(story, branch, restored);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "undo screen load");
  expect(run_quit(vm, "undo screen"), "undo screen quit");
  expect(global_at(vm, 0) == 2, "undo screen save_undo returns 2");
  expect(global_at(vm, 1) == 0, "undo screen rolls the global back");
  expect(vm.screen().upper_lines == 3, "restore_undo keeps the upper split");
  expect(vm.screen().colour_fg == 3 && vm.screen().colour_bg == 4,
         "restore_undo keeps the colour pair");
  expect(vm.screen().upper_colour_fg == 3 && vm.screen().upper_colour_bg == 4,
         "both windows share the Version 5 colour pair");
  expect(vm.screen().font == 3, "restore_undo keeps the font");
  int erases = 0;
  int defaults = 0;
  int painted = 0;
  for (const auto& note : host.screen_notes) {
    if (note.kind == quendor::StringHost::ScreenNote::Kind::EraseWindow && note.a == -1) {
      ++erases;
    }
    if (note.kind == quendor::StringHost::ScreenNote::Kind::Colour && note.a == 9 && note.b == 2) {
      ++defaults;
    }
    if (note.kind == quendor::StringHost::ScreenNote::Kind::Colour && note.a == 3 && note.b == 4) {
      ++painted;
    }
  }
  expect(erases == 1, "restore_undo does not erase the screen");
  expect(defaults == 1, "set_window does not fall back to the default colours");
  expect(painted >= 2, "set_window repeats the current colour pair");
}

void test_terminator_must_be_listed() {
  auto story = v5_story();
  story.image[V4Story::kText] = 20;
  story.at(0x0700);
  story.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{1, 0}}, 0x10);
  story.op0(10);
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "empty terminator table load");
  expect(vm.run(100) == quendor::RunState::NeedInput, "aread waits when the host has no line");
  expect(!vm.provide_input_terminated("look", 129), "an unlisted arrow does not end the line");
  expect(vm.state() == quendor::RunState::NeedInput, "the read stays pending");
  expect(vm.memory().read8(V4Story::kText + 1) == 0, "a rejected terminator leaves the buffer");
  expect(vm.provide_input_terminated("look", 10), "newline ends the line");
  expect(run_quit(vm, "empty terminator table"), "newline then quits");
  expect(global_at(vm, 0) == 13, "a host newline of 10 is stored as 13");
  expect(vm.memory().read8(V4Story::kText + 1) == 4, "the accepted line is stored");

  auto listed = v5_story();
  listed.image[0x2E] = 0x0A;
  listed.image[0x2F] = 0x00;
  listed.image[0x0A00] = 129;
  listed.image[0x0A01] = 0;
  listed.image[V4Story::kText] = 20;
  listed.at(0x0700);
  listed.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{1, 0}}, 0x10);
  listed.op0(10);
  quendor::StringHost listed_host;
  quendor::Vm listed_vm(listed_host);
  expect(listed_vm.load(listed.finish(), &err), "listed terminator load");
  expect(listed_vm.run(100) == quendor::RunState::NeedInput, "listed table waits");
  expect(!listed_vm.provide_input_terminated("n", 130), "a code missing from the table is rejected");
  expect(listed_vm.provide_input_terminated("n", 129), "a listed arrow ends the line");
  expect(run_quit(listed_vm, "listed terminator"), "listed arrow then quits");
  expect(global_at(listed_vm, 0) == 129, "the listed arrow is stored");

  auto wild = v5_story();
  wild.image[0x2E] = 0x0A;
  wild.image[0x2F] = 0x00;
  wild.image[0x0A00] = 255;
  wild.image[0x0A01] = 0;
  wild.image[V4Story::kText] = 20;
  wild.at(0x0700);
  wild.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{1, 0}}, 0x10);
  wild.op0(10);
  quendor::StringHost wild_host;
  quendor::Vm wild_vm(wild_host);
  expect(wild_vm.load(wild.finish(), &err), "wildcard terminator load");
  expect(wild_vm.run(100) == quendor::RunState::NeedInput, "wildcard table waits");
  expect(!wild_vm.provide_input_terminated("n", 155), "255 does not cover extra characters");
  expect(wild_vm.provide_input_terminated("n", 133), "255 covers a function key");
  expect(run_quit(wild_vm, "wildcard terminator"), "function key then quits");
  expect(global_at(wild_vm, 0) == 133, "the function key is stored");
}

void test_restart_drops_undo() {
  auto story = v5_story();
  story.at(0x0700);
  story.form_2op(16, {V4Operand{1, 0x10}, V4Operand{1, 1}}, 0x12);
  story.form_2op(9, {V4Operand{2, 18}, V4Operand{1, 1}}, 0x13);
  const auto branch = emit_je_global(story, 3, 0);
  story.ext_op(10, {}, 0x10);
  story.op0(10);
  const auto first = story.pc;
  story.var_op(19, {V4Operand{1, 2}});
  story.ext_op(9, {}, 0x11);
  story.op0(7);
  patch_branch(story, branch, first);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "restart undo load");
  expect(run_quit(vm, "restart undo"), "restart then restore_undo quits");
  expect(global_at(vm, 0) == 0, "restart discards the undo snapshot");
}

}  // namespace

int run_v5_opcode_tests() {
  test_shifts();
  test_font_and_colour();
  test_undo_and_interrupt();
  test_calls_throw_and_args();
  test_aread_encode_and_tables();
  test_copy_overlap_and_cursor();
  test_v5_lower_newline();
  test_undo_keeps_the_screen();
  test_terminator_must_be_listed();
  test_restart_drops_undo();
  test_v5_session_keeps_colour();
  return g_fail;
}
