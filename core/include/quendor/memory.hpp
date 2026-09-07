#pragma once

#include "quendor/types.hpp"

#include <stdexcept>
#include <vector>

namespace quendor {

class Memory {
 public:
  void load_image(std::vector<Byte> image);
  void clear();

  [[nodiscard]] std::size_t size() const noexcept { return mem_.size(); }
  [[nodiscard]] bool empty() const noexcept { return mem_.empty(); }

  [[nodiscard]] Byte read8(Address addr) const;
  [[nodiscard]] Word read16(Address addr) const;
  void write8(Address addr, Byte value);
  void write16(Address addr, Word value);

  /// Raw mutable view (loader / tests). Prefer read/write helpers for VM.
  [[nodiscard]] Byte* data() noexcept { return mem_.data(); }
  [[nodiscard]] const Byte* data() const noexcept { return mem_.data(); }

  void set_static_base(Address addr) noexcept { static_base_ = addr; }
  [[nodiscard]] Address static_base() const noexcept { return static_base_; }

  /// Game-visible write: rejects writes into static/high (immutable) region.
  void write8_game(Address addr, Byte value);
  void write16_game(Address addr, Word value);

 private:
  std::vector<Byte> mem_;
  Address static_base_ = 0;
};

}  // namespace quendor
