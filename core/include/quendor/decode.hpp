#pragma once

#include "quendor/header.hpp"
#include "quendor/memory.hpp"
#include "quendor/types.hpp"

namespace quendor {

/// Decode one instruction at pc; does not evaluate variables.
[[nodiscard]] Instruction decode_instruction(const Memory& mem, const StoryHeader& hdr,
                                             Address pc);

[[nodiscard]] bool opcode_stores(OpCount count, Byte opcode, ZVersion ver);
[[nodiscard]] bool opcode_branches(OpCount count, Byte opcode, ZVersion ver);

}  // namespace quendor
