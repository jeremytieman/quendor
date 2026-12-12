#include "fixture_v4.hpp"

#include <cstring>

namespace quendor::test {

V4Story::V4Story(std::size_t size, Address static_base_in, Address main_pc, Byte version)
    : pc(main_pc), image(size, 0), static_base(static_base_in) {
  image[0x00] = version;
  image[0x02] = 0;
  image[0x03] = 1;
  image[0x04] = static_cast<Byte>((static_base >> 8) & 0xFF);
  image[0x05] = static_cast<Byte>(static_base & 0xFF);
  image[0x06] = static_cast<Byte>((main_pc >> 8) & 0xFF);
  image[0x07] = static_cast<Byte>(main_pc & 0xFF);
  image[0x08] = static_cast<Byte>((static_base >> 8) & 0xFF);
  image[0x09] = static_cast<Byte>(static_base & 0xFF);
  image[0x0A] = static_cast<Byte>((kObjects >> 8) & 0xFF);
  image[0x0B] = static_cast<Byte>(kObjects & 0xFF);
  image[0x0C] = static_cast<Byte>((kGlobals >> 8) & 0xFF);
  image[0x0D] = static_cast<Byte>(kGlobals & 0xFF);
  image[0x0E] = image[0x04];
  image[0x0F] = image[0x05];
  const char serial[] = "261211";
  std::memcpy(&image[0x12], serial, 6);
  image[kText] = 32;
  image[kParse] = 8;
  if (static_base + 4 < image.size()) {
    image[static_base + 1] = 6;
  }
}

void V4Story::emit(Byte value) { image[pc++] = value; }

void V4Story::emit16(Word value) {
  emit(static_cast<Byte>((value >> 8) & 0xFF));
  emit(static_cast<Byte>(value & 0xFF));
}

void V4Story::op0(int opcode) { emit(static_cast<Byte>(0xB0 | opcode)); }

void V4Story::op0_store(int opcode, Byte var) {
  op0(opcode);
  emit(var);
}

void V4Story::op1_small(int opcode, Byte value, int store_var) {
  emit(static_cast<Byte>(0x90 | opcode));
  emit(value);
  if (store_var >= 0) {
    emit(static_cast<Byte>(store_var));
  }
}

void V4Story::op1_var(int opcode, Byte var) {
  emit(static_cast<Byte>(0xA0 | opcode));
  emit(var);
}

void V4Story::op1_large(int opcode, Word value, int store_var) {
  emit(static_cast<Byte>(0x80 | opcode));
  emit16(value);
  if (store_var >= 0) {
    emit(static_cast<Byte>(store_var));
  }
}

void V4Story::var_op(int opcode, const std::vector<V4Operand>& operands, int store_var,
                     bool extra_types, int branch_offset) {
  emit(static_cast<Byte>(0xE0 | opcode));
  const int type_bytes = extra_types ? 2 : 1;
  for (int tb = 0; tb < type_bytes; ++tb) {
    Byte packed = 0;
    for (int i = 0; i < 4; ++i) {
      const int index = tb * 4 + i;
      const int kind = (index < static_cast<int>(operands.size())) ? operands[static_cast<std::size_t>(index)].kind : 3;
      packed = static_cast<Byte>(packed | (kind << (6 - 2 * i)));
    }
    emit(packed);
  }
  for (const V4Operand& op : operands) {
    if (op.kind == 0) {
      emit16(op.value);
    } else {
      emit(static_cast<Byte>(op.value & 0xFF));
    }
  }
  if (store_var >= 0) {
    emit(static_cast<Byte>(store_var));
  }
  if (branch_offset >= 0) {
    emit(static_cast<Byte>(0xC0 | (branch_offset & 0x3F)));
  }
}

void V4Story::form_2op(int opcode, const std::vector<V4Operand>& operands, int store_var) {
  emit(static_cast<Byte>(0xC0 | opcode));
  Byte packed = 0;
  for (int i = 0; i < 4; ++i) {
    const int kind = (i < static_cast<int>(operands.size())) ? operands[static_cast<std::size_t>(i)].kind : 3;
    packed = static_cast<Byte>(packed | (kind << (6 - 2 * i)));
  }
  emit(packed);
  for (const V4Operand& op : operands) {
    if (op.kind == 0) {
      emit16(op.value);
    } else {
      emit(static_cast<Byte>(op.value & 0xFF));
    }
  }
  if (store_var >= 0) {
    emit(static_cast<Byte>(store_var));
  }
}

void V4Story::ext_op(int opcode, const std::vector<V4Operand>& operands, int store_var) {
  emit(0xBE);
  emit(static_cast<Byte>(opcode));
  Byte packed = 0;
  for (int i = 0; i < 4; ++i) {
    const int kind = (i < static_cast<int>(operands.size())) ? operands[static_cast<std::size_t>(i)].kind : 3;
    packed = static_cast<Byte>(packed | (kind << (6 - 2 * i)));
  }
  emit(packed);
  for (const V4Operand& op : operands) {
    if (op.kind == 0) {
      emit16(op.value);
    } else {
      emit(static_cast<Byte>(op.value & 0xFF));
    }
  }
  if (store_var >= 0) {
    emit(static_cast<Byte>(store_var));
  }
}

void V4Story::routine_header(Address addr, Byte nlocals) {
  image[addr] = nlocals;
  if (image[0x00] >= 5) {
    pc = addr + 1;
  } else {
    pc = addr + 1 + static_cast<Address>(nlocals) * 2;
  }
}

std::vector<Byte> V4Story::finish() {
  const Word scaled = static_cast<Word>(image.size() / 4);
  image[0x1A] = static_cast<Byte>((scaled >> 8) & 0xFF);
  image[0x1B] = static_cast<Byte>(scaled & 0xFF);
  Word sum = 0;
  for (Address a = 0x40; a < image.size(); ++a) {
    sum = static_cast<Word>(sum + image[a]);
  }
  image[0x1C] = static_cast<Byte>((sum >> 8) & 0xFF);
  image[0x1D] = static_cast<Byte>(sum & 0xFF);
  return image;
}

}  // namespace quendor::test
