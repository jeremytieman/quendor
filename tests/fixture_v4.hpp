#pragma once

#include "quendor/types.hpp"

#include <vector>

namespace quendor::test {

/// One operand for a variable-form instruction.
/// kind 0 = large, 1 = small, 2 = variable number.
struct V4Operand {
  int kind = 1;
  Word value = 0;
};

/// Synthetic Version 4 image. Code is emitted at `pc`. `finish` writes the
/// scaled length and checksum. No commercial text.
class V4Story {
 public:
  static constexpr Address kGlobals = 0x0040;
  static constexpr Address kObjects = 0x0220;
  static constexpr Address kText = 0x0400;
  static constexpr Address kParse = 0x0480;
  static constexpr Address kScratch = 0x0500;

  V4Story(std::size_t size, Address static_base, Address main_pc, Byte version = 4);

  Address pc = 0;
  std::vector<Byte> image;
  Address static_base = 0;

  void at(Address addr) { pc = addr; }
  void emit(Byte value);
  void emit16(Word value);
  void op0(int opcode);
  void op0_store(int opcode, Byte var);
  void op1_small(int opcode, Byte value, int store_var = -1);
  void op1_large(int opcode, Word value, int store_var = -1);
  /// 1OP whose operand is a variable (evaluated, unless the opcode is a varnum).
  void op1_var(int opcode, Byte var);
  /// Variable form. `extra_types` emits the second type byte (call_vs2).
  /// `branch_offset` >= 0 appends a one-byte branch (0xC0 | offset) after store.
  void var_op(int opcode, const std::vector<V4Operand>& operands, int store_var = -1,
              bool extra_types = false, int branch_offset = -1);
  void form_2op(int opcode, const std::vector<V4Operand>& operands, int store_var = -1);
  /// Extended form (`0xBE`). `store_var` < 0 means the opcode does not store.
  void ext_op(int opcode, const std::vector<V4Operand>& operands, int store_var = -1);
  void routine_header(Address addr, Byte nlocals);

  [[nodiscard]] std::vector<Byte> finish();
};

}  // namespace quendor::test
