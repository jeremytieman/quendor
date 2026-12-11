#include "fixture_v3.hpp"
#include "fixture_v4.hpp"

#include "quendor/host_port.hpp"
#include "quendor/quetzal.hpp"
#include "quendor/vm.hpp"

#include <cstdint>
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

bool has_note(const quendor::StringHost& host, quendor::StringHost::ScreenNote::Kind kind, int a) {
  for (const auto& note : host.screen_notes) {
    if (note.kind == kind && note.a == a) {
      return true;
    }
  }
  return false;
}

using quendor::test::V4Operand;
using quendor::test::V4Story;

V4Story small_story() { return V4Story(0x0A00, 0x0600, 0x0700); }

void test_v4_calls() {
  auto story = small_story();
  story.routine_header(0x0800, 0);
  story.op1_large(11, 42);
  story.routine_header(0x0840, 1);
  story.op1_var(11, 1);
  story.routine_header(0x0880, 4);
  story.op1_var(11, 4);

  story.at(0x0700);
  story.op1_large(8, 0x0200, 0x10);
  story.op1_small(8, 0, 0x11);
  story.form_2op(25, {V4Operand{0, 0x0210}, V4Operand{1, 99}}, 0x12);
  story.var_op(12,
               {V4Operand{0, 0x0220}, V4Operand{1, 1}, V4Operand{1, 2}, V4Operand{1, 3},
                V4Operand{1, 9}},
               0x13, true);
  story.op0(10);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "V4 calls load");
  expect(vm.run(1000) == quendor::RunState::StoppedQuit, "V4 calls quit");
  if (vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }
  expect(global_at(vm, 0) == 42, "call_1s stores the routine result");
  expect(global_at(vm, 1) == 0, "call_1s of 0 stores false");
  expect(global_at(vm, 2) == 99, "call_2s passes one argument");
  expect(global_at(vm, 3) == 9, "call_vs2 passes the argument past the first type byte");
}

void test_read_char_and_timed_sread() {
  auto key_story = small_story();
  key_story.at(0x0700);
  key_story.var_op(22, {V4Operand{1, 1}}, 0x10);
  key_story.op0(10);
  quendor::StringHost host;
  host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Key, "", 65});
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(key_story.finish(), &err), "read_char load");
  expect(vm.run(100) == quendor::RunState::StoppedQuit, "read_char quit");
  expect(global_at(vm, 0) == 65, "read_char stores the ZSCII key");

  auto abort_story = small_story();
  abort_story.routine_header(0x0800, 0);
  abort_story.op0(0);
  abort_story.at(0x0700);
  abort_story.var_op(22, {V4Operand{1, 1}, V4Operand{1, 10}, V4Operand{0, 0x0200}}, 0x10);
  abort_story.op0(10);
  quendor::StringHost abort_host;
  abort_host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Timeout, "", 0});
  quendor::Vm abort_vm(abort_host);
  expect(abort_vm.load(abort_story.finish(), &err), "read_char timeout load");
  expect(abort_vm.run(100) == quendor::RunState::StoppedQuit, "read_char timeout quit");
  expect(global_at(abort_vm, 0) == 0, "read_char timeout true stores 0");

  auto again = small_story();
  again.routine_header(0x0800, 0);
  again.op0(1);
  again.at(0x0700);
  again.var_op(22, {V4Operand{1, 1}, V4Operand{1, 10}, V4Operand{0, 0x0200}}, 0x10);
  again.op0(10);
  quendor::StringHost again_host;
  again_host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Timeout, "", 0});
  again_host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Key, "", 66});
  quendor::Vm again_vm(again_host);
  expect(again_vm.load(again.finish(), &err), "read_char continue load");
  expect(again_vm.run(100) == quendor::RunState::StoppedQuit, "read_char continue quit");
  expect(global_at(again_vm, 0) == 66, "read_char keeps waiting after a false timeout");
  expect(!again_host.screen_notes.empty() &&
             again_host.screen_notes.back().kind == quendor::StringHost::ScreenNote::Kind::Redraw,
         "false timeout asks the host to redraw the input line");

  auto line = small_story();
  line.routine_header(0x0800, 0);
  line.op0(0);
  line.at(0x0700);
  line.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{0, V4Story::kParse}, V4Operand{1, 10},
                  V4Operand{0, 0x0200}});
  line.op0(10);
  quendor::StringHost line_host;
  line_host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Timeout, "", 0});
  quendor::Vm line_vm(line_host);
  expect(line_vm.load(line.finish(), &err), "timed sread abort load");
  expect(line_vm.run(100) == quendor::RunState::StoppedQuit, "timed sread abort quit");
  expect(line_vm.memory().read8(V4Story::kText + 1) == 0, "timed abort leaves an empty V4 text buffer");
  expect(line_vm.memory().read8(V4Story::kParse + 1) == 0, "timed abort parses no words");

  auto kept = small_story();
  kept.routine_header(0x0800, 0);
  kept.op0(1);
  kept.at(0x0700);
  kept.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{0, V4Story::kParse}, V4Operand{1, 10},
                  V4Operand{0, 0x0200}});
  kept.op0(10);
  quendor::StringHost kept_host;
  kept_host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Timeout, "H", 0});
  kept_host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Line, "i", 0});
  quendor::Vm kept_vm(kept_host);
  expect(kept_vm.load(kept.finish(), &err), "timed sread continue load");
  expect(kept_vm.run(100) == quendor::RunState::StoppedQuit, "timed sread continue quit");
  expect(kept_vm.memory().read8(V4Story::kText + 1) == 'h', "timed sread lowercases and keeps the partial");
  expect(kept_vm.memory().read8(V4Story::kText + 2) == 'i', "timed sread appends the finished line");
  expect(kept_vm.memory().read8(V4Story::kText + 3) == 0, "timed sread writes the V4 zero terminator");
  expect(kept_host.status_left.empty() && kept_host.status_right.empty(),
         "V4 sread does not draw a status line");
}

