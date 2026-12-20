#include "fixture_blorb.hpp"

#include "quendor/host_port.hpp"
#include "quendor/story_package.hpp"
#include "quendor/vm.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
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

std::vector<quendor::Byte> minimal_v5(std::size_t size) {
  std::vector<quendor::Byte> img(size, 0);
  img[0] = 5;
  img[0x04] = 0x00;
  img[0x05] = 0x40;
  img[0x06] = 0x00;
  img[0x07] = 0x40;
  img[0x0E] = 0x00;
  img[0x0F] = 0x40;
  img[0x02] = 0x00;
  img[0x03] = 0x13;  // release 19
  img[0x12] = '8';
  img[0x13] = '7';
  img[0x14] = '1';
  img[0x15] = '1';
  img[0x16] = '2';
  img[0x17] = '5';
  write16(img, 0x1C, 0xA0CB);
  if (size > 0x40) {
    img[0x40] = 0xBA;
  }
  return img;
}

void write_file(const std::filesystem::path& path, const std::vector<quendor::Byte>& bytes) {
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<quendor::Byte> picture_blorb(bool with_ifhd, quendor::Word release, const char* serial,
                                         quendor::Word checksum) {
  std::vector<quendor::test::BlorbPiece> pieces;
  quendor::test::BlorbPiece png;
  png.type = "PNG ";
  png.data = quendor::test::make_png_stub();
  pieces.push_back(png);
  if (with_ifhd) {
    quendor::test::BlorbPiece ifhd;
    ifhd.type = "IFhd";
    ifhd.data = quendor::test::make_ifhd(release, serial, checksum);
    pieces.push_back(ifhd);
  }
  return quendor::test::make_blorb(pieces, {quendor::test::BlorbIndexSpec{"Pict", 1, 0}});
}

std::vector<quendor::Byte> zcode_blorb(const std::vector<quendor::Byte>& story) {
  std::vector<quendor::test::BlorbPiece> pieces;
  quendor::test::BlorbPiece zcod;
  zcod.type = "ZCOD";
  zcod.data = story;
  pieces.push_back(zcod);
  quendor::test::BlorbPiece png;
  png.type = "PNG ";
  png.data = quendor::test::make_png_stub();
  pieces.push_back(png);
  return quendor::test::make_blorb(
      pieces, {quendor::test::BlorbIndexSpec{"Exec", 0, 0}, quendor::test::BlorbIndexSpec{"Pict", 1, 1}});
}

void test_unpack_zblorb_and_padding() {
  constexpr std::size_t kStory = 65347u * 4u;
  auto story = minimal_v5(kStory);
  write16(story, 0x1A, 65347);
  story.resize(276480u, 0x5e);
  const auto blorb = zcode_blorb(story);

  const auto pkg = quendor::unpack_story_bytes(blorb);
  expect(pkg.ok && pkg.has_blorb, "a zblorb unpacks its ZCOD and resources");
  expect(pkg.story.size() == 276480u, "unpack keeps the embedded bytes until the story loader runs");
  expect(pkg.blorb.picture(1) != nullptr, "embedded picture stays in the index");

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load(blorb, &err), "Vm loads a sniffed zblorb");
  expect(vm.memory().size() == kStory, "embedded padded story is trimmed to the header length");
  expect(vm.has_blorb() && vm.blorb().picture(1) != nullptr, "Vm keeps the Blorb index");
}

void test_companion_match_and_mismatch() {
  auto story = minimal_v5(128);
  write16(story, 0x1A, 32);
  auto good = picture_blorb(true, 19, "871125", 0xA0CB);
  const auto paired = quendor::attach_companion_blorb(story, good);
  expect(paired.ok && paired.has_blorb, "matching IFhd accepts the companion");

  auto bad = picture_blorb(true, 20, "871125", 0xA0CB);
  const auto mismatch = quendor::attach_companion_blorb(story, bad);
  expect(!mismatch.ok, "a different IFhd release is rejected");

  auto unnamed = picture_blorb(false, 0, "000000", 0);
  const auto by_name = quendor::attach_companion_blorb(story, unnamed);
  expect(by_name.ok, "a companion without IFhd is accepted");

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load_with_blorb(story, good, &err), "Vm loads a story with its companion Blorb");
  expect(vm.has_blorb() && vm.blorb().pictures.size() == 1, "companion picture is indexed");
}

void test_resource_only_and_raw_story() {
  auto story = minimal_v5(128);
  const auto raw = quendor::unpack_story_bytes(story);
  expect(raw.ok && !raw.has_blorb, "raw story bytes unpack without a Blorb");

  const auto only = picture_blorb(true, 19, "871125", 0xA0CB);
  const auto missing = quendor::unpack_story_bytes(only);
  expect(!missing.ok, "a resource-only Blorb cannot start by itself");
}

void test_sibling_files() {
  const auto dir = std::filesystem::temp_directory_path() / "quendor-blorb-load";
  std::filesystem::create_directories(dir);
  const auto story_path = dir / "BeyondZo.z5";
  const auto blorb_path = dir / "BeyondZo.blb";
  auto story = minimal_v5(128);
  write16(story, 0x1A, 32);
  write_file(story_path, story);
  write_file(blorb_path, picture_blorb(true, 19, "871125", 0xA0CB));

  const auto pkg = quendor::load_story_package_file(story_path.string());
  expect(pkg.ok && pkg.has_blorb, "a sibling .blb is loaded beside the story");
  expect(pkg.blorb.picture(1) != nullptr, "sibling Blorb picture is indexed");

  quendor::StringHost host;
  quendor::Vm vm(host);
  std::string err;
  expect(vm.load_file(story_path.string(), &err), "Vm load_file finds the sibling Blorb");
  expect(vm.has_blorb(), "load_file keeps the sibling resources");

  const auto zblorb_path = dir / "game.zblorb";
  write_file(zblorb_path, zcode_blorb(story));
  quendor::Vm vm2(host);
  expect(vm2.load_file(zblorb_path.string(), &err), "Vm load_file opens a .zblorb");
  expect(vm2.has_blorb() && vm2.header().version == quendor::ZVersion::V5, "zblorb story is V5");

  const auto lonely = dir / "lonely.blb";
  write_file(lonely, picture_blorb(false, 0, "000000", 0));
  const auto no_story = quendor::load_story_package_file(lonely.string());
  expect(!no_story.ok, "a resource Blorb without a sibling story fails");

  std::filesystem::remove_all(dir);
}

}  // namespace

int run_story_package_tests() {
  test_unpack_zblorb_and_padding();
  test_companion_match_and_mismatch();
  test_resource_only_and_raw_story();
  test_sibling_files();
  return g_fail;
}
