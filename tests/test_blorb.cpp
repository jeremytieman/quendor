#include "fixture_blorb.hpp"

#include "quendor/blorb.hpp"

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

using quendor::test::BlorbIndexSpec;
using quendor::test::BlorbPiece;
using quendor::test::append_be16;
using quendor::test::append_be32;
using quendor::test::make_aiff_form;
using quendor::test::make_blorb;
using quendor::test::make_ifhd;
using quendor::test::make_png_stub;

void test_sniff_and_empty_index() {
  expect(!quendor::looks_like_blorb(std::vector<quendor::Byte>{5, 0, 0}),
         "a raw story is not sniffed as Blorb");
  auto file = make_blorb({}, {});
  expect(quendor::looks_like_blorb(file), "FORM IFRS is sniffed as Blorb");
  const auto parsed = quendor::parse_blorb(file);
  expect(parsed.ok, "an empty resource index parses");
  expect(parsed.index.empty(), "empty RIdx has no resources");
  expect(!parsed.has_exec, "a resource-only Blorb has no Exec");
}

void test_companion_sound_blorb() {
  // Mirror Lurking.blb / Sherlock.blb structure: numbered FORM/AIFF sounds
  // plus a Loop chunk. Resource numbers start at 3.
  std::vector<BlorbPiece> pieces;
  std::vector<BlorbIndexSpec> index;
  const std::vector<quendor::Byte> sample = {0x00, 0x10, 0x00, 0x20};
  for (int i = 0; i < 14; ++i) {
    BlorbPiece piece;
    piece.type = "FORM";
    piece.data = make_aiff_form(1, 2, 16, 22050, sample);
    pieces.push_back(piece);
    index.push_back(BlorbIndexSpec{"Snd ", static_cast<std::uint32_t>(3 + i), i});
  }
  BlorbPiece loop;
  loop.type = "Loop";
  append_be32(loop.data, 3);
  append_be32(loop.data, 0);  // repeat forever
  append_be32(loop.data, 4);
  append_be32(loop.data, 1);  // play once
  pieces.push_back(loop);
  BlorbPiece ifhd;
  ifhd.type = "IFhd";
  ifhd.data = make_ifhd(19, "871125", 0xA0CB);
  pieces.push_back(ifhd);

  const auto parsed = quendor::parse_blorb(make_blorb(pieces, index));
  expect(parsed.ok, "a companion sound Blorb parses");
  expect(parsed.sounds.size() == 14, "fourteen AIFF sounds are indexed");
  expect(parsed.sound(3) != nullptr && parsed.sound(3)->kind == quendor::BlorbSoundKind::Aiff,
         "sound 3 is FORM/AIFF");
  expect(parsed.sound(16) != nullptr, "sound 16 is present");
  expect(parsed.loops.size() == 2, "Loop records two sounds");
  expect(parsed.loops[0].number == 3 && parsed.loops[0].repeats == 0, "sound 3 loops forever");
  expect(parsed.has_ifhd && parsed.ifhd_release == 19, "IFhd release is read");
  expect(std::string(parsed.ifhd_serial) == "871125", "IFhd serial is read");
  expect(!parsed.has_exec, "companion sound Blorb has no Exec");
}

void test_sherlock_sound_count() {
  std::vector<BlorbPiece> pieces;
  std::vector<BlorbIndexSpec> index;
  const std::vector<quendor::Byte> sample = {0x01, 0x02};
  for (int i = 0; i < 15; ++i) {
    BlorbPiece piece;
    piece.type = "FORM";
    piece.data = make_aiff_form(1, 1, 8, 22050, sample);
    pieces.push_back(piece);
    index.push_back(BlorbIndexSpec{"Snd ", static_cast<std::uint32_t>(3 + i), i});
  }
  BlorbPiece loop;
  loop.type = "Loop";
  pieces.push_back(loop);
  const auto parsed = quendor::parse_blorb(make_blorb(pieces, index));
  expect(parsed.ok && parsed.sounds.size() == 15, "fifteen AIFF sounds parse");
}

