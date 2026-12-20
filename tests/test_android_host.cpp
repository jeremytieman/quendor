#include "android_host.hpp"
#include "jni_sound.hpp"
#include "fixture_v3.hpp"
#include "fixture_v4.hpp"
#include "utf16_utf8.hpp"

#include "quendor/font3.hpp"
#include "quendor/vm.hpp"
#include "quendor/zscii_utf8.hpp"

#include <cstdio>
#include <cstring>
#include <string>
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

void test_utf16_emoji_is_utf8() {
  const std::uint16_t grin[] = {0xD83D, 0xDE00};
  const std::string utf8 = quendor::utf16_to_utf8(grin, 2);
  expect(utf8.size() == 4 && static_cast<unsigned char>(utf8[0]) == 0xF0 &&
             static_cast<unsigned char>(utf8[1]) == 0x9F &&
             static_cast<unsigned char>(utf8[2]) == 0x98 &&
             static_cast<unsigned char>(utf8[3]) == 0x80,
         "a supplementary character is one UTF-8 code point");
  const std::uint16_t ascii[] = {'H', 'i'};
  expect(quendor::utf16_to_utf8(ascii, 2) == "Hi", "BMP ASCII stays one byte");
  const std::uint16_t trailing[] = {0xD800};
  const std::string trailing_utf8 = quendor::utf16_to_utf8(trailing, 1);
  expect(trailing_utf8.size() == 3 && static_cast<unsigned char>(trailing_utf8[0]) == 0xEF &&
             static_cast<unsigned char>(trailing_utf8[1]) == 0xBF &&
             static_cast<unsigned char>(trailing_utf8[2]) == 0xBD,
         "a trailing surrogate becomes U+FFFD");
  const std::uint16_t lone[] = {'A', 0xDFFF};
  const std::string lone_utf8 = quendor::utf16_to_utf8(lone, 2);
  expect(lone_utf8.size() == 4 && lone_utf8[0] == 'A' &&
             static_cast<unsigned char>(lone_utf8[1]) == 0xEF,
         "a lone low surrogate becomes U+FFFD");
  const std::uint16_t nuls[] = {'A', 0, 'B'};
  expect(quendor::utf16_to_utf8(nuls, 3) == "AB", "embedded NULs are stripped");
}

void test_host_buffer() {
  quendor::AndroidHost host;
  host.print_char('H');
  host.print_char('i');
  host.print_char(13);
  host.print_char(155);  // ä
  host.draw_status("West of House", "Score: 0/350   Moves: 1");
  host.diagnostic("restore: not a Quetzal save");
  host.fatal("halt");

  std::string ignored;
  expect(!host.read_line(ignored) && ignored.empty(), "android read_line defers to the UI");
  expect(host.take_text() == std::string("Hi\n") + quendor::zscii_to_utf8(155),
         "android host buffers UTF-8 text");
  expect(host.take_text().empty(), "take_text drains the buffer");
  expect(host.status_left() == "West of House", "status location is kept whole for the view");
  expect(host.status_right() == "Score: 0/350   Moves: 1", "status score text matches the core");
  expect(host.take_diagnostics() == "restore: not a Quetzal save", "diagnostic is recorded");
  expect(host.fatal_message() == "halt", "fatal message is recorded");

  std::vector<std::uint8_t> saved;
  expect(!host.save_quetzal(std::vector<std::uint8_t>{1, 2, 3}), "save without a callback fails");
  host.save_fn = [&](const std::vector<std::uint8_t>& data) {
    saved = data;
    return true;
  };
  expect(host.save_quetzal(std::vector<std::uint8_t>{9, 8}) && saved.size() == 2 && saved[0] == 9,
         "save callback receives the Quetzal bytes");

  std::vector<std::uint8_t> restored;
  expect(!host.restore_quetzal(restored) && restored.empty(), "restore without a callback fails");
  host.restore_fn = [](std::vector<std::uint8_t>& out) {
    out = {4, 5, 6};
    return true;
  };
  expect(host.restore_quetzal(restored) && restored.size() == 3 && restored[2] == 6,
         "restore callback fills the buffer");
  host.restore_fn = [](std::vector<std::uint8_t>& out) {
    out = {1};
    return false;
  };
  expect(!host.restore_quetzal(restored), "restore callback can cancel");
}

