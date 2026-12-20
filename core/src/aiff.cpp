#include "quendor/aiff.hpp"

#include <cmath>
#include <cstring>

namespace quendor {
namespace {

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

int decode_extended_rate(const Byte* p) {
  const int sign = (p[0] & 0x80) ? -1 : 1;
  const int exp = ((p[0] & 0x7F) << 8) | p[1];
  std::uint64_t mant = 0;
  for (int i = 0; i < 8; ++i) {
    mant = (mant << 8) | p[2 + i];
  }
  if (exp == 0 && mant == 0) {
    return 0;
  }
  const int unbiased = exp - 16383;
  const long double value =
      std::ldexp(static_cast<long double>(mant), unbiased - 63) * static_cast<long double>(sign);
  if (value < 1.0L || value > 192000.0L) {
    return 0;
  }
  return static_cast<int>(value + 0.5L);
}

}  // namespace

AiffPcm decode_aiff(const Byte* data, std::size_t size) {
  AiffPcm out;
  if (data == nullptr || size < 12 || !id_eq(data, "AIFF")) {
    return out;
  }
  std::size_t off = 4;
  const Byte* comm = nullptr;
  std::uint32_t comm_len = 0;
  const Byte* ssnd = nullptr;
  std::uint32_t ssnd_len = 0;
  while (off + 8 <= size) {
    const std::uint32_t len = read_be32(data + off + 4);
    const std::uint64_t end = static_cast<std::uint64_t>(off) + 8u + len;
    if (end > size) {
      return AiffPcm{};
    }
    if (id_eq(data + off, "COMM")) {
      comm = data + off + 8;
      comm_len = len;
    } else if (id_eq(data + off, "SSND")) {
      ssnd = data + off + 8;
      ssnd_len = len;
    }
    off = static_cast<std::size_t>(end);
    if ((len & 1u) != 0) {
      if (off >= size) {
        return AiffPcm{};
      }
      ++off;
    }
  }
  if (comm == nullptr || comm_len < 18 || ssnd == nullptr || ssnd_len < 8) {
    return out;
  }
  const int channels = static_cast<int>(read_be16(comm));
  const std::uint32_t frames = read_be32(comm + 2);
  const int bits = static_cast<int>(read_be16(comm + 6));
  const int rate = decode_extended_rate(comm + 8);
  if (channels < 1 || channels > 2 || frames == 0 || rate <= 0 || (bits != 8 && bits != 16)) {
    return out;
  }
  const std::uint32_t offset = read_be32(ssnd);
  const std::size_t bytes_per = static_cast<std::size_t>(channels) * static_cast<std::size_t>(bits / 8);
  const std::uint64_t need = static_cast<std::uint64_t>(8) + offset +
                             static_cast<std::uint64_t>(frames) * bytes_per;
  if (need > ssnd_len) {
    return out;
  }
  const Byte* pcm = ssnd + 8 + offset;
  out.samples.resize(static_cast<std::size_t>(frames) * static_cast<std::size_t>(channels));
  for (std::size_t i = 0; i < out.samples.size(); ++i) {
    if (bits == 8) {
      const auto sample = static_cast<std::int8_t>(pcm[i]);
      out.samples[i] = static_cast<std::int16_t>(sample << 8);
    } else {
      out.samples[i] = static_cast<std::int16_t>(read_be16(pcm + i * 2));
    }
  }
  out.ok = true;
  out.channels = channels;
  out.sample_rate = rate;
  out.bits = 16;
  return out;
}

}  // namespace quendor
