#include "quendor/vm.hpp"
#include "quendor/text.hpp"

#include <stdexcept>

namespace quendor {

namespace {

// Spec §4.2.3: these opcodes take a variable *number* (not an evaluated value).
bool operand_is_varnum(const Instruction& insn, int idx) {
  if (idx < 0 || idx >= insn.operand_count) {
    return false;
  }
  if (insn.count == OpCount::OneOP) {
    // inc, dec, load
    return insn.opcode == 5 || insn.opcode == 6 || insn.opcode == 14;
  }
  if (insn.count == OpCount::TwoOP) {
    // first operand of dec_chk, inc_chk, store
    return idx == 0 && (insn.opcode == 4 || insn.opcode == 5 || insn.opcode == 13);
  }
  if (insn.count == OpCount::VAR) {
    // pull
    return idx == 0 && insn.opcode == 9;
  }
  return false;
}

}  // namespace

bool Vm::load(std::vector<Byte> story_bytes, std::string* error_out) {
  const LoadResult r = load_story_bytes(mem_, std::move(story_bytes));
  if (!r.ok) {
    if (error_out) {
      *error_out = r.error;
    }
    last_error_ = r.error;
    return false;
  }
  header_ = r.header;
  objects_.reset(&mem_, &header_);
  reset();
  return true;
}

bool Vm::load_file(const std::string& path, std::string* error_out) {
  const LoadResult r = load_story_file(mem_, path);
  if (!r.ok) {
    if (error_out) {
      *error_out = r.error;
    }
    last_error_ = r.error;
    return false;
  }
  header_ = r.header;
  objects_.reset(&mem_, &header_);
  reset();
  return true;
}

void Vm::reset() {
  stack_.reset();
  last_error_.clear();
  state_ = RunState::Running;
  rng_state_ = 1;
  if (mem_.size() >= 0x34) {
    mem_.write8(0x32, 0);
    mem_.write8(0x33, 0);
  }
  if (header_.version == ZVersion::V6) {
    pc_ = 0;
    do_call(static_cast<Word>(header_.initial_pc), nullptr, 0, true, 0);
  } else {
    pc_ = header_.initial_pc;
  }
}

RunState Vm::run(std::uint64_t max_instructions) {
  std::uint64_t n = 0;
  while (state_ == RunState::Running) {
    if (max_instructions != 0 && n >= max_instructions) {
      break;
    }
    try {
      step();
    } catch (const std::exception& ex) {
      fail(ex.what());
      break;
    }
    ++n;
  }
  return state_;
}

void Vm::fail(const std::string& msg) {
  last_error_ = msg;
  state_ = RunState::StoppedError;
  host_.fatal(msg);
}

Word Vm::read_var(Byte var) {
  if (var == 0) {
    return stack_.pop_eval();
  }
  if (var <= 15) {
    return stack_.read_local_or_stack(var);
  }
  const Address addr = header_.globals + static_cast<Address>(var - 16) * 2;
  return mem_.read16(addr);
}

void Vm::write_var(Byte var, Word value) {
  if (var == 0) {
    stack_.push_eval(value);
    return;
  }
  if (var <= 15) {
    stack_.write_local_or_stack(var, value);
    return;
  }
  const Address addr = header_.globals + static_cast<Address>(var - 16) * 2;
  mem_.write16_game(addr, value);
}

Word Vm::eval_operand(OperandType type, Word raw) {
  if (type == OperandType::Variable) {
    return read_var(static_cast<Byte>(raw & 0xFF));
  }
  return raw;
}

void Vm::do_store(Byte var, Word value) { write_var(var, value); }

void Vm::do_branch(const Instruction& insn, bool condition) {
  const bool take = insn.branch_on_true ? condition : !condition;
  if (!take) {
    return;
  }
  if (insn.branch_offset == 0) {
    do_return(0);
    return;
  }
  if (insn.branch_offset == 1) {
    do_return(1);
    return;
  }
  pc_ = static_cast<Address>(static_cast<std::int32_t>(insn.next_pc) + insn.branch_offset - 2);
}

void Vm::do_call(Word packed, const Word* args, int nargs, bool discard, Byte store_var) {
  if (packed == 0) {
    if (!discard) {
      do_store(store_var, 0);
    }
    return;
  }
  const Address routine = header_.unpack_routine(packed);
  const Byte nlocals = mem_.read8(routine);
  if (nlocals > 15) {
    fail("routine with >15 locals");
    return;
  }
  CallFrame frame;
  frame.return_pc = pc_;
  frame.num_locals = nlocals;
  frame.arg_count = static_cast<Byte>(nargs > 15 ? 15 : nargs);
  frame.discard_result = discard;
  frame.store_var = store_var;

  Address cursor = routine + 1;
  const int ver = static_cast<int>(header_.version);
  for (int i = 0; i < nlocals; ++i) {
    Word init = 0;
    if (ver <= 4) {
      init = mem_.read16(cursor);
      cursor += 2;
    }
    frame.locals[i] = init;
  }
  for (int i = 0; i < nargs && i < nlocals; ++i) {
    frame.locals[i] = args[i];
  }

  stack_.push_frame(frame);
  pc_ = cursor;
}

void Vm::do_return(Word value) {
  if (!stack_.has_frame()) {
    fail("return from initial environment (illegal)");
    return;
  }
  const CallFrame frame = stack_.pop_frame();
  pc_ = frame.return_pc;
  if (!frame.discard_result) {
    do_store(frame.store_var, value);
  }
}

void Vm::print_zscii(Word z) { host_.print_char(z); }

void Vm::print_zstring(Address byte_addr) {
  decode_ztext(mem_, header_, byte_addr, [&](Word z) { print_zscii(z); });
}

Word Vm::random_op(Word range) {
  if (range == 0) {
    rng_state_ = 1;
    return 0;
  }
  if (static_cast<std::int16_t>(range) < 0) {
    rng_state_ = static_cast<Word>(-static_cast<std::int16_t>(range));
    return 0;
  }
  rng_state_ = static_cast<Word>(rng_state_ * 0x41C6 + 0x3309);
  return static_cast<Word>((rng_state_ % range) + 1);
}

void Vm::step() {
  const Instruction insn = decode_instruction(mem_, header_, pc_);
  Word ops[8]{};
  for (int i = 0; i < insn.operand_count; ++i) {
    if (operand_is_varnum(insn, i)) {
      // Spec §4.2.3: keep raw variable number (do not read/pop the variable).
      ops[i] = insn.operands[i];
    } else {
      ops[i] = eval_operand(insn.types[i], insn.operands[i]);
    }
  }
  pc_ = insn.next_pc;
  execute(insn, ops, insn.operand_count);
}

}  // namespace quendor
