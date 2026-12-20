#include "fixture_blorb.hpp"

#include <cstring>

namespace quendor {
namespace test {

void append_be32(std::vector<Byte>& out, std::uint32_t v) {
  out.push_back(static_cast<Byte>((v >> 24) & 0xFF));
  out.push_back(static_cast<Byte>((v >> 16) & 0xFF));
  out.push_back(static_cast<Byte>((v >> 8) & 0xFF));
  out.push_back(static_cast<Byte>(v & 0xFF));
}

void append_be16(std::vector<Byte>& out, std::uint16_t v) {
  out.push_back(static_cast<Byte>((v >> 8) & 0xFF));
  out.push_back(static_cast<Byte>(v & 0xFF));
}

void append_id(std::vector<Byte>& out, const char* id) {
  out.push_back(static_cast<Byte>(id[0]));
  out.push_back(static_cast<Byte>(id[1]));
  out.push_back(static_cast<Byte>(id[2]));
  out.push_back(static_cast<Byte>(id[3]));
}

void append_chunk(std::vector<Byte>& out, const char* type, const std::vector<Byte>& data) {
  append_id(out, type);
  append_be32(out, static_cast<std::uint32_t>(data.size()));
  out.insert(out.end(), data.begin(), data.end());
  if ((data.size() & 1u) != 0) {
    out.push_back(0);
  }
}

std::vector<Byte> make_aiff_form(std::uint16_t channels, std::uint32_t frames, std::uint16_t bits,
                                 std::uint16_t rate, const std::vector<Byte>& samples) {
  std::vector<Byte> comm;
  append_be16(comm, channels);
  append_be32(comm, frames);
  append_be16(comm, bits);
  // 80-bit IEEE extended sample rate. Only 22050 and 44100 are needed here.
  if (rate == 44100) {
    const Byte ext[10] = {0x40, 0x0E, 0xAC, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    comm.insert(comm.end(), ext, ext + 10);
  } else {
    const Byte ext[10] = {0x40, 0x0D, 0xAC, 0x44, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    comm.insert(comm.end(), ext, ext + 10);
  }

  std::vector<Byte> ssnd;
  append_be32(ssnd, 0);
  append_be32(ssnd, 0);
  ssnd.insert(ssnd.end(), samples.begin(), samples.end());

  std::vector<Byte> inner;
  append_id(inner, "AIFF");
  append_chunk(inner, "COMM", comm);
  append_chunk(inner, "SSND", ssnd);

  // Nested FORM payload: form type AIFF plus COMM/SSND. The Blorb chunk type
  // is FORM; the chunk length covers this payload.
  return inner;
}

std::vector<Byte> make_png_stub() {
  return {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 0};
}

std::vector<Byte> make_ifhd(std::uint16_t release, const char* serial, std::uint16_t checksum) {
  std::vector<Byte> out;
  append_be16(out, release);
  for (int i = 0; i < 6; ++i) {
    out.push_back(static_cast<Byte>(serial[i]));
  }
  append_be16(out, checksum);
  out.push_back(0);
  out.push_back(0);
  out.push_back(0);
  return out;
}

std::vector<Byte> make_blorb(const std::vector<BlorbPiece>& pieces,
                             const std::vector<BlorbIndexSpec>& index) {
  std::vector<Byte> ridx;
  append_be32(ridx, static_cast<std::uint32_t>(index.size()));
  // Placeholder starts; filled after the file layout is known.
  for (const auto& entry : index) {
    append_id(ridx, entry.usage.c_str());
    append_be32(ridx, entry.number);
    append_be32(ridx, 0);
  }

  std::vector<Byte> body;
  append_chunk(body, "RIdx", ridx);
  std::vector<std::uint32_t> starts;
  starts.reserve(pieces.size());
  for (const auto& piece : pieces) {
    starts.push_back(static_cast<std::uint32_t>(12 + body.size()));
    append_chunk(body, piece.type.c_str(), piece.data);
  }

  for (std::size_t i = 0; i < index.size(); ++i) {
    const int chunk_index = index[i].chunk_index;
    const std::uint32_t start =
        (chunk_index >= 0 && static_cast<std::size_t>(chunk_index) < starts.size())
            ? starts[static_cast<std::size_t>(chunk_index)]
            : 0;
    const std::size_t at = 8 + 4 + i * 12 + 8;
    body[at] = static_cast<Byte>((start >> 24) & 0xFF);
    body[at + 1] = static_cast<Byte>((start >> 16) & 0xFF);
    body[at + 2] = static_cast<Byte>((start >> 8) & 0xFF);
    body[at + 3] = static_cast<Byte>(start & 0xFF);
  }

  std::vector<Byte> file;
  append_id(file, "FORM");
  append_be32(file, static_cast<std::uint32_t>(4 + body.size()));
  append_id(file, "IFRS");
  file.insert(file.end(), body.begin(), body.end());
  return file;
}

}  // namespace test
}  // namespace quendor
