#pragma once

#include "quendor/header.hpp"
#include "quendor/memory.hpp"
#include "quendor/stack.hpp"
#include "quendor/types.hpp"

#include <string>
#include <vector>

namespace quendor {

/// Decoded Quetzal 1.4 IFZS save (memory + stacks still need apply helpers).
struct QuetzalSave {
  Word release = 0;
  char serial[6]{};
  Word checksum = 0;
  Address resume_pc = 0;  // IFhd PC (branch/store of save insn)
  bool used_cmem = true;
  std::vector<Byte> mem_chunk;   // CMem encoded or UMem dump
  std::vector<Byte> stks_chunk;  // Stks body
  std::size_t stks_frame_count = 0;
  bool has_dummy_oldest = false;
};

struct QuetzalEncodeInput {
  const StoryHeader* header = nullptr;
  const Memory* mem = nullptr;
  const Byte* original_dynamic = nullptr;
  Address original_dynamic_len = 0;
  const Stack* stack = nullptr;
  Address resume_pc = 0;
  bool prefer_cmem = true;
};

[[nodiscard]] std::vector<Byte> encode_quetzal(const QuetzalEncodeInput& in);

struct QuetzalDecodeResult {
  bool ok = false;
  std::string error;
  QuetzalSave save;
};

[[nodiscard]] QuetzalDecodeResult decode_quetzal(const std::vector<Byte>& data);

/// Decode CMem/UMem into `out` (exactly `dyn_len` bytes). Does not touch Memory.
/// For CMem, `original` is the pristine story dynamic image. A short CMem
/// (trailing XOR zeros omitted) leaves the rest equal to `original`.
[[nodiscard]] bool decode_quetzal_dynamic(const QuetzalSave& save, const Byte* original,
                                         Address dyn_len, std::vector<Byte>& out,
                                         std::string* error_out);

/// Decode Stks into call frames and the evaluation stack. Does not touch Stack.
/// Non-V6: the oldest frame is Quetzal's dummy (evaluation stack only).
[[nodiscard]] bool decode_quetzal_stacks(const std::vector<Byte>& stks_data, ZVersion version,
                                        std::vector<CallFrame>& frames, std::vector<Word>& eval,
                                        std::string* error_out);

/// Apply CMem/UMem into dynamic memory (0 .. dyn_len). Writes only after the
/// chunk decodes fully. For CMem, `original` must be the pristine story image.
[[nodiscard]] bool apply_quetzal_memory(Memory& mem, const QuetzalSave& save,
                                        const Byte* original, Address dyn_len,
                                        std::string* error_out);

/// Apply Stks into Stack. Non-V6: first frame is Quetzal dummy (eval only).
/// Replaces stack state only after the chunk decodes fully.
[[nodiscard]] bool apply_quetzal_stacks(Stack& stack, const std::vector<Byte>& stks_data,
                                        ZVersion version, std::string* error_out);

[[nodiscard]] std::vector<Byte> encode_stks_body(const Stack& stack, ZVersion version);

[[nodiscard]] std::vector<Byte> encode_cmem(const Byte* dynamic, const Byte* original,
                                            Address len);

}  // namespace quendor