void test_score_probe_stays_off_the_screen() {
  quendor::AndroidHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_score_probe_v3(), &err), "android score probe load");
  vm.memory().write16(0x10, 1);
  expect(vm.run(1000) == quendor::RunState::NeedInput, "android host stops at the real prompt");
  expect(vm.score_probe_count() == 1, "hidden score probe still runs");
  const std::string shown = host.take_text();
  expect(shown.find("possible") == std::string::npos, "probe text never reaches the android host");
  expect(host.status_right() == "Score: 10/400   Moves: 5", "status shows the probed maximum");
  expect(vm.provide_input("look"), "android host accepts the real line");
  expect(vm.run(1000) == quendor::RunState::NeedInput, "play continues after the probe");
  expect(vm.score_probe_count() == 1, "the second prompt does not probe again");
  const std::string after = host.take_text();
  expect(after.find("out of a possible") != std::string::npos, "the real score command is shown once");
}

void test_save_and_bad_restore() {
  quendor::AndroidHost host;
  std::vector<std::uint8_t> saved;
  host.save_fn = [&](const std::vector<std::uint8_t>& data) {
    saved = data;
    return true;
  };
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(quendor::test::make_save_v3(), &err), "save opcode load");
  expect(vm.run(1000) == quendor::RunState::StoppedQuit, "save opcode quits after success");
  expect(saved.size() >= 12 && std::memcmp(saved.data(), "FORM", 4) == 0 &&
             std::memcmp(saved.data() + 8, "IFZS", 4) == 0,
         "save callback receives a Quetzal FORM/IFZS file");
  expect(host.take_text().find('S') != std::string::npos, "successful save prints S");

  quendor::AndroidHost bad;
  bad.restore_fn = [](std::vector<std::uint8_t>& out) {
    out = {1, 2, 3, 4, 5, 6, 7, 8};
    return true;
  };
  quendor::Vm bad_vm(bad);
  expect(bad_vm.load(quendor::test::make_restore_v3(), &err), "bad restore load");
  expect(bad_vm.run(1000) == quendor::RunState::StoppedQuit, "bad restore still quits");
  const std::string shown = bad.take_text();
  expect(shown.find('N') != std::string::npos && shown.find('Y') == std::string::npos,
         "bad file takes the failure branch");
  expect(bad.take_diagnostics().find("restore") != std::string::npos,
         "bad file is reported and is not fatal");
  expect(bad.fatal_message().empty() && bad_vm.last_error().empty(), "bad restore leaves no fatal error");

  quendor::AndroidHost cancelled;
  cancelled.restore_fn = [](std::vector<std::uint8_t>& out) {
    out.clear();
    return false;
  };
  quendor::Vm cancel_vm(cancelled);
  expect(cancel_vm.load(quendor::test::make_restore_v3(), &err), "cancelled restore load");
  expect(cancel_vm.run(1000) == quendor::RunState::StoppedQuit, "cancelled restore quits");
  expect(cancelled.take_text().find('N') != std::string::npos, "cancel takes the failure branch");
  expect(cancelled.take_diagnostics().empty(), "cancel does not add a diagnostic");
  expect(cancel_vm.score_probe_count() == 0, "restore does not run the score probe");
}