void test_scan_table_stream_and_sound() {
  auto story = small_story();
  story.image[V4Story::kScratch + 0] = 0x11;
  story.image[V4Story::kScratch + 1] = 0x11;
  story.image[V4Story::kScratch + 2] = 0x22;
  story.image[V4Story::kScratch + 3] = 0x22;
  story.image[V4Story::kScratch + 4] = 0x33;
  story.image[V4Story::kScratch + 5] = 0x33;
  story.image[V4Story::kScratch + 0x10] = 0x11;
  story.image[V4Story::kScratch + 0x11] = 0x22;
  story.image[V4Story::kScratch + 0x12] = 0x33;
  story.at(0x0700);
  story.var_op(23, {V4Operand{0, 0x2222}, V4Operand{0, V4Story::kScratch}, V4Operand{1, 3}}, 0x10,
               false, 2);
  story.var_op(23,
               {V4Operand{1, 0x22}, V4Operand{0, static_cast<quendor::Word>(V4Story::kScratch + 0x10)},
                V4Operand{1, 3}, V4Operand{1, 0x01}},
               0x11, false, 2);
  story.var_op(23, {V4Operand{0, 0x9999}, V4Operand{0, V4Story::kScratch}, V4Operand{1, 3}}, 0x12,
               false, 2);
  story.var_op(19, {V4Operand{1, 3}, V4Operand{0, 0x0460}});
  story.var_op(5, {V4Operand{1, 'H'}});
  story.var_op(5, {V4Operand{1, 'i'}});
  story.var_op(19, {V4Operand{0, 0xFFFD}});
  story.var_op(21, {V4Operand{1, 1}});
  story.op0(10);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "scan_table load");
  expect(vm.run(200) == quendor::RunState::StoppedQuit, "scan_table quit");
  if (vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }
  expect(global_at(vm, 0) == V4Story::kScratch + 2, "scan_table finds a word field");
  expect(global_at(vm, 1) == V4Story::kScratch + 0x11, "scan_table finds a byte field");
  expect(global_at(vm, 2) == 0, "scan_table stores 0 when the value is absent");
  expect(vm.memory().read16(0x0460) == 2, "V4 stream 3 stores the character count");
  expect(vm.memory().read8(0x0462) == 'H' && vm.memory().read8(0x0463) == 'i',
         "V4 stream 3 captures printed characters");
  expect(host.buffer.empty(), "V4 stream 3 still suppresses the screen");
  expect((vm.memory().read8(0x01) & 0x20) == 0, "sound_effect does not claim the sound bit");
  expect(vm.last_error().empty(), "sound_effect does not halt");
}

