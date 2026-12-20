#include "quendor/loader.hpp"

#include <fstream>

namespace quendor {

namespace {

std::size_t version_max_bytes(int ver) {
  if (ver >= 6) {
    return 512u * 1024u;
  }
  if (ver >= 4) {
    return 256u * 1024u;
  }
  return 128u * 1024u;
}

}  // namespace

LoadResult load_story_bytes(Memory& mem, std::vector<Byte> bytes) {
  LoadResult r;
  if (bytes.size() < 64) {
    r.error = "file too small for header";
    return r;
  }
  try {
    mem.load_image(bytes);
    r.header = parse_header(mem);
    if (r.header.static_memory < 64) {
      r.error = "static memory base < 64";
      return r;
    }
    mem.set_static_base(r.header.static_memory);

    const int ver = static_cast<int>(r.header.version);
    const std::size_t disk = bytes.size();
    std::size_t story_len = disk;
    // Versions 3+ store a scaled length at $1A. Zero means the field is
    // absent (early V3). A non-zero length is the story; extra disk bytes
    // are padding and are not part of the image (spec §3.2–3.3, §7.4).
    if (ver >= 3 && r.header.file_length != 0) {
      const std::size_t claimed = r.header.file_length;
      if (claimed < 64) {
        r.error = "header file length is shorter than the header";
        return r;
      }
      if (claimed > disk) {
        r.error = "story truncated before header file length";
        return r;
      }
      story_len = claimed;
    }
    if (story_len > version_max_bytes(ver)) {
      r.error = "story exceeds version maximum length";
      return r;
    }
    if (r.header.static_memory > story_len) {
      r.error = "static memory base past story length";
      return r;
    }
    if (story_len < disk) {
      bytes.resize(story_len);
      mem.load_image(std::move(bytes));
      mem.set_static_base(r.header.static_memory);
    }
    // High may overlap static; must not overlap dynamic (high_mark >= static_memory).
    if (r.header.high_memory < r.header.static_memory) {
      r.error = "high memory overlaps dynamic memory";
      return r;
    }
    r.ok = true;
  } catch (const std::exception& ex) {
    r.error = ex.what();
  }
  return r;
}

LoadResult load_story_file(Memory& mem, const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    LoadResult r;
    r.error = "cannot open story file: " + path;
    return r;
  }
  in.seekg(0, std::ios::end);
  const auto len = in.tellg();
  in.seekg(0, std::ios::beg);
  if (len <= 0) {
    LoadResult r;
    r.error = "empty story file";
    return r;
  }
  std::vector<Byte> bytes(static_cast<std::size_t>(len));
  in.read(reinterpret_cast<char*>(bytes.data()), len);
  return load_story_bytes(mem, std::move(bytes));
}

}  // namespace quendor
