#include "quendor/memory.hpp"

#include <utility>

namespace quendor {

void Memory::load_image(std::vector<Byte> image) {
  mem_ = std::move(image);
  static_base_ = 0;
}

void Memory::clear() {
  mem_.clear();
  static_base_ = 0;
}

Byte Memory::read8(Address addr) const {
  if (addr >= mem_.size()) {
    throw std::out_of_range("read8 past end of memory");
  }
  return mem_[addr];
}

Word Memory::read16(Address addr) const {
  if (addr + 1 >= mem_.size()) {
    throw std::out_of_range("read16 past end of memory");
  }
  return static_cast<Word>((static_cast<Word>(mem_[addr]) << 8) | mem_[addr + 1]);
}

void Memory::write8(Address addr, Byte value) {
  if (addr >= mem_.size()) {
    throw std::out_of_range("write8 past end of memory");
  }
  mem_[addr] = value;
}

void Memory::write16(Address addr, Word value) {
  if (addr + 1 >= mem_.size()) {
    throw std::out_of_range("write16 past end of memory");
  }
  mem_[addr] = static_cast<Byte>((value >> 8) & 0xFF);
  mem_[addr + 1] = static_cast<Byte>(value & 0xFF);
}

void Memory::write8_game(Address addr, Byte value) {
  if (static_base_ != 0 && addr >= static_base_) {
    throw std::runtime_error("illegal write to static memory");
  }
  write8(addr, value);
}

void Memory::write16_game(Address addr, Word value) {
  if (static_base_ != 0 && addr + 1 >= static_base_) {
    throw std::runtime_error("illegal write to static memory");
  }
  write16(addr, value);
}

}  // namespace quendor
