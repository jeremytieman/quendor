#include "quendor/header.hpp"
#include "quendor/memory.hpp"

#include <cstring>

namespace quendor {

int StoryHeader::packed_factor() const noexcept {
  switch (version) {
    case ZVersion::V1:
    case ZVersion::V2:
    case ZVersion::V3:
      return 2;
    case ZVersion::V4:
    case ZVersion::V5:
      return 4;
    case ZVersion::V6:
    case ZVersion::V7:
      return 4;
    case ZVersion::V8:
      return 8;
  }
  return 2;
}

Address StoryHeader::unpack_routine(Word packed) const noexcept {
  const Address p = static_cast<Address>(packed);
  switch (version) {
    case ZVersion::V1:
    case ZVersion::V2:
    case ZVersion::V3:
      return p * 2;
    case ZVersion::V4:
    case ZVersion::V5:
      return p * 4;
    case ZVersion::V6:
    case ZVersion::V7:
      return p * 4 + routines_offset;
    case ZVersion::V8:
      return p * 8;
  }
  return p * 2;
}

Address StoryHeader::unpack_string(Word packed) const noexcept {
  const Address p = static_cast<Address>(packed);
  switch (version) {
    case ZVersion::V1:
    case ZVersion::V2:
    case ZVersion::V3:
      return p * 2;
    case ZVersion::V4:
    case ZVersion::V5:
      return p * 4;
    case ZVersion::V6:
    case ZVersion::V7:
      return p * 4 + strings_offset;
    case ZVersion::V8:
      return p * 8;
  }
  return p * 2;
}

StoryHeader parse_header(const Memory& mem) {
  StoryHeader h;
  if (mem.size() < 64) {
    throw std::runtime_error("story image smaller than header");
  }
  const Byte ver = mem.read8(0x00);
  if (ver < 1 || ver > 8) {
    throw std::runtime_error("unsupported Z-machine version");
  }
  h.version = static_cast<ZVersion>(ver);
  h.release = mem.read16(0x02);
  h.high_memory = mem.read16(0x04);
  h.initial_pc = mem.read16(0x06);
  h.dictionary = mem.read16(0x08);
  h.object_table = mem.read16(0x0A);
  h.globals = mem.read16(0x0C);
  h.static_memory = mem.read16(0x0E);
  h.flags2 = mem.read16(0x10);

  std::memset(h.serial, 0, sizeof(h.serial));
  if (ver >= 2) {
    for (int i = 0; i < 6; ++i) {
      h.serial[i] = static_cast<char>(mem.read8(static_cast<Address>(0x12 + i)));
    }
    h.abbreviations = mem.read16(0x18);
  }

  if (ver >= 3) {
    const Word scaled = mem.read16(0x1A);
    int divisor = 2;
    if (ver >= 4 && ver <= 5) {
      divisor = 4;
    } else if (ver >= 6) {
      divisor = 8;
    }
    h.file_length = static_cast<Address>(scaled) * static_cast<Address>(divisor);
    h.checksum = mem.read16(0x1C);
  }

  if (ver >= 6) {
    h.routines_offset = static_cast<Address>(mem.read16(0x28)) * 8;
    h.strings_offset = static_cast<Address>(mem.read16(0x2A)) * 8;
  }
  if (ver >= 5) {
    h.terminating_chars = mem.read16(0x2E);
    h.alphabet_table = mem.read16(0x34);
    h.header_ext = mem.read16(0x36);
  }
  return h;
}

Word header_extension_word(const Memory& mem, Address table, int word_index) {
  if (table == 0 || word_index < 0 || word_index > 0xFFFF) {
    return 0;
  }
  if (static_cast<std::size_t>(table) + 1 >= mem.size()) {
    return 0;
  }
  const Word count = mem.read16(table);
  if (word_index == 0) {
    return count;
  }
  if (static_cast<unsigned>(word_index) > count) {
    return 0;
  }
  const Address addr = table + static_cast<Address>(word_index) * 2;
  if (static_cast<std::size_t>(addr) + 1 >= mem.size()) {
    return 0;
  }
  return mem.read16(addr);
}

}  // namespace quendor