void test_v4_upper_window_and_key() {
  quendor::AndroidHost host;
  quendor::Vm vm(host);
  std::string err;
  quendor::test::V4Story story(0x0A00, 0x0600, 0x0700);
  story.at(0x0700);
  story.var_op(10, {quendor::test::V4Operand{1, 1}});
  story.var_op(11, {quendor::test::V4Operand{1, 1}});
  story.var_op(15, {quendor::test::V4Operand{1, 1}, quendor::test::V4Operand{1, 1}});
  story.var_op(17, {quendor::test::V4Operand{1, 2}});
  story.var_op(5, {quendor::test::V4Operand{1, 'H'}});
  story.var_op(11, {quendor::test::V4Operand{1, 0}});
  story.var_op(5, {quendor::test::V4Operand{1, 'L'}});
  story.op0(10);
  expect(vm.load(story.finish(), &err), "android V4 screen load");
  expect(vm.run(100) == quendor::RunState::StoppedQuit, "android V4 screen quit");
  if (vm.state() != quendor::RunState::StoppedQuit) {
    std::fprintf(stderr, "  err: %s\n", vm.last_error().c_str());
  }
  const std::string upper = host.upper_text();
  expect(!upper.empty() && upper[0] == 'H', "android upper window holds H");
  expect(host.take_text() == "L", "android lower window holds L and not the upper text");
  const auto styles = host.upper_style_table();
  expect(styles.size() >= 2 && (styles[0] & 2) != 0, "android upper window records bold");
  expect(host.status_left().empty(), "android V4 does not draw a status line");

  std::uint16_t key = 0;
  host.key_fn = [](std::uint16_t& zscii, int) {
    zscii = 65;
    return 1;
  };
  expect(host.read_key(key, 5) == 1 && key == 65, "android read_key uses the callback");
  std::string line;
  expect(host.read_line_timed(line, 0) == 0, "untimed android read still defers to the IME");
  host.line_fn = [](std::string& out, std::uint16_t& terminator, int) {
    out = "look";
    terminator = 13;
    return 1;
  };
  expect(host.read_line_timed(line, 10) == 1 && line == "look", "timed android line uses the callback");
}

void test_v4_style_length_is_utf16() {
  quendor::AndroidHost host;
  host.screen_set_style(2);
  host.print_char(155);
  host.print_char('!');
  const std::string text = host.take_text();
  const auto table = host.take_style_table();
  expect(text.size() == 3 && static_cast<unsigned char>(text[0]) == 0xC3, "a-diaeresis is two UTF-8 bytes");
  expect(table.size() == 2 && table[0] == 2 && table[1] == 2,
         "style length counts UTF-16 units, not UTF-8 bytes");
}

void test_v4_session_resumes_upper_window() {
  quendor::test::V4Story story(0x0A00, 0x0600, 0x0700);
  story.at(0x0700);
  story.var_op(10, {quendor::test::V4Operand{1, 1}});
  story.var_op(11, {quendor::test::V4Operand{1, 1}});
  story.var_op(15, {quendor::test::V4Operand{1, 1}, quendor::test::V4Operand{1, 1}});
  story.var_op(4, {quendor::test::V4Operand{0, quendor::test::V4Story::kText},
                   quendor::test::V4Operand{0, quendor::test::V4Story::kParse}});
  story.var_op(5, {quendor::test::V4Operand{1, 'H'}});
  story.op0(10);

  quendor::AndroidHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "resume story load");
  quendor::Vm::V4Header hdr;
  hdr.screen_height_lines = 24;
  hdr.screen_width_chars = 40;
  hdr.bold = true;
  hdr.italic = true;
  hdr.fixed_pitch = true;
  hdr.timed_input = true;
  vm.set_v4_header(hdr);
  expect(vm.run(100) == quendor::RunState::NeedInput, "resume story waits");
  std::vector<quendor::Byte> blob;
  expect(vm.export_session(blob, &err), "resume story exports");

  quendor::AndroidHost host2;
  quendor::Vm vm2(host2);
  expect(vm2.import_session(blob, &err), "resume story imports into a fresh host");
  expect(vm2.memory().read8(0x21) == 40, "imported width stays 40");
  expect(vm2.memory().read8(0x01) == static_cast<quendor::Byte>(0x04 | 0x08 | 0x10 | 0x80),
         "imported capability bits stay set");
  expect(host2.upper_lines() == 1, "imported split is replayed to the host");
  expect(vm2.provide_input("x"), "resume accepts the pending line");
  expect(vm2.run(100) == quendor::RunState::StoppedQuit, "resume finishes the story");
  const std::string upper = host2.upper_text();
  expect(!upper.empty() && upper[0] == 'H', "the next upper-window print is kept");
}

