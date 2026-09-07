#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

namespace quendor {

using Byte = std::uint8_t;
using Word = std::uint16_t;
using Address = std::uint32_t;  // byte address; stories up to 512KB

enum class ZVersion : Byte {
  V1 = 1,
  V2 = 2,
  V3 = 3,
  V4 = 4,
  V5 = 5,
  V6 = 6,
  V7 = 7,
  V8 = 8,
};

enum class OperandType : Byte {
  LargeConstant = 0,  // 00
  SmallConstant = 1,  // 01
  Variable = 2,       // 10
  Omitted = 3,        // 11
};

enum class OpForm : Byte {
  Long,
  Short,
  Variable,
  Extended,
};

enum class OpCount : Byte {
  ZeroOP,
  OneOP,
  TwoOP,
  VAR,
  EXT,
};

struct Instruction {
  OpForm form = OpForm::Long;
  OpCount count = OpCount::TwoOP;
  Byte opcode = 0;
  Byte raw_opcode = 0;
  OperandType types[8]{};
  Word operands[8]{};
  int operand_count = 0;
  bool has_store = false;
  Byte store_var = 0;
  bool has_branch = false;
  bool branch_on_true = true;
  int branch_offset = 0;
  Address branch_pc = 0;  // address of branch bytes (Quetzal IFhd PC for V<=3)
  Address store_pc = 0;   // address of store byte (Quetzal IFhd PC for V>=4)
  Address text_addr = 0;
  Address next_pc = 0;
};

enum class RunState {
  Running,
  StoppedQuit,
  StoppedError,
  NeedInput,
};

}  // namespace quendor