void test_picture_and_v6_chunks() {
  std::vector<BlorbPiece> pieces;
  BlorbPiece png;
  png.type = "PNG ";
  png.data = make_png_stub();
  pieces.push_back(png);
  BlorbPiece rect;
  rect.type = "Rect";
  append_be32(rect.data, 10);
  append_be32(rect.data, 20);
  pieces.push_back(rect);
  BlorbPiece reso;
  reso.type = "Reso";
  append_be32(reso.data, 320);
  append_be32(reso.data, 200);
  append_be32(reso.data, 0);
  append_be32(reso.data, 0);
  append_be32(reso.data, 0);
  append_be32(reso.data, 0);
  append_be32(reso.data, 1);
  append_be32(reso.data, 1);
  append_be32(reso.data, 1);
  append_be32(reso.data, 0);
  append_be32(reso.data, 0);
  append_be32(reso.data, 0);
  append_be32(reso.data, 0);
  pieces.push_back(reso);
  BlorbPiece apal;
  apal.type = "APal";
  append_be32(apal.data, 2);
  pieces.push_back(apal);
  BlorbPiece reln;
  reln.type = "RelN";
  append_be16(reln.data, 97);
  pieces.push_back(reln);

  std::vector<BlorbIndexSpec> index = {BlorbIndexSpec{"Pict", 1, 0}, BlorbIndexSpec{"Pict", 2, 1}};
  const auto parsed = quendor::parse_blorb(make_blorb(pieces, index));
  expect(parsed.ok, "picture Blorb with Reso and APal parses");
  expect(parsed.picture(1) != nullptr && parsed.picture(1)->kind == quendor::BlorbPictureKind::Png,
         "picture 1 is PNG");
  expect(parsed.picture(2) != nullptr && parsed.picture(2)->kind == quendor::BlorbPictureKind::Rect,
         "picture 2 is Rect");
  expect(parsed.picture(2)->rect_width == 10 && parsed.picture(2)->rect_height == 20,
         "Rect size is read");
  expect(parsed.has_reso && parsed.reso.px == 320 && parsed.reso.entries.size() == 1,
         "Reso window and entry are read");
  expect(parsed.adaptive_palette.size() == 1 && parsed.adaptive_palette[0] == 2, "APal lists picture 2");
  expect(parsed.release_number == 97, "RelN is read");
}

void test_beyond_zork_picture_only() {
  std::vector<BlorbPiece> pieces;
  BlorbPiece png;
  png.type = "PNG ";
  png.data = make_png_stub();
  pieces.push_back(png);
  const auto parsed = quendor::parse_blorb(make_blorb(pieces, {BlorbIndexSpec{"Pict", 1, 0}}));
  expect(parsed.ok && parsed.pictures.size() == 1 && parsed.sounds.empty(),
         "a one-picture companion Blorb parses");
}

void test_ogg_and_mp3_kinds() {
  std::vector<BlorbPiece> pieces;
  BlorbPiece ogg;
  ogg.type = "OGGV";
  ogg.data = {'O', 'g', 'g', 'S', 0};
  pieces.push_back(ogg);
  BlorbPiece mp3;
  mp3.type = "MP3 ";
  mp3.data = {0xFF, 0xFB, 0x90, 0x00};
  pieces.push_back(mp3);
  std::vector<BlorbIndexSpec> index = {BlorbIndexSpec{"Snd ", 3, 0}, BlorbIndexSpec{"Snd ", 4, 1}};
  const auto parsed = quendor::parse_blorb(make_blorb(pieces, index));
  expect(parsed.ok, "Ogg and MP3 sounds parse");
  expect(parsed.sound(3)->kind == quendor::BlorbSoundKind::Ogg, "OGGV is music");
  expect(parsed.sound(4)->kind == quendor::BlorbSoundKind::Mp3, "MP3 is music");
}

void test_exec_zcod() {
  std::vector<quendor::Byte> story(64, 0);
  story[0] = 5;
  std::vector<BlorbPiece> pieces;
  BlorbPiece zcod;
  zcod.type = "ZCOD";
  zcod.data = story;
  pieces.push_back(zcod);
  const auto parsed = quendor::parse_blorb(make_blorb(pieces, {BlorbIndexSpec{"Exec", 0, 0}}));
  expect(parsed.ok && parsed.has_exec, "Exec/ZCOD is found");
  expect(parsed.exec_bytes.size() == 64 && parsed.exec_bytes[0] == 5, "ZCOD payload is the story");
}