void test_v4_quetzal_callback() {
  quendor::AndroidHost host;
  std::vector<std::uint8_t> saved;
  host.save_fn = [&](const std::vector<std::uint8_t>& data) {
    saved = data;
    return true;
  };
  quendor::test::V4Story story(0x0A00, 0x0600, 0x0700);
  story.at(0x0700);
  story.op0_store(5, 0x10);
  story.op0(10);
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "android V4 save load");
  expect(vm.run(50) == quendor::RunState::StoppedQuit, "android V4 save quit");
  expect(vm.memory().read16(vm.header().globals) == 1, "android V4 save stores 1");
  expect(saved.size() >= 12 && std::memcmp(saved.data(), "FORM", 4) == 0 &&
             std::memcmp(saved.data() + 8, "IFZS", 4) == 0,
         "android V4 save callback receives Quetzal");
}

}  // namespace

void test_v5_font3_and_colour() {
  quendor::AndroidHost host;
  host.screen_set_colour(6, 2);
  host.screen_set_font(3);
  host.screen_split(1);
  host.set_grid_columns(4);
  host.screen_set_window(1);
  host.screen_set_cursor(1, 1);
  host.print_char(33);
  const std::string arrow = quendor::font3_utf8(33);
  expect(host.upper_text().find(arrow) != std::string::npos, "upper window draws font 3 as an arrow");
  const auto table = host.upper_style_table();
  expect(!table.empty() && (table[0] & 8) != 0, "font 3 forces a monospace style bit");
  expect(((table[0] >> 16) & 0xFF) == 6, "upper cell keeps the foreground colour");
  expect(((table[0] >> 24) & 0xFF) == 2, "upper cell keeps the background colour");

  host.screen_set_window(0);
  host.screen_set_font(1);
  host.screen_set_colour(9, 2);
  host.print_unicode(0x03B1);
  const std::string text = host.take_text();
  expect(text == quendor::utf8_of(0x03B1), "print_unicode reaches the lower window");
  const auto styles = host.take_style_table();
  expect(!styles.empty() && ((styles[0] >> 16) & 0xFF) == 9, "lower run keeps the foreground colour");
}

void test_v5_terminator_list_expands_wildcard() {
  quendor::AndroidHost host;
  std::string line;
  std::uint16_t terminator = 0;
  const std::vector<std::uint16_t> table = {255, 32};
  expect(host.read_line_terminated(line, terminator, 0, table) == 0, "untimed read still waits");
  const auto codes = host.terminators();
  auto has = [&](int code) {
    for (const int item : codes) {
      if (item == code) {
        return true;
      }
    }
    return false;
  };
  expect(has(129) && has(132) && has(133) && has(144) && has(145) && has(154),
         "255 expands to cursor, function, and keypad codes");
  expect(has(252) && has(254) && has(32), "255 expands to mouse codes and keeps a listed character");
  expect(!has(255) && !has(155), "the wildcard itself and extra characters are not keys");
}

void test_sound_signature_and_availability() {
  expect(std::string(kQuendorOnSoundSignature) == "(IIIIII[B)V",
         "JNI onSound takes six ints and a byte array");
  quendor::AndroidHost host;
  host.sound_fn = [](const quendor::HostPort::SoundCommand&) {};
  expect(!host.sound_available(), "sound stays unavailable until JNI binds onSound");
  host.sound_ready = true;
  expect(host.sound_available(), "sound is available after the JNI method is bound");
}

int run_android_host_tests() {
  test_utf16_emoji_is_utf8();
  test_host_buffer();
  test_score_probe_stays_off_the_screen();
  test_save_and_bad_restore();
  test_v4_upper_window_and_key();
  test_v4_style_length_is_utf16();
  test_v4_session_resumes_upper_window();
  test_v4_quetzal_callback();
  test_v5_font3_and_colour();
  test_v5_terminator_list_expands_wildcard();
  test_sound_signature_and_availability();
  return g_fail;
}