void test_v4_screen_opcodes() {
  auto story = small_story();
  story.at(0x0700);
  story.var_op(10, {V4Operand{1, 5}});
  story.var_op(11, {V4Operand{1, 1}});
  story.var_op(15, {V4Operand{1, 2}, V4Operand{1, 4}});
  story.var_op(16, {V4Operand{0, V4Story::kScratch}});
  story.var_op(17, {V4Operand{1, 3}});
  story.var_op(18, {V4Operand{1, 0}});
  story.var_op(5, {V4Operand{1, 'A'}});
  story.var_op(14, {V4Operand{1, 1}});
  story.var_op(13, {V4Operand{0, 0xFFFE}});
  story.var_op(13, {V4Operand{0, 0xFFFF}});
  story.op0(10);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "screen opcodes load");
  host.screen_notes.clear();
  expect(vm.run(200) == quendor::RunState::StoppedQuit, "screen opcodes quit");
  if (vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }
  expect(vm.memory().read16(V4Story::kScratch) == 2, "get_cursor stores the row");
  expect(vm.memory().read16(V4Story::kScratch + 2) == 4, "get_cursor stores the column");
  expect(has_note(host, quendor::StringHost::ScreenNote::Kind::Split, 5), "split_window notifies the host");
  expect(has_note(host, quendor::StringHost::ScreenNote::Kind::Style, 3 | 8),
         "upper window forces the fixed-pitch style bit");
  expect(has_note(host, quendor::StringHost::ScreenNote::Kind::Buffer, 0), "buffer_mode 0 reaches the host");
  expect(has_note(host, quendor::StringHost::ScreenNote::Kind::EraseLine, 0), "erase_line reaches the host");
  expect(has_note(host, quendor::StringHost::ScreenNote::Kind::EraseWindow, -2),
         "erase_window -2 reaches the host");
  expect(vm.screen().upper_lines == 0 && vm.screen().window == 0, "erase_window -1 unsplits");
  expect(vm.screen().cursor_row == 24 && vm.screen().cursor_col == 1,
         "V4 erase_window -1 puts the cursor at the bottom left");
  expect(!vm.screen().buffer_mode, "buffer_mode 0 stays off");
  expect(vm.screen().style == 3, "style 3 is reverse plus bold");
  expect(host.buffer.find('A') != std::string::npos, "upper-window print still reaches the host");

  auto grow = small_story();
  grow.at(0x0700);
  grow.var_op(15, {V4Operand{1, 3}, V4Operand{1, 6}});
  grow.op0(10);
  quendor::StringHost grow_host;
  quendor::Vm grow_vm(grow_host);
  expect(grow_vm.load(grow.finish(), &err), "lower-window set_cursor load");
  expect(grow_vm.run(50) == quendor::RunState::StoppedQuit, "lower-window set_cursor quit");
  expect(grow_vm.screen().window == 0 && grow_vm.screen().upper_lines == 0,
         "set_cursor in the lower window does not split");
  expect(grow_host.diagnostics.find("upper window") != std::string::npos,
         "set_cursor outside the upper window is diagnosed");

  auto styles = small_story();
  styles.at(0x0700);
  styles.var_op(10, {V4Operand{1, 1}});
  styles.var_op(11, {V4Operand{1, 1}});
  styles.var_op(17, {V4Operand{1, 1}});
  styles.var_op(17, {V4Operand{1, 2}});
  styles.op0(10);
  quendor::StringHost style_host;
  quendor::Vm style_vm(style_host);
  expect(style_vm.load(styles.finish(), &err), "style combine load");
  expect(style_vm.run(50) == quendor::RunState::StoppedQuit, "style combine quit");
  expect(style_vm.screen().style == (1 | 2), "nonzero text styles combine");

  auto keep = small_story();
  keep.at(0x0700);
  keep.var_op(10, {V4Operand{1, 5}});
  keep.var_op(13, {V4Operand{0, 0xFFFE}});
  keep.op0(10);
  quendor::StringHost keep_host;
  quendor::Vm keep_vm(keep_host);
  expect(keep_vm.load(keep.finish(), &err), "erase -2 load");
  expect(keep_vm.run(50) == quendor::RunState::StoppedQuit, "erase -2 quit");
  expect(keep_vm.screen().upper_lines == 5, "erase_window -2 keeps the split");
}