void test_odd_chunk_padding() {
  std::vector<BlorbPiece> pieces;
  BlorbPiece anno;
  anno.type = "ANNO";
  anno.data = {'h', 'i', '!'};  // odd length needs a pad byte
  pieces.push_back(anno);
  BlorbPiece png;
  png.type = "PNG ";
  png.data = make_png_stub();
  pieces.push_back(png);
  const auto parsed = quendor::parse_blorb(make_blorb(pieces, {BlorbIndexSpec{"Pict", 1, 1}}));
  expect(parsed.ok && parsed.picture(1) != nullptr, "an odd chunk before a picture still indexes");
}

void test_malformed() {
  auto good = make_blorb({}, {});
  auto truncated = good;
  truncated.resize(10);
  expect(!quendor::parse_blorb(truncated).ok, "a short buffer is rejected");

  auto bad_magic = good;
  bad_magic[8] = 'X';
  expect(!quendor::parse_blorb(bad_magic).ok, "a non-IFRS FORM is rejected");

  auto past = good;
  past[4] = 0x7F;
  expect(!quendor::parse_blorb(past).ok, "a FORM length past EOF is rejected");

  std::vector<BlorbPiece> pieces;
  BlorbPiece png;
  png.type = "PNG ";
  png.data = make_png_stub();
  pieces.push_back(png);
  auto bad_start = make_blorb(pieces, {BlorbIndexSpec{"Pict", 1, 0}});
  // Smash the RIdx start field so it no longer points at the PNG chunk.
  const std::size_t start_at = 12 + 8 + 4 + 8;
  bad_start[start_at] = 0;
  bad_start[start_at + 1] = 0;
  bad_start[start_at + 2] = 0;
  bad_start[start_at + 3] = 13;
  expect(!quendor::parse_blorb(bad_start).ok, "an RIdx start that is not a chunk is rejected");

  auto not_first = make_blorb(pieces, {BlorbIndexSpec{"Pict", 1, 0}});
  // Swap is hard; instead build a FORM whose first chunk is ANNO.
  std::vector<quendor::Byte> body;
  quendor::test::append_chunk(body, "ANNO", {'x'});
  std::vector<quendor::Byte> file;
  quendor::test::append_id(file, "FORM");
  quendor::test::append_be32(file, static_cast<std::uint32_t>(4 + body.size()));
  quendor::test::append_id(file, "IFRS");
  file.insert(file.end(), body.begin(), body.end());
  expect(!quendor::parse_blorb(file).ok, "RIdx must be the first chunk");

  auto missing_pad = make_blorb({}, {});
  // Append an odd ANNO without the required pad, and grow FORM length.
  quendor::test::append_id(missing_pad, "ANNO");
  quendor::test::append_be32(missing_pad, 1);
  missing_pad.push_back('x');
  const std::uint32_t new_len = static_cast<std::uint32_t>(missing_pad.size() - 8);
  missing_pad[4] = static_cast<quendor::Byte>((new_len >> 24) & 0xFF);
  missing_pad[5] = static_cast<quendor::Byte>((new_len >> 16) & 0xFF);
  missing_pad[6] = static_cast<quendor::Byte>((new_len >> 8) & 0xFF);
  missing_pad[7] = static_cast<quendor::Byte>(new_len & 0xFF);
  expect(!quendor::parse_blorb(missing_pad).ok, "an odd chunk without a pad byte is rejected");
}

}  // namespace

int run_blorb_tests() {
  test_sniff_and_empty_index();
  test_companion_sound_blorb();
  test_sherlock_sound_count();
  test_picture_and_v6_chunks();
  test_beyond_zork_picture_only();
  test_ogg_and_mp3_kinds();
  test_exec_zcod();
  test_odd_chunk_padding();
  test_malformed();
  return g_fail;
}
