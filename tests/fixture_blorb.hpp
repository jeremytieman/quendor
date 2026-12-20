#pragma once

#include "quendor/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace quendor {
namespace test {

struct BlorbPiece {
  std::string type;
  std::vector<Byte> data;
};

struct BlorbIndexSpec {
  std::string usage;
  std::uint32_t number = 0;
  int chunk_index = 0;  // index into the piece list, RIdx is not included
};

void append_be32(std::vector<Byte>& out, std::uint32_t v);
void append_be16(std::vector<Byte>& out, std::uint16_t v);
void append_id(std::vector<Byte>& out, const char* id);
void append_chunk(std::vector<Byte>& out, const char* type, const std::vector<Byte>& data);

std::vector<Byte> make_aiff_form(std::uint16_t channels, std::uint32_t frames, std::uint16_t bits,
                                 std::uint16_t rate, const std::vector<Byte>& samples);
std::vector<Byte> make_png_stub();
std::vector<Byte> make_ifhd(std::uint16_t release, const char* serial, std::uint16_t checksum);

/// Build a FORM IFRS file. `pieces` are the chunks after RIdx, in file order.
std::vector<Byte> make_blorb(const std::vector<BlorbPiece>& pieces,
                             const std::vector<BlorbIndexSpec>& index);

}  // namespace test
}  // namespace quendor