void test_v4_save_restore_and_v3_regression() {
  V4Story story(0x10100, 0x4000, 0x4000);
  story.routine_header(0x10000, 2);
  story.op0_store(5, 2);
  story.op1_var(11, 2);
  story.at(0x4000);
  story.op0_store(6, 0x12);
  story.form_2op(13, {V4Operand{1, 0x11}, V4Operand{0, 0xABCD}});
  story.form_2op(14, {V4Operand{0, 300}, V4Operand{1, 1}});
  story.var_op(0, {V4Operand{0, 0x4000}, V4Operand{0, 0xBEEF}}, 0x10);
  story.op0(10);

  const auto image = story.finish();
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(image, &err), "V4 save load");
  expect(vm.run(200) == quendor::RunState::StoppedQuit, "V4 save quit");
  if (vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }
  expect(global_at(vm, 0) == 1, "V4 save stores 1");
  expect(global_at(vm, 1) == 0xABCD, "V4 save story wrote a word global");
  expect(vm.objects().parent(300) == 1, "V4 save story linked object 300");
  expect(!host.save_slot.empty(), "V4 save wrote Quetzal");
  const auto saved = quendor::decode_quetzal(host.save_slot);
  expect(saved.ok, "V4 Quetzal decodes");
  expect(saved.save.resume_pc >= 0x10000, "V4 resume PC keeps the high byte");
  bool saw_local = false;
  const auto& stks = saved.save.stks_chunk;
  for (std::size_t i = 0; i + 1 < stks.size(); ++i) {
    if (stks[i] == 0xBE && stks[i + 1] == 0xEF) {
      saw_local = true;
    }
  }
  expect(stks.size() >= 3 && stks[0] == 0 && stks[1] == 0 && stks[2] == 0,
         "V4 save still starts with the dummy frame");
  expect(saw_local, "V4 stack frame keeps the 16-bit local");

  quendor::StringHost host2;
  host2.save_slot = host.save_slot;
  quendor::Vm vm2(host2);
  expect(vm2.load(image, &err), "V4 restore load");
  vm2.memory().write16(0x10, 0x0003);
  expect(vm2.run(200) == quendor::RunState::StoppedQuit, "V4 restore quit");
  if (vm2.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm2.last_error().c_str());
  }
  expect(global_at(vm2, 0) == 2, "V4 restore stores 2 and resumes after save");
  expect(global_at(vm2, 1) == 0xABCD, "V4 restore puts back dynamic memory");
  expect(vm2.objects().parent(300) == 1 && vm2.objects().child(1) == 300,
         "V4 restore puts back 2-byte object links");
  expect((vm2.memory().read16(0x10) & 0x0003) == 0x0003, "V4 restore preserves Flags 2 bits 0-1");

  auto failed = small_story();
  failed.at(0x0700);
  failed.op0_store(5, 0x10);
  failed.op0(10);
  quendor::StringHost fail_host;
  fail_host.save_ok = false;
  quendor::Vm fail_vm(fail_host);
  expect(fail_vm.load(failed.finish(), &err), "failed save load");
  expect(fail_vm.run(50) == quendor::RunState::StoppedQuit, "failed save quit");
  expect(global_at(fail_vm, 0) == 0, "V4 failed save stores 0");
  expect(fail_vm.last_error().empty(), "V4 failed save does not halt");

  quendor::StringHost v3_host;
  quendor::Vm v3(v3_host);
  expect(v3.load(quendor::test::make_save_v3(), &err), "V3 save regression load");
  expect(v3.run(100) == quendor::RunState::StoppedQuit, "V3 save regression quit");
  expect(v3_host.buffer == "S", "V3 save still branches and prints S");

  quendor::StringHost hello_host;
  quendor::Vm hello(hello_host);
  expect(hello.load(quendor::test::make_hello_v3(), &err), "V3 hello regression load");
  expect(hello.run(50) == quendor::RunState::StoppedQuit, "V3 hello regression quit");
  expect(hello_host.buffer == "Hello\n", "V3 hello still prints");
  expect(!hello_host.status_left.empty() || hello.screen().upper_lines == 0,
         "V3 screen split stays unused");
}

