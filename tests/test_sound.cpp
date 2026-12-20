#include "fixture_blorb.hpp"
#include "fixture_v4.hpp"

#include "quendor/aiff.hpp"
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

using quendor::test::V4Operand;
using quendor::test::V4Story;

quendor::Word global_at(const quendor::Vm& vm, int index) {
  return vm.memory().read16(vm.header().globals + static_cast<quendor::Address>(index) * 2);
}

std::vector<quendor::Byte> sound_blorb() {
  std::vector<quendor::test::BlorbPiece> pieces;
  quendor::test::BlorbPiece aiff;
  aiff.type = "FORM";
  aiff.data = quendor::test::make_aiff_form(1, 1, 8, 22050, {0x11});
  pieces.push_back(aiff);
  quendor::test::BlorbPiece ogg;
  ogg.type = "OGGV";
  ogg.data = {'O', 'g', 'g', 'S'};
  pieces.push_back(ogg);
  quendor::test::BlorbPiece loop;
  loop.type = "Loop";
  quendor::test::append_be32(loop.data, 3);
  quendor::test::append_be32(loop.data, 0);
  pieces.push_back(loop);
  return quendor::test::make_blorb(
      pieces, {quendor::test::BlorbIndexSpec{"Snd ", 3, 0}, quendor::test::BlorbIndexSpec{"Snd ", 4, 1}});
}

V4Story sound_story(quendor::Byte version) {
  V4Story story(0x0C00, 0x0900, 0x0700, version);
  story.image[0x10] = 0x00;
  story.image[0x11] = 0x80;  // Flags 2 bit 7: game wants sound
  return story;
}

void test_bleep_and_silent_host() {
  auto story = sound_story(5);
  story.at(0x0700);
  story.var_op(21, {V4Operand{1, 1}});
  story.op0(10);
  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(story.finish(), &err), "bleep story loads");
  expect(vm.run(20) == quendor::RunState::StoppedQuit, "bleep does not halt");
  expect(host.sound_commands.size() == 1 && host.sound_commands[0].number == 1,
         "sound_effect 1 asks the host to bleep");
  expect((vm.memory().read16(0x10) & 0x0080) == 0, "sound request is cleared without a player");
}

void test_sample_and_music_channels() {
  auto story = sound_story(5);
  story.routine_header(0x0800, 0);
  story.form_2op(13, {V4Operand{1, 16}, V4Operand{1, 9}});
  story.op0(0);
  story.at(0x0700);
  // Start AIFF sample 3, then Ogg music 4. They must not stop each other.
  story.var_op(21, {V4Operand{1, 3}, V4Operand{1, 2}, V4Operand{0, 0x02FF}, V4Operand{0, 0x0200}});
  story.var_op(21, {V4Operand{1, 4}, V4Operand{1, 2}, V4Operand{1, 8}});
  story.var_op(4, {V4Operand{0, V4Story::kText}, V4Operand{0, V4Story::kParse}});
  story.op0(10);

  quendor::StringHost host;
  host.sounds_enabled = true;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load_with_blorb(story.finish(), sound_blorb(), &err), "sound story loads with Blorb");
  expect((vm.memory().read16(0x10) & 0x0080) != 0, "sound request stays when the host can play");
  expect(vm.run(40) == quendor::RunState::NeedInput, "sample and music start");

  int starts = 0;
  bool saw_sample = false;
  bool saw_music = false;
  bool sample_stopped_by_music = false;
  for (const auto& cmd : host.sound_commands) {
    if (cmd.effect == 2 && cmd.number == 3) {
      saw_sample = cmd.channel == quendor::HostPort::SoundChannel::Sample &&
                   cmd.format == quendor::HostPort::SoundFormat::Aiff && cmd.repeats == 2 &&
                   cmd.volume == 255;
      ++starts;
    }
    if (cmd.effect == 2 && cmd.number == 4) {
      saw_music = cmd.channel == quendor::HostPort::SoundChannel::Music &&
                  cmd.format == quendor::HostPort::SoundFormat::Ogg;
      ++starts;
    }
    if (cmd.effect == 3 && cmd.number == 3) {
      sample_stopped_by_music = true;
    }
  }
  expect(starts == 2 && saw_sample && saw_music, "AIFF is a sample and Ogg is music");
  expect(!sample_stopped_by_music, "starting music does not stop the sample");

  vm.sound_finished(quendor::HostPort::SoundChannel::Sample);
  expect(global_at(vm, 0) == 9, "sample finish routine runs after a natural end");
  expect(vm.state() == quendor::RunState::NeedInput, "the finish routine returns to the pending read");
}

