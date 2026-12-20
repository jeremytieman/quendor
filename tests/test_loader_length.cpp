#include "quendor/header.hpp"
#include "quendor/loader.hpp"
#include "quendor/memory.hpp"
#include "quendor/vm.hpp"
#include "quendor/host_port.hpp"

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

int length_divisor(quendor::Byte version) {
  if (version >= 6) {
    return 8;
  }
  if (version >= 4) {
    return 4;
  }
  return 2;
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

void set_claimed_length(std::vector<quendor::Byte>& img, std::size_t story_len) {
  const int divisor = length_divisor(img[0]);
  write16(img, 0x1A, static_cast<quendor::Word>(story_len / static_cast<std::size_t>(divisor)));
}

void pad_with(std::vector<quendor::Byte>& img, std::size_t disk, quendor::Byte fill) {
  img.resize(disk, fill);
}

void test_v5_padded_disk_image() {
  // Beyond Zork-style dump: header length 65347 * 4 = 261388, disk 276480
  // of trailing 0x5e padding. 261388 is inside the 262144-byte V5 cap.
  constexpr std::size_t kStory = 65347u * 4u;
  constexpr std::size_t kDisk = 276480u;
  auto img = minimal_story(5, kStory);
  set_claimed_length(img, kStory);
  pad_with(img, kDisk, 0x5e);
  expect(img.size() == kDisk, "padded V5 dump is 276480 bytes on disk");
  expect(img.size() > 256u * 1024u, "padded V5 dump is past the 256KB disk size");

  quendor::Memory mem;
  const auto loaded = quendor::load_story_bytes(mem, img);
  expect(loaded.ok, "V5 accepts a padded dump whose header length is within 256KB");
  expect(loaded.header.file_length == kStory, "V5 header length reconstructs 261388");
  expect(mem.size() == kStory, "loader drops trailing 0x5e padding from the image");
  expect(mem.read8(static_cast<quendor::Address>(kStory - 1)) == 0,
         "the last story byte is kept");

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(img, &err), "Vm loads the padded V5 dump");
  expect(vm.memory().size() == kStory, "Vm memory is the header story length");
  expect(vm.original_image().size() == kStory, "restart image drops the padding too");
}

void test_other_versions_use_header_length() {
  quendor::Memory mem;

  auto v3 = minimal_story(3, 100000);
  set_claimed_length(v3, 100000);
  pad_with(v3, 128u * 1024u + 64u, 0x5e);
  const auto v3load = quendor::load_story_bytes(mem, v3);
  expect(v3load.ok, "V3 accepts padding that pushes the disk image past 128KB");
  expect(mem.size() == 100000, "V3 image is the header story length");

  auto v4 = minimal_story(4, 200000);
  set_claimed_length(v4, 200000);
  pad_with(v4, 256u * 1024u + 32u, 0x11);
  const auto v4load = quendor::load_story_bytes(mem, v4);
  expect(v4load.ok, "V4 accepts padding that pushes the disk image past 256KB");
  expect(mem.size() == 200000, "V4 image is the header story length");

  auto v6 = minimal_story(6, 400000);
  set_claimed_length(v6, 400000);
  pad_with(v6, 512u * 1024u + 16u, 0x22);
  const auto v6load = quendor::load_story_bytes(mem, v6);
  expect(v6load.ok, "V6 accepts padding that pushes the disk image past 512KB");
  expect(mem.size() == 400000, "V6 image is the header story length");
}

void test_zero_length_falls_back_to_disk() {
  quendor::Memory mem;
  auto v5_ok = minimal_story(5, 256);
  expect(quendor::load_story_bytes(mem, v5_ok).ok, "zero length field still loads a short V5 story");
  expect(mem.size() == 256, "zero length field keeps the on-disk size");

  auto v5_max = minimal_story(5, 256u * 1024u);
  expect(quendor::load_story_bytes(mem, std::move(v5_max)).ok,
         "zero length field still accepts a 256KB V5 story");

  auto v5_over = minimal_story(5, 256u * 1024u + 1u);
  const auto over = quendor::load_story_bytes(mem, std::move(v5_over));
  expect(!over.ok, "zero length field still rejects V5 disk size 256KB+1");
  expect(over.error == "story exceeds version maximum length",
         "oversized zero-length V5 names the version cap");

  auto v3_over = minimal_story(3, 128u * 1024u + 1u);
  expect(!quendor::load_story_bytes(mem, std::move(v3_over)).ok,
         "zero length field still rejects V3 disk size 128KB+1");
}

void test_rejection_cases() {
  quendor::Memory mem;

  auto truncated = minimal_story(5, 1024);
  set_claimed_length(truncated, 2048);
  const auto trunc = quendor::load_story_bytes(mem, truncated);
  expect(!trunc.ok, "header length past the on-disk size is rejected");
  expect(trunc.error == "story truncated before header file length",
         "truncated story names the header length");

  auto short_claim = minimal_story(5, 256);
  write16(short_claim, 0x1A, 8);  // 8 * 4 = 32 bytes, shorter than the header
  const auto tiny = quendor::load_story_bytes(mem, short_claim);
  expect(!tiny.ok, "header length shorter than 64 bytes is rejected");
  expect(tiny.error == "header file length is shorter than the header",
         "short header length names the header");

  auto v6_over = minimal_story(6, 512u * 1024u + 8u);
  const auto over = quendor::load_story_bytes(mem, v6_over);
  expect(!over.ok, "V6 disk image past 512KB with a zero length field is rejected");
  expect(over.error == "story exceeds version maximum length",
         "oversized V6 names the version cap");

  auto v5_disk_over_zero = minimal_story(5, 256u * 1024u + 80u);
  const auto disk_over = quendor::load_story_bytes(mem, v5_disk_over_zero);
  expect(!disk_over.ok, "V5 disk image past 256KB with a zero length field is rejected");

  auto static_past = minimal_story(5, 128);
  set_claimed_length(static_past, 128);
  write16(static_past, 0x0E, 200);
  pad_with(static_past, 256, 0x5e);
  const auto past = quendor::load_story_bytes(mem, static_past);
  expect(!past.ok, "static memory past the header story length is rejected");
}

void test_exact_disk_match_keeps_bytes() {
  auto img = minimal_story(5, 512);
  set_claimed_length(img, 512);
  img[511] = 0xAB;
  quendor::Memory mem;
  const auto loaded = quendor::load_story_bytes(mem, img);
  expect(loaded.ok, "header length equal to the disk size loads");
  expect(mem.size() == 512, "matching header length keeps the whole file");
  expect(mem.read8(511) == 0xAB, "the last byte of an unpadded story is kept");
}

}  // namespace

int run_loader_length_tests() {
  test_v5_padded_disk_image();
  test_other_versions_use_header_length();
  test_zero_length_falls_back_to_disk();
  test_rejection_cases();
  test_exact_disk_match_keeps_bytes();
  return g_fail;
}