void test_v4_screen_session_and_v3_session() {
  auto story = small_story();
  story.at(0x0700);
  story.form_2op(13, {V4Operand{1, 0x11}, V4Operand{0, 0x1234}});
  story.var_op(10, {V4Operand{1, 4}});
  story.var_op(11, {V4Operand{1, 1}});
  story.var_op(15, {V4Operand{1, 2}, V4Operand{1, 5}});
  story.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{0, V4Story::kParse}});
  story.op0(10);

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "session story load");
  quendor::Vm::V4Header hdr;
  hdr.screen_height_lines = 24;
  hdr.screen_width_chars = 40;
  hdr.bold = true;
  hdr.italic = true;
  hdr.fixed_pitch = true;
  hdr.timed_input = true;
  vm.set_v4_header(hdr);
  expect(vm.run(50) == quendor::RunState::NeedInput, "session story waits");
  expect(vm.screen().upper_lines == 4 && vm.screen().cursor_row == 2 && vm.screen().cursor_col == 5,
         "session story left the cursor in the upper window");

  std::vector<quendor::Byte> blob;
  expect(vm.export_session(blob, &err) && blob.size() > 6, "V4 session exports");
  quendor::StringHost host2;
  quendor::Vm vm2(host2);
  expect(vm2.import_session(blob, &err), "V4 session imports");
  expect(vm2.screen().upper_lines == 4 && vm2.screen().window == 1, "V4 session restores the split");
  expect(vm2.screen().cursor_row == 2 && vm2.screen().cursor_col == 5, "V4 session restores the cursor");
  expect(vm2.memory().read8(0x21) == 40, "V4 session keeps the screen width");
  expect(vm2.memory().read8(0x01) == static_cast<quendor::Byte>(0x04 | 0x08 | 0x10 | 0x80),
         "V4 session keeps the capability bits");
  expect(vm2.v4_header().bold && vm2.v4_header().timed_input, "V4 session keeps the header record");
  bool replayed_split = false;
  for (const auto& note : host2.screen_notes) {
    if (note.kind == quendor::StringHost::ScreenNote::Kind::Split && note.a == 4) {
      replayed_split = true;
    }
  }
  expect(replayed_split, "V4 session replays the split to the host");
  expect(global_at(vm2, 1) == 0x1234, "V4 session restores dynamic memory");

  blob[4] = 1;
  quendor::StringHost host3;
  quendor::Vm vm3(host3);
  expect(vm3.import_session(blob, &err), "V1 session still imports");
  expect(vm3.screen().upper_lines == 0, "a V1 session does not invent an upper window");
  expect(global_at(vm3, 1) == 0x1234, "a V1 session still restores memory");
}

}  // namespace

void test_read_char_eof_stops() {
  auto story = small_story();
  story.at(0x0700);
  story.var_op(22, {V4Operand{1, 1}}, 0x10);
  // Jump back to the read so a stored 0 would spin.
  story.op1_large(12, 0xFFFB);
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "read_char eof load");
  const auto st = vm.run(10000);
  expect(st == quendor::RunState::StoppedQuit, "read_char eof stops the machine");
  expect(st != quendor::RunState::Running, "read_char eof does not spin to the instruction cap");
  expect(global_at(vm, 0) == 0, "read_char eof does not store a fake key");
  expect(vm.last_error().empty(), "read_char eof is not a fatal error");
}

void test_restore_inside_timer_clears_interrupt() {
  auto story = small_story();
  story.routine_header(0x0800, 0);
  story.op0_store(6, 0x10);
  story.op0(1);
  story.routine_header(0x0840, 0);
  story.op1_large(11, 7);
  story.at(0x0700);
  story.op0_store(5, 0x10);
  story.emit(0xC1);
  story.emit(0x9F);
  story.emit(0x10);
  story.emit(0x02);
  story.emit(0x80);
  story.emit(0x0F);
  story.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{0, V4Story::kParse}, V4Operand{1, 1},
                   V4Operand{0, 0x0200}});
  story.var_op(5, {V4Operand{1, 'S'}});
  story.op0(10);
  expect(story.pc == 0x0715, "timer-restore layout lands the success path at 0x0715");
  story.op1_large(8, 0x0210, 0x12);
  story.var_op(5, {V4Operand{1, 'R'}});
  story.op0(10);

  quendor::StringHost host;
  host.input_steps.push_back({quendor::StringHost::InputStep::Kind::Timeout, "", 0});
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "timer restore load");
  expect(vm.run(500) == quendor::RunState::StoppedQuit, "timer restore quit");
  if (vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s buffer [%s]\n", vm.last_error().c_str(), host.buffer.c_str());
  }
  expect(host.buffer.find('R') != std::string::npos, "restore inside the timer resumes after save");
  expect(host.buffer.find('S') == std::string::npos, "the abandoned read does not print S");
  expect(global_at(vm, 2) == 7, "the call after restore stores its result");
  expect(global_at(vm, 0) == 2, "restore stored 2");
}

int run_v4_opcode_tests() {
  test_v4_calls();
  test_read_char_and_timed_sread();
  test_scan_table_stream_and_sound();
  test_v4_screen_opcodes();
  test_v4_save_restore_and_v3_regression();
  test_v4_screen_session_and_v3_session();
  test_read_char_eof_stops();
  test_restore_inside_timer_clears_interrupt();
  return g_fail;
}
