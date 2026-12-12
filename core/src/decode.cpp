#include "quendor/decode.hpp"

namespace quendor {
namespace {

OperandType nybble_type(Byte bits) {
  switch (bits & 3) {
    case 0:
      return OperandType::LargeConstant;
    case 1:
      return OperandType::SmallConstant;
    case 2:
      return OperandType::Variable;
    default:
      return OperandType::Omitted;
  }
}

void read_operand(const Memory& mem, Address& pc, OperandType t, Word& out) {
  switch (t) {
    case OperandType::LargeConstant:
      out = mem.read16(pc);
      pc += 2;
      break;
    case OperandType::SmallConstant:
      out = mem.read8(pc);
      pc += 1;
      break;
    case OperandType::Variable:
      out = mem.read8(pc);
      pc += 1;
      break;
    case OperandType::Omitted:
      out = 0;
      break;
  }
}

}  // namespace

bool opcode_stores(OpCount count, Byte opcode, ZVersion ver) {
  const int v = static_cast<int>(ver);
  switch (count) {
    case OpCount::TwoOP:
      switch (opcode) {
        case 8:
        case 9:
        case 15:
        case 16:
        case 17:
        case 18:
        case 19:
        case 20:
        case 21:
        case 22:
        case 23:
        case 24:
          return true;
        case 25:
          return v >= 4;  // call_2s
        default:
          return false;
      }
    case OpCount::OneOP:
      switch (opcode) {
        case 1:
        case 2:
        case 3:
        case 4:
        case 14:
          return true;
        case 8:
          return v >= 4;  // call_1s
        case 15:
          return v <= 4;  // not; V5+ is call_1n (no store)
        default:
          return false;
      }
    case OpCount::ZeroOP:
      // save/restore store a result in V4. V1–3 branch. V5+ uses EXT.
      if ((opcode == 5 || opcode == 6) && v == 4) {
        return true;
      }
      // catch (V5+) stores via opcode 9.
      return (opcode == 9 && v >= 5);
    case OpCount::VAR:
      switch (opcode) {
        case 0:   // call
        case 7:   // random
          return true;
        case 4:
          return v >= 5;  // aread stores terminator
        case 12:
          return v >= 4;  // call_vs2
        case 22:
          return v >= 4;  // read_char
        case 23:
          return v >= 4;  // scan_table
        case 24:
          return v >= 5;  // not
        default:
          return false;
      }
    case OpCount::EXT:
      switch (opcode) {
        case 0:   // save
        case 1:   // restore
        case 2:   // log_shift
        case 3:   // art_shift
        case 4:   // set_font
        case 9:   // save_undo
        case 10:  // restore_undo
        case 12:  // check_unicode
        case 19:  // get_wind_prop (V6)
        case 29:  // buffer_screen (1.1)
          return true;
        default:
          return false;  // print_unicode and the picture ops do not store
      }
  }
  return false;
}

bool opcode_branches(OpCount count, Byte opcode, ZVersion ver) {
  const int v = static_cast<int>(ver);
  switch (count) {
    case OpCount::TwoOP:
      return (opcode >= 1 && opcode <= 7) || opcode == 10;
    case OpCount::OneOP:
      return opcode == 0 || opcode == 1 || opcode == 2;
    case OpCount::ZeroOP:
      switch (opcode) {
        case 5:
        case 6:
          return v <= 3;
        case 13:
        case 15:
          return true;
        default:
          return false;
      }
    case OpCount::VAR:
      return opcode == 23 || (opcode == 31 && v >= 5);  // scan_table, check_arg_count
    case OpCount::EXT:
      // picture_data, push_stack, make_menu. V5 stories do not emit these.
      return opcode == 6 || opcode == 24 || opcode == 27;
  }
  return false;
}

Instruction decode_instruction(const Memory& mem, const StoryHeader& hdr, Address pc) {
  Instruction insn;
  const Byte opbyte = mem.read8(pc++);
  insn.raw_opcode = opbyte;
  const ZVersion ver = hdr.version;
  const int v = static_cast<int>(ver);

  OperandType types[8]{};
  int max_ops = 0;

  if (opbyte == 0xBE && v >= 5) {
    insn.form = OpForm::Extended;
    insn.count = OpCount::EXT;
    insn.opcode = mem.read8(pc++);
    const Byte tb = mem.read8(pc++);
    for (int i = 0; i < 4; ++i) {
      types[i] = nybble_type(static_cast<Byte>(tb >> (6 - 2 * i)));
    }
    max_ops = 4;
  } else if ((opbyte & 0xC0) == 0xC0) {
    insn.form = OpForm::Variable;
    const Byte tb = mem.read8(pc++);
    for (int i = 0; i < 4; ++i) {
      types[i] = nybble_type(static_cast<Byte>(tb >> (6 - 2 * i)));
    }
    max_ops = 4;
    if (opbyte >= 0xE0) {
      insn.count = OpCount::VAR;
      insn.opcode = static_cast<Byte>(opbyte & 0x1F);
      if ((insn.opcode == 12 || insn.opcode == 26) && v >= 4) {
        const Byte tb2 = mem.read8(pc++);
        for (int i = 0; i < 4; ++i) {
          types[4 + i] = nybble_type(static_cast<Byte>(tb2 >> (6 - 2 * i)));
        }
        max_ops = 8;
      }
    } else {
      insn.count = OpCount::TwoOP;
      insn.opcode = static_cast<Byte>(opbyte & 0x1F);
    }
  } else if ((opbyte & 0xC0) == 0x80) {
    insn.form = OpForm::Short;
    const Byte top = static_cast<Byte>((opbyte >> 4) & 0x3);
    if (top == 3) {
      insn.count = OpCount::ZeroOP;
      insn.opcode = static_cast<Byte>(opbyte & 0x0F);
      max_ops = 0;
    } else {
      insn.count = OpCount::OneOP;
      insn.opcode = static_cast<Byte>(opbyte & 0x0F);
      types[0] = (top == 0)   ? OperandType::LargeConstant
                 : (top == 1) ? OperandType::SmallConstant
                              : OperandType::Variable;
      max_ops = 1;
    }
  } else {
    insn.form = OpForm::Long;
    insn.count = OpCount::TwoOP;
    insn.opcode = static_cast<Byte>(opbyte & 0x1F);
    types[0] = (opbyte & 0x40) ? OperandType::Variable : OperandType::SmallConstant;
    types[1] = (opbyte & 0x20) ? OperandType::Variable : OperandType::SmallConstant;
    max_ops = 2;
  }

  insn.operand_count = 0;
  bool seen_omit = false;
  for (int i = 0; i < max_ops; ++i) {
    const OperandType t = types[i];
    if (insn.form == OpForm::Variable || insn.form == OpForm::Extended) {
      if (seen_omit || t == OperandType::Omitted) {
        seen_omit = true;
        continue;
      }
    }
    if (t == OperandType::Omitted) {
      continue;
    }
    insn.types[insn.operand_count] = t;
    read_operand(mem, pc, t, insn.operands[insn.operand_count]);
    ++insn.operand_count;
  }

  if (opcode_stores(insn.count, insn.opcode, ver)) {
    insn.has_store = true;
    insn.store_pc = pc;
    insn.store_var = mem.read8(pc++);
  }

  if (opcode_branches(insn.count, insn.opcode, ver)) {
    insn.has_branch = true;
    insn.branch_pc = pc;
    const Byte b1 = mem.read8(pc++);
    insn.branch_on_true = (b1 & 0x80) != 0;
    if (b1 & 0x40) {
      insn.branch_offset = b1 & 0x3F;
    } else {
      const Byte b2 = mem.read8(pc++);
      int off = ((b1 & 0x3F) << 8) | b2;
      if (off & 0x2000) {
        off |= ~0x3FFF;
      }
      insn.branch_offset = off;
    }
  }

  if (insn.count == OpCount::ZeroOP && (insn.opcode == 2 || insn.opcode == 3)) {
    insn.text_addr = pc;
    while (true) {
      const Word w = mem.read16(pc);
      pc += 2;
      if (w & 0x8000) {
        break;
      }
    }
  }

  insn.next_pc = pc;
  return insn;
}

}  // namespace quendor
