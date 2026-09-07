#include "quendor/vm.hpp"
#include "quendor/dictionary.hpp"
#include "quendor/text.hpp"

#include <cctype>
#include <cstdio>
#include <stdexcept>

namespace quendor {

namespace {

bool operand_is_varnum(const Instruction& insn, int idx) {
  if (idx < 0 || idx >= insn.operand_count) {
    return false;
  }
  if (insn.count == OpCount::OneOP) {
    return insn.opcode == 5 || insn.opcode == 6 || insn.opcode == 14;
  }
  if (insn.count == OpCount::TwoOP) {
    return idx == 0 && (insn.opcode == 4 || insn.opcode == 5 || insn.opcode == 13);
  }
  if (insn.count == OpCount::VAR) {
    return idx == 0 && insn.opcode == 9;
  }
  return false;
}

std::string to_lower_zscii(std::string s) {
  for (char& c : s) {
    if (c >= 'A' && c <= 'Z') {
      c = static_cast<char>(c - 'A' + 'a');
    }
  }
  return s;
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
  stream1_ = true;
  stream4_ = false;
  stream3_.clear();
  pending_sread_ = false;
  pending_text_ = 0;
  pending_parse_ = 0;
  if (mem_.size() >= 0x34) {
    mem_.write8(0x32, 0);
    mem_.write8(0x33, 0);
  }
  // Stream 2 tracks Flags2 bit 0
  if (mem_.size() >= 0x12) {
    // leave Flags2 as loaded from story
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

bool Vm::provide_input(const std::string& line) {
  if (!pending_sread_) {
    return false;
  }
  finish_sread(pending_text_, pending_parse_, line);
  pending_sread_ = false;
  if (state_ == RunState::NeedInput) {
    state_ = RunState::Running;
  }
  return true;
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

bool Vm::stream2_on() const {
  if (mem_.size() < 0x12) {
    return false;
  }
  return (mem_.read16(0x10) & 0x0001) != 0;
}

void Vm::set_stream2(bool on) {
  if (mem_.size() < 0x12) {
    return;
  }
  Word f = mem_.read16(0x10);
  if (on) {
    f = static_cast<Word>(f | 0x0001);
  } else {
    f = static_cast<Word>(f & ~static_cast<Word>(0x0001));
  }
  mem_.write16(0x10, f);
}

void Vm::print_zscii(Word z) {
  if (!stream3_.empty()) {
    MemStream& top = stream3_.back();
    // Store ZSCII as bytes; newline is 13. Bound to capacity / memory end.
    if (z <= 255) {
      if (top.capacity != 0 && top.count >= top.capacity) {
        return;
      }
      const Address addr = top.table + 2 + top.count;
      if (addr >= mem_.size()) {
        return;
      }
      mem_.write8(addr, static_cast<Byte>(z & 0xFF));
      ++top.count;
    }
    return;
  }
  if (stream1_) {
    host_.print_char(z);
  }
  if (stream2_on()) {
    host_.transcript_char(z);
  }
}

void Vm::print_number(std::int16_t n) {
  char buf[16];
  const int len = std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(n));
  for (int i = 0; i < len; ++i) {
    print_zscii(static_cast<Word>(static_cast<unsigned char>(buf[i])));
  }
}

void Vm::print_zstring(Address byte_addr) {
  decode_ztext(mem_, header_, byte_addr, [&](Word z) { print_zscii(z); });
}

void Vm::output_stream_op(std::int16_t number, Word table) {
  if (number == 0) {
    return;
  }
  const bool select = number > 0;
  const int stream = select ? number : -number;
  switch (stream) {
    case 1:
      stream1_ = select;
      break;
    case 2:
      set_stream2(select);
      break;
    case 3:
      if (select) {
        if (stream3_.size() >= 16) {
          fail("stream 3 nesting > 16");
          return;
        }
        MemStream ms;
        ms.table = table;
        ms.count = 0;
        // Max chars writable from table+2 up to static memory (or image end).
        const Address start = static_cast<Address>(table) + 2;
        Address limit = header_.static_memory != 0 ? header_.static_memory : mem_.size();
        if (limit > mem_.size()) {
          limit = mem_.size();
        }
        ms.capacity = (start < limit) ? static_cast<Word>(limit - start) : 0;
        stream3_.push_back(ms);
      } else {
        if (stream3_.empty()) {
          return;
        }
        MemStream ms = stream3_.back();
        stream3_.pop_back();
        mem_.write16(ms.table, ms.count);
      }
      break;
    case 4:
      stream4_ = select;
      break;
    default:
      break;
  }
}

void Vm::update_status_line() {
  const int ver = static_cast<int>(header_.version);
  if (ver < 1 || ver > 3) {
    return;
  }
  // Flags1 bit 4 = status unavailable (interpreter capability; 03b §10.2.1) — skip draw.
  if (mem_.size() >= 2 && (mem_.read8(0x01) & 0x10) != 0) {
    return;
  }

  const Word obj = mem_.read16(header_.globals + 0);
  std::string left;
  if (obj != 0) {
    try {
      left = decode_ztext_string(mem_, header_, objects_.short_name_addr(obj));
    } catch (...) {
      left.clear();
    }
  }

  const Word g1 = mem_.read16(header_.globals + 2);
  const Word g2 = mem_.read16(header_.globals + 4);
  std::string right;
  const bool time_game = (ver >= 3) && (mem_.read8(0x01) & 0x02) != 0;
  if (time_game) {
    const int hours24 = static_cast<int>(g1) % 24;
    const int minutes = static_cast<int>(g2) % 60;
    int hours12 = hours24 % 12;
    if (hours12 == 0) {
      hours12 = 12;
    }
    const char* ampm = (hours24 < 12) ? "AM" : "PM";
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d:%02d %s", hours12, minutes, ampm);
    right = buf;
  } else {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d/%u", static_cast<int>(static_cast<std::int16_t>(g1)),
                  static_cast<unsigned>(g2));
    right = buf;
  }
  host_.draw_status(left, right);
}

void Vm::echo_player_input(const std::string& line) {
  // Host echoes typed characters to the screen (stream 1) while reading.
  // VM records transcript (stream 2) and command script (stream 4).
  if (stream2_on()) {
    for (unsigned char c : line) {
      host_.transcript_char(c);
    }
    host_.transcript_char(13);
  }
  if (stream4_) {
    for (unsigned char c : line) {
      host_.record_input_char(c);
    }
    host_.record_input_char(13);
  }
}

std::string Vm::read_text_buffer_chars(Word text_buf) const {
  const int ver = static_cast<int>(header_.version);
  std::string stored;
  if (ver <= 4) {
    for (Address a = text_buf + 1;; ++a) {
      if (a >= mem_.size()) {
        break;
      }
      const Byte b = mem_.read8(a);
      if (b == 0) {
        break;
      }
      stored.push_back(static_cast<char>(b));
    }
  } else {
    const Byte n = mem_.read8(text_buf + 1);
    for (Byte i = 0; i < n; ++i) {
      const Address a = text_buf + 2 + i;
      if (a >= mem_.size()) {
        break;
      }
      stored.push_back(static_cast<char>(mem_.read8(a)));
    }
  }
  return stored;
}

void Vm::do_tokenise(Word text_buf, Word parse_buf, Word dictionary, Word flag) {
  if (parse_buf == 0) {
    return;
  }
  const Address dict_addr =
      (dictionary != 0) ? static_cast<Address>(dictionary) : header_.dictionary;
  const std::string stored = read_text_buffer_chars(text_buf);
  const auto tokens = lexical_analyse(mem_, header_, dict_addr, stored);
  write_parse_buffer(mem_, parse_buf, tokens, flag != 0);
}

void Vm::do_sread(Word text_buf, Word parse_buf) {
  const int ver = static_cast<int>(header_.version);
  if (ver <= 3) {
    update_status_line();
  }
  std::string line;
  if (!host_.read_line(line)) {
    pending_sread_ = true;
    pending_text_ = text_buf;
    pending_parse_ = parse_buf;
    state_ = RunState::NeedInput;
    return;
  }
  finish_sread(text_buf, parse_buf, line);
}

void Vm::finish_sread(Word text_buf, Word parse_buf, const std::string& raw_line) {
  const int ver = static_cast<int>(header_.version);
  std::string line = to_lower_zscii(raw_line);

  echo_player_input(line);

  if (ver <= 4) {
    const Byte maxlen = mem_.read8(text_buf);
    Byte n = 0;
    for (char ch : line) {
      if (n >= maxlen) {
        break;
      }
      mem_.write8(text_buf + 1 + n, static_cast<Byte>(static_cast<unsigned char>(ch)));
      ++n;
    }
    mem_.write8(text_buf + 1 + n, 0);  // zero terminator
  } else {
    // V5+ aread layout — P2 primarily targets V1–4; still honour count.
    const Byte maxlen = mem_.read8(text_buf);
    Byte n = 0;
    for (char ch : line) {
      if (n >= maxlen) {
        break;
      }
      mem_.write8(text_buf + 2 + n, static_cast<Byte>(static_cast<unsigned char>(ch)));
      ++n;
    }
    mem_.write8(text_buf + 1, n);
  }

  if (parse_buf != 0) {
    do_tokenise(text_buf, parse_buf, 0, 0);
  }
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
      ops[i] = insn.operands[i];
    } else {
      ops[i] = eval_operand(insn.types[i], insn.operands[i]);
    }
  }
  pc_ = insn.next_pc;
  execute(insn, ops, insn.operand_count);
}

}  // namespace quendor
