#pragma once

#include "quendor/blorb.hpp"
#include "quendor/loader.hpp"
#include "quendor/types.hpp"

#include <string>
#include <vector>

namespace quendor {

/// Story bytes plus an optional Blorb. `story` is always a raw Z-machine image
/// after a successful unpack, including when the source was a `.zblorb`.
struct StoryPackage {
  bool ok = false;
  std::string error;
  std::vector<Byte> story;
  bool has_blorb = false;
  BlorbFile blorb;
  std::vector<Byte> blorb_bytes;
};

/// Sniff `bytes`. A Blorb with `Exec`/`ZCOD` yields that story. A raw story is
/// returned as-is. A resource-only Blorb fails: it needs a separate story.
[[nodiscard]] StoryPackage unpack_story_bytes(std::vector<Byte> bytes);

/// Pair a raw story with a companion Blorb. When the Blorb has `IFhd`, the
/// release, serial, and checksum must match the story.
[[nodiscard]] StoryPackage attach_companion_blorb(std::vector<Byte> story, std::vector<Byte> blorb);

/// True when the Blorb `IFhd` matches the story header, or when `IFhd` is absent.
[[nodiscard]] bool blorb_matches_story(const BlorbFile& blorb, const StoryHeader& header);

/// Read `path`. A `.zblorb` / sniffed IFRS file loads its `ZCOD`. A raw story
/// also loads a sibling `.blb` / `.blorb` with the same stem when one exists.
[[nodiscard]] StoryPackage load_story_package_file(const std::string& path);

}  // namespace quendor
