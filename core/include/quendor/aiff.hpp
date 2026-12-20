#pragma once

#include "quendor/types.hpp"

#include <cstdint>
#include <vector>

namespace quendor {

struct AiffPcm {
  bool ok = false;
  int channels = 0;
  int sample_rate = 0;
  int bits = 0;
  /// Interleaved signed 16-bit samples, host endian.
  std::vector<std::int16_t> samples;
};

/// Decode a Blorb AIFF payload. `data` starts with the form type `AIFF`.
[[nodiscard]] AiffPcm decode_aiff(const Byte* data, std::size_t size);

}  // namespace quendor
