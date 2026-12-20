#pragma once

#include "quendor/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace quendor {

/// Resource usage tags from Blorb 2.0.5 `RIdx`.
enum class BlorbUsage : std::uint32_t {
  Pict = 0x50696374u,  // 'Pict'
  Snd = 0x536E6420u,   // 'Snd '
  Data = 0x44617461u,  // 'Data'
  Exec = 0x45786563u,  // 'Exec'
};

enum class BlorbPictureKind { Png, Jpeg, Rect, Unknown };
enum class BlorbSoundKind { Aiff, Ogg, Mp3, Mod, Song, Unknown };

struct BlorbIndexEntry {
  std::uint32_t usage = 0;
  std::uint32_t number = 0;
  std::uint32_t start = 0;
};

struct BlorbChunk {
  char type[4]{};
  std::uint32_t start = 0;   // offset of the chunk header from the file start
  std::uint32_t length = 0;  // payload length, excluding the pad byte
  std::vector<Byte> data;
};

struct BlorbPicture {
  std::uint32_t number = 0;
  BlorbPictureKind kind = BlorbPictureKind::Unknown;
  std::uint32_t rect_width = 0;
  std::uint32_t rect_height = 0;
  std::vector<Byte> bytes;
};

struct BlorbSound {
  std::uint32_t number = 0;
  BlorbSoundKind kind = BlorbSoundKind::Unknown;
  /// Chunk payload. For AIFF this starts with the nested form type `AIFF`.
  std::vector<Byte> bytes;
};

struct BlorbResolution {
  std::uint32_t px = 0;
  std::uint32_t py = 0;
  std::uint32_t minx = 0;
  std::uint32_t miny = 0;
  std::uint32_t maxx = 0;
  std::uint32_t maxy = 0;
  struct Entry {
    std::uint32_t number = 0;
    std::uint32_t ratnum = 0;
    std::uint32_t ratden = 0;
    std::uint32_t minnum = 0;
    std::uint32_t minden = 0;
    std::uint32_t maxnum = 0;
    std::uint32_t maxden = 0;
  };
  std::vector<Entry> entries;
};

struct BlorbLoop {
  std::uint32_t number = 0;
  std::uint32_t repeats = 1;
};

/// Parsed IFRS container. Picture and sound vectors are indexes for later
/// hosts; this stage does not render pictures.
struct BlorbFile {
  bool ok = false;
  std::string error;
  std::vector<BlorbIndexEntry> index;
  std::vector<BlorbChunk> chunks;
  std::vector<BlorbPicture> pictures;
  std::vector<BlorbSound> sounds;
  bool has_exec = false;
  char exec_type[4]{};
  std::vector<Byte> exec_bytes;
  bool has_ifhd = false;
  Word ifhd_release = 0;
  char ifhd_serial[7]{};
  Word ifhd_checksum = 0;
  Word release_number = 0;  // RelN, or 0 when absent
  bool has_reso = false;
  BlorbResolution reso;
  std::vector<std::uint32_t> adaptive_palette;
  std::vector<BlorbLoop> loops;

  [[nodiscard]] const BlorbPicture* picture(std::uint32_t number) const;
  [[nodiscard]] const BlorbSound* sound(std::uint32_t number) const;
  [[nodiscard]] const BlorbChunk* chunk_at(std::uint32_t start) const;
};

/// True when `bytes` starts with FORM....IFRS.
[[nodiscard]] bool looks_like_blorb(const std::vector<Byte>& bytes);
[[nodiscard]] bool looks_like_blorb(const Byte* data, std::size_t size);

/// Parse a Blorb. Unknown chunks are skipped. Malformed bounds fail closed.
[[nodiscard]] BlorbFile parse_blorb(const std::vector<Byte>& bytes);

[[nodiscard]] std::uint32_t blorb_fourcc(const char* id) noexcept;
[[nodiscard]] bool blorb_id_eq(const char* got, const char* want) noexcept;

}  // namespace quendor