void test_replace_does_not_callback() {
  auto story = sound_story(5);
  story.routine_header(0x0800, 0);
  story.form_2op(13, {V4Operand{1, 16}, V4Operand{1, 4}});
  story.op0(0);
  story.at(0x0700);
  story.var_op(21, {V4Operand{1, 3}, V4Operand{1, 2}, V4Operand{1, 8}, V4Operand{0, 0x0200}});
  story.var_op(21, {V4Operand{1, 3}, V4Operand{1, 2}, V4Operand{1, 8}});
  story.op0(10);

  quendor::StringHost host;
  host.sounds_enabled = true;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load_with_blorb(story.finish(), sound_blorb(), &err), "replace story loads");
  expect(vm.run(40) == quendor::RunState::StoppedQuit, "second sample start replaces the first");
  expect(global_at(vm, 0) == 0, "replacing a sample does not call its finish routine");
  bool stopped = false;
  for (const auto& cmd : host.sound_commands) {
    if (cmd.effect == 3 && cmd.number == 3) {
      stopped = true;
    }
  }
  expect(stopped, "the replaced sample is stopped");
}

void test_v3_loop_chunk() {
  V4Story story(0x0C00, 0x0900, 0x0700, 3);
  story.at(0x0700);
  story.var_op(21, {V4Operand{1, 3}, V4Operand{1, 2}, V4Operand{1, 8}});
  story.op0(10);
  quendor::StringHost host;
  host.sounds_enabled = true;
  quendor::Vm vm(host);
  std::string err;
  auto image = story.finish();
  const quendor::Word scaled = static_cast<quendor::Word>(image.size() / 2);
  image[0x1A] = static_cast<quendor::Byte>((scaled >> 8) & 0xFF);
  image[0x1B] = static_cast<quendor::Byte>(scaled & 0xFF);
  expect(vm.load_with_blorb(image, sound_blorb(), &err), "V3 sound story loads");
  expect(vm.run(20) == quendor::RunState::StoppedQuit, "V3 sample starts");
  bool forever = false;
  for (const auto& cmd : host.sound_commands) {
    if (cmd.effect == 2 && cmd.number == 3 && cmd.repeats == 255) {
      forever = true;
    }
  }
  expect(forever, "V3 Loop value 0 repeats the sample forever");
}

void test_aiff_decode() {
  const auto form = quendor::test::make_aiff_form(1, 2, 16, 22050, {0x00, 0x10, 0xFF, 0xF0});
  const auto pcm = quendor::decode_aiff(form.data(), form.size());
  expect(pcm.ok && pcm.channels == 1 && pcm.sample_rate == 22050, "synthetic AIFF decodes");
  expect(pcm.samples.size() == 2 && pcm.samples[0] == 0x0010, "AIFF 16-bit samples are big-endian");
}

void test_stop_all() {
  auto story = sound_story(5);
  story.at(0x0700);
  story.var_op(21, {V4Operand{1, 3}, V4Operand{1, 2}});
  story.var_op(21, {V4Operand{1, 0}, V4Operand{1, 3}});
  story.op0(10);
  quendor::StringHost host;
  host.sounds_enabled = true;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load_with_blorb(story.finish(), sound_blorb(), &err), "stop-all story loads");
  expect(vm.run(20) == quendor::RunState::StoppedQuit, "stop-all runs");
  bool stop_all = false;
  for (const auto& cmd : host.sound_commands) {
    if (cmd.number == 0 && cmd.effect == 3) {
      stop_all = true;
    }
  }
  expect(stop_all, "sound_effect 0 3 stops every channel");
}

}  // namespace

int run_sound_tests() {
  test_bleep_and_silent_host();
  test_sample_and_music_channels();
  test_replace_does_not_callback();
  test_v3_loop_chunk();
  test_aiff_decode();
  test_stop_all();
  return g_fail;
}
