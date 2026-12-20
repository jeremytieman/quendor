#include "quendor/blorb.hpp"

#include <cstring>

namespace quendor {
namespace {

constexpr std::uint32_t kMaxBlorbBytes = 32u * 1024u * 1024u;
constexpr std::uint32_t kMaxResources = 4096;

std::uint32_t read_be32(const Byte* p) {
  return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
         (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

std::uint16_t read_be16(const Byte* p) {
  return static_cast<std::uint16_t>((static_cast<std::uint16_t>(p[0]) << 8) | p[1]);
}

bool id_eq(const Byte* p, const char* id) {
  return p[0] == static_cast<Byte>(id[0]) && p[1] == static_cast<Byte>(id[1]) &&
         p[2] == static_cast<Byte>(id[2]) && p[3] == static_cast<Byte>(id[3]);
}

void copy_id(char* dst, const Byte* src) {
  dst[0] = static_cast<char>(src[0]);
  dst[1] = static_cast<char>(src[1]);
  dst[2] = static_cast<char>(src[2]);
  dst[3] = static_cast<char>(src[3]);
}

BlorbPictureKind picture_kind(const char* type) {
  if (blorb_id_eq(type, "PNG ")) {
    return BlorbPictureKind::Png;
  }
  if (blorb_id_eq(type, "JPEG")) {
    return BlorbPictureKind::Jpeg;
  }
  if (blorb_id_eq(type, "Rect")) {
    return BlorbPictureKind::Rect;
  }
  return BlorbPictureKind::Unknown;
}

BlorbSoundKind sound_kind(const BlorbChunk& chunk) {
  if (blorb_id_eq(chunk.type, "OGGV")) {
    return BlorbSoundKind::Ogg;
  }
  if (blorb_id_eq(chunk.type, "MP3 ")) {
    return BlorbSoundKind::Mp3;
  }
  if (blorb_id_eq(chunk.type, "MOD ")) {
    return BlorbSoundKind::Mod;
  }
  if (blorb_id_eq(chunk.type, "SONG")) {
    return BlorbSoundKind::Song;
  }
  if (blorb_id_eq(chunk.type, "FORM") && chunk.data.size() >= 4 &&
      id_eq(chunk.data.data(), "AIFF")) {
    return BlorbSoundKind::Aiff;
  }
  return BlorbSoundKind::Unknown;
}

bool fail(BlorbFile& out, const char* msg) {
  out.ok = false;
  out.error = msg;
  return false;
}

}  // namespace

std::uint32_t blorb_fourcc(const char* id) noexcept {
  return (static_cast<std::uint32_t>(static_cast<Byte>(id[0])) << 24) |
         (static_cast<std::uint32_t>(static_cast<Byte>(id[1])) << 16) |
         (static_cast<std::uint32_t>(static_cast<Byte>(id[2])) << 8) |
         static_cast<std::uint32_t>(static_cast<Byte>(id[3]));
}

bool blorb_id_eq(const char* got, const char* want) noexcept {
  return got[0] == want[0] && got[1] == want[1] && got[2] == want[2] && got[3] == want[3];
}

bool looks_like_blorb(const Byte* data, std::size_t size) {
  return data != nullptr && size >= 12 && id_eq(data, "FORM") && id_eq(data + 8, "IFRS");
}

bool looks_like_blorb(const std::vector<Byte>& bytes) {
  return looks_like_blorb(bytes.data(), bytes.size());
}

const BlorbPicture* BlorbFile::picture(std::uint32_t number) const {
  for (const auto& pic : pictures) {
    if (pic.number == number) {
      return &pic;
    }
  }
  return nullptr;
}

const BlorbSound* BlorbFile::sound(std::uint32_t number) const {
  for (const auto& snd : sounds) {
    if (snd.number == number) {
      return &snd;
    }
  }
  return nullptr;
}

const BlorbChunk* BlorbFile::chunk_at(std::uint32_t start) const {
  for (const auto& chunk : chunks) {
    if (chunk.start == start) {
      return &chunk;
    }
  }
  return nullptr;
}

BlorbFile parse_blorb(const std::vector<Byte>& bytes) {
  BlorbFile out;
  if (bytes.size() > kMaxBlorbBytes) {
    fail(out, "Blorb file is too large");
    return out;
  }
  if (!looks_like_blorb(bytes)) {
    fail(out, "not a Blorb FORM IFRS file");
    return out;
  }
  const std::uint32_t form_len = read_be32(bytes.data() + 4);
  if (form_len < 4) {
    fail(out, "Blorb FORM length is too small");
    return out;
  }
  // Bound the scan by the bytes we actually have. A FORM length past EOF is
  // truncated. A FORM length shorter than the file is accepted only when the
  // declared span still covers a complete IFRS header; leftover bytes after a
  // well-formed FORM are ignored.
  std::size_t limit = bytes.size();
  const std::uint64_t declared = static_cast<std::uint64_t>(form_len) + 8u;
  if (declared > bytes.size()) {
    fail(out, "Blorb FORM length runs past the end of the file");
    return out;
  }
  if (declared >= 12) {
    limit = static_cast<std::size_t>(declared);
  }

  std::size_t off = 12;
  bool saw_ridx = false;
  int ridx_count = 0;
  int ifhd_count = 0;
  int reln_count = 0;
  int reso_count = 0;
  int apal_count = 0;
  int loop_count = 0;

  while (off + 8 <= limit) {
    const Byte* hdr = bytes.data() + off;
    const std::uint32_t chunk_len = read_be32(hdr + 4);
    const std::uint64_t payload_end = static_cast<std::uint64_t>(off) + 8u + chunk_len;
    if (payload_end > limit) {
      fail(out, "Blorb chunk runs past the end of the FORM");
      return out;
    }
    BlorbChunk chunk;
    copy_id(chunk.type, hdr);
    chunk.start = static_cast<std::uint32_t>(off);
    chunk.length = chunk_len;
    chunk.data.assign(bytes.begin() + static_cast<std::ptrdiff_t>(off + 8),
                      bytes.begin() + static_cast<std::ptrdiff_t>(payload_end));

    if (!saw_ridx) {
      if (!blorb_id_eq(chunk.type, "RIdx")) {
        fail(out, "Blorb FORM must start with RIdx");
        return out;
      }
      saw_ridx = true;
    }
    if (blorb_id_eq(chunk.type, "RIdx")) {
      ++ridx_count;
      if (ridx_count > 1) {
        fail(out, "Blorb has more than one RIdx chunk");
        return out;
      }
      if (chunk.data.size() < 4) {
        fail(out, "Blorb RIdx is too small");
        return out;
      }
      const std::uint32_t num = read_be32(chunk.data.data());
      if (num > kMaxResources) {
        fail(out, "Blorb RIdx resource count is too large");
        return out;
      }
      const std::uint64_t need = 4u + static_cast<std::uint64_t>(num) * 12u;
      if (chunk.data.size() < need) {
        fail(out, "Blorb RIdx is truncated");
        return out;
      }
      out.index.reserve(num);
      for (std::uint32_t i = 0; i < num; ++i) {
        const Byte* e = chunk.data.data() + 4 + i * 12;
        BlorbIndexEntry entry;
        entry.usage = read_be32(e);
        entry.number = read_be32(e + 4);
        entry.start = read_be32(e + 8);
        out.index.push_back(entry);
      }
    } else if (blorb_id_eq(chunk.type, "IFhd")) {
      ++ifhd_count;
      if (ifhd_count > 1) {
        fail(out, "Blorb has more than one IFhd chunk");
        return out;
      }
      if (chunk.data.size() < 13) {
        fail(out, "Blorb IFhd is truncated");
        return out;
      }
      out.has_ifhd = true;
      out.ifhd_release = read_be16(chunk.data.data());
      for (int i = 0; i < 6; ++i) {
        out.ifhd_serial[i] = static_cast<char>(chunk.data[static_cast<std::size_t>(2 + i)]);
      }
      out.ifhd_serial[6] = 0;
      out.ifhd_checksum = read_be16(chunk.data.data() + 8);
    } else if (blorb_id_eq(chunk.type, "RelN")) {
      ++reln_count;
      if (reln_count > 1) {
        fail(out, "Blorb has more than one RelN chunk");
        return out;
      }
      if (chunk.data.size() < 2) {
        fail(out, "Blorb RelN is truncated");
        return out;
      }
      out.release_number = read_be16(chunk.data.data());
    } else if (blorb_id_eq(chunk.type, "Reso")) {
      ++reso_count;
      if (reso_count > 1) {
        fail(out, "Blorb has more than one Reso chunk");
        return out;
      }
      if (chunk.data.size() < 24 || ((chunk.data.size() - 24) % 28) != 0) {
        fail(out, "Blorb Reso has a bad length");
        return out;
      }
      out.has_reso = true;
      out.reso.px = read_be32(chunk.data.data());
      out.reso.py = read_be32(chunk.data.data() + 4);
      out.reso.minx = read_be32(chunk.data.data() + 8);
      out.reso.miny = read_be32(chunk.data.data() + 12);
      out.reso.maxx = read_be32(chunk.data.data() + 16);
      out.reso.maxy = read_be32(chunk.data.data() + 20);
      const std::size_t n = (chunk.data.size() - 24) / 28;
      for (std::size_t i = 0; i < n; ++i) {
        const Byte* e = chunk.data.data() + 24 + i * 28;
        BlorbResolution::Entry entry;
        entry.number = read_be32(e);
        entry.ratnum = read_be32(e + 4);
        entry.ratden = read_be32(e + 8);
        entry.minnum = read_be32(e + 12);
        entry.minden = read_be32(e + 16);
        entry.maxnum = read_be32(e + 20);
        entry.maxden = read_be32(e + 24);
        out.reso.entries.push_back(entry);
      }
    } else if (blorb_id_eq(chunk.type, "APal")) {
      ++apal_count;
      if (apal_count > 1) {
        fail(out, "Blorb has more than one APal chunk");
        return out;
      }
      if ((chunk.data.size() % 4) != 0) {
        fail(out, "Blorb APal has a bad length");
        return out;
      }
      for (std::size_t i = 0; i + 4 <= chunk.data.size(); i += 4) {
        out.adaptive_palette.push_back(read_be32(chunk.data.data() + i));
      }
    } else if (blorb_id_eq(chunk.type, "Loop")) {
      ++loop_count;
      if (loop_count > 1) {
        fail(out, "Blorb has more than one Loop chunk");
        return out;
      }
      if ((chunk.data.size() % 8) != 0) {
        fail(out, "Blorb Loop has a bad length");
        return out;
      }
      for (std::size_t i = 0; i + 8 <= chunk.data.size(); i += 8) {
        BlorbLoop loop;
        loop.number = read_be32(chunk.data.data() + i);
        loop.repeats = read_be32(chunk.data.data() + i + 4);
        out.loops.push_back(loop);
      }
    }

    out.chunks.push_back(std::move(chunk));
    off = static_cast<std::size_t>(payload_end);
    if ((chunk_len & 1u) != 0) {
      if (off >= limit) {
        fail(out, "Blorb odd-length chunk is missing its pad byte");
        return out;
      }
      ++off;
    }
  }

  if (!saw_ridx) {
    fail(out, "Blorb is missing RIdx");
    return out;
  }
  if (off != limit) {
    fail(out, "Blorb FORM ends inside a chunk header");
    return out;
  }

  int exec_count = 0;
  for (std::size_t i = 0; i < out.index.size(); ++i) {
    const auto& entry = out.index[i];
    for (std::size_t j = 0; j < i; ++j) {
      if (out.index[j].usage == entry.usage && out.index[j].number == entry.number) {
        fail(out, "Blorb RIdx repeats a resource number");
        return out;
      }
    }
    if (entry.start < 12 || entry.start + 8 > limit) {
      fail(out, "Blorb RIdx start is outside the FORM");
      return out;
    }
    const BlorbChunk* chunk = out.chunk_at(entry.start);
    if (chunk == nullptr) {
      fail(out, "Blorb RIdx start does not point at a chunk");
      return out;
    }
    if (blorb_id_eq(chunk->type, "RelN") || blorb_id_eq(chunk->type, "Reso") ||
        blorb_id_eq(chunk->type, "APal") || blorb_id_eq(chunk->type, "Loop") ||
        blorb_id_eq(chunk->type, "RIdx") || blorb_id_eq(chunk->type, "IFhd")) {
      fail(out, "Blorb RIdx points at a non-resource chunk");
      return out;
    }
    if (entry.usage == static_cast<std::uint32_t>(BlorbUsage::Exec)) {
      ++exec_count;
      if (entry.number != 0) {
        fail(out, "Blorb Exec resource number must be 0");
        return out;
      }
      if (exec_count == 1) {
        out.has_exec = true;
        copy_id(out.exec_type, reinterpret_cast<const Byte*>(chunk->type));
        out.exec_bytes = chunk->data;
      }
    } else if (entry.usage == static_cast<std::uint32_t>(BlorbUsage::Pict)) {
      BlorbPicture pic;
      pic.number = entry.number;
      pic.kind = picture_kind(chunk->type);
      pic.bytes = chunk->data;
      if (pic.kind == BlorbPictureKind::Rect) {
        if (chunk->data.size() < 8) {
          fail(out, "Blorb Rect picture is truncated");
          return out;
        }
        pic.rect_width = read_be32(chunk->data.data());
        pic.rect_height = read_be32(chunk->data.data() + 4);
      }
      out.pictures.push_back(std::move(pic));
    } else if (entry.usage == static_cast<std::uint32_t>(BlorbUsage::Snd)) {
      BlorbSound snd;
      snd.number = entry.number;
      snd.kind = sound_kind(*chunk);
      snd.bytes = chunk->data;
      out.sounds.push_back(std::move(snd));
    }
  }

  out.ok = true;
  return out;
}

}  // namespace quendor
