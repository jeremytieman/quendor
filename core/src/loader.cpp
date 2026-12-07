#include "quendor/loader.hpp"

#include <fstream>

namespace quendor {

LoadResult load_story_bytes(Memory& mem, std::vector<Byte> bytes) {
  LoadResult r;
  if (bytes.size() < 64) {
    r.error = "file too small for header";
    return r;
  }
  try {
    mem.load_image(std::move(bytes));
    r.header = parse_header(mem);
    if (r.header.static_memory < 64) {
      r.error = "static memory base < 64";
      return r;
    }
    mem.set_static_base(r.header.static_memory);

    const int ver = static_cast<int>(r.header.version);
    Address max_kb = 128;
    if (ver >= 4 && ver <= 5) {
      max_kb = 256;
    } else if (ver >= 6) {
      max_kb = 512;
    }
    if (mem.size() > max_kb * 1024u) {
      r.error = "story exceeds version maximum length";
      return r;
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
