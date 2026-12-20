#pragma once

#include "quendor/header.hpp"
#include "quendor/memory.hpp"

#include <string>
#include <vector>

namespace quendor {

struct LoadResult {
  bool ok = false;
  std::string error;
  StoryHeader header;
};

/// Load raw .z3/.z5 (etc.) bytes into a Memory image and parse the header.
/// When the header length field is present and no larger than the on-disk
/// size, acceptance uses that story length and trailing padding is dropped.
[[nodiscard]] LoadResult load_story_bytes(Memory& mem, std::vector<Byte> bytes);
[[nodiscard]] LoadResult load_story_file(Memory& mem, const std::string& path);

}  // namespace quendor
