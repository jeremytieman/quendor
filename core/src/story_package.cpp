#include "quendor/story_package.hpp"

#include "quendor/header.hpp"
#include "quendor/memory.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>

namespace quendor {
namespace {

bool read_file(const std::string& path, std::vector<Byte>& out, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "cannot open story file: " + path;
    return false;
  }
  in.seekg(0, std::ios::end);
  const auto len = in.tellg();
  in.seekg(0, std::ios::beg);
  if (len <= 0) {
    error = "empty story file";
    return false;
  }
  out.resize(static_cast<std::size_t>(len));
  in.read(reinterpret_cast<char*>(out.data()), len);
  if (!in) {
    error = "cannot read story file: " + path;
    return false;
  }
  return true;
}

bool parse_story_header(const std::vector<Byte>& story, StoryHeader& header, std::string& error) {
  Memory mem;
  const LoadResult loaded = load_story_bytes(mem, story);
  if (!loaded.ok) {
    error = loaded.error;
    return false;
  }
  header = loaded.header;
  return true;
}

StoryPackage from_blorb(std::vector<Byte> bytes) {
  StoryPackage pkg;
  pkg.blorb_bytes = bytes;
  pkg.blorb = parse_blorb(bytes);
  if (!pkg.blorb.ok) {
    pkg.error = pkg.blorb.error;
    return pkg;
  }
  pkg.has_blorb = true;
  if (!pkg.blorb.has_exec) {
    pkg.error = "Blorb has no executable story";
    return pkg;
  }
  if (!blorb_id_eq(pkg.blorb.exec_type, "ZCOD")) {
    pkg.error = "Blorb executable is not Z-code";
    return pkg;
  }
  if (pkg.blorb.exec_bytes.size() < 64) {
    pkg.error = "Blorb ZCOD is too small for a story header";
    return pkg;
  }
  pkg.story = pkg.blorb.exec_bytes;
  if (pkg.blorb.has_ifhd) {
    StoryHeader header;
    std::string error;
    if (!parse_story_header(pkg.story, header, error)) {
      pkg.error = error;
      return pkg;
    }
    if (!blorb_matches_story(pkg.blorb, header)) {
      pkg.error = "Blorb IFhd does not match the story";
      return pkg;
    }
  }
  pkg.ok = true;
  return pkg;
}

std::string sibling_with_ext(const std::filesystem::path& path, const char* ext) {
  std::filesystem::path sibling = path;
  sibling.replace_extension(ext);
  return sibling.string();
}

bool try_read_existing(const std::string& path, std::vector<Byte>& out) {
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec)) {
    return false;
  }
  std::string error;
  return read_file(path, out, error);
}

}  // namespace

bool blorb_matches_story(const BlorbFile& blorb, const StoryHeader& header) {
  if (!blorb.has_ifhd) {
    return true;
  }
  if (blorb.ifhd_release != header.release) {
    return false;
  }
  if (std::memcmp(blorb.ifhd_serial, header.serial, 6) != 0) {
    return false;
  }
  if (header.checksum != 0 && blorb.ifhd_checksum != header.checksum) {
    return false;
  }
  return true;
}

StoryPackage unpack_story_bytes(std::vector<Byte> bytes) {
  if (looks_like_blorb(bytes)) {
    return from_blorb(std::move(bytes));
  }
  StoryPackage pkg;
  if (bytes.size() < 64) {
    pkg.error = "file too small for header";
    return pkg;
  }
  pkg.story = std::move(bytes);
  pkg.ok = true;
  return pkg;
}

StoryPackage attach_companion_blorb(std::vector<Byte> story, std::vector<Byte> blorb_bytes) {
  StoryPackage pkg;
  if (looks_like_blorb(story)) {
    pkg.error = "story bytes are a Blorb; open the container alone";
    return pkg;
  }
  pkg.blorb_bytes = blorb_bytes;
  pkg.blorb = parse_blorb(blorb_bytes);
  if (!pkg.blorb.ok) {
    pkg.error = pkg.blorb.error;
    return pkg;
  }
  if (pkg.blorb.has_exec) {
    pkg.error = "companion Blorb contains an executable; open one file";
    return pkg;
  }
  StoryHeader header;
  std::string error;
  if (!parse_story_header(story, header, error)) {
    pkg.error = error;
    return pkg;
  }
  if (!blorb_matches_story(pkg.blorb, header)) {
    pkg.error = "Blorb IFhd does not match the story";
    return pkg;
  }
  pkg.story = std::move(story);
  pkg.has_blorb = true;
  pkg.ok = true;
  return pkg;
}

StoryPackage load_story_package_file(const std::string& path) {
  StoryPackage pkg;
  std::vector<Byte> bytes;
  if (!read_file(path, bytes, pkg.error)) {
    return pkg;
  }

  if (looks_like_blorb(bytes)) {
    pkg = from_blorb(bytes);
    if (pkg.ok || pkg.has_blorb) {
      if (pkg.ok) {
        return pkg;
      }
      // Resource-only Blorb: look for a sibling story with the same stem.
      if (pkg.error == "Blorb has no executable story") {
        const char* exts[] = {".z5", ".z3", ".z4", ".z8", ".z6", ".z7", ".z1", ".z2", ".dat", ".zcode"};
        for (const char* ext : exts) {
          std::vector<Byte> story;
          if (!try_read_existing(sibling_with_ext(path, ext), story)) {
            continue;
          }
          return attach_companion_blorb(std::move(story), std::move(bytes));
        }
        pkg.error = "Blorb has no executable story and no sibling story file";
      }
    }
    return pkg;
  }

  pkg = unpack_story_bytes(std::move(bytes));
  if (!pkg.ok) {
    return pkg;
  }
  const char* blorb_exts[] = {".blb", ".blorb", ".zblorb", ".zlb"};
  for (const char* ext : blorb_exts) {
    std::vector<Byte> companion;
    const std::string sibling = sibling_with_ext(path, ext);
    if (sibling == path || !try_read_existing(sibling, companion)) {
      continue;
    }
    StoryPackage paired = attach_companion_blorb(pkg.story, std::move(companion));
    if (!paired.ok) {
      return paired;
    }
    return paired;
  }
  return pkg;
}

}  // namespace quendor
