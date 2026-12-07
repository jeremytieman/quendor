#include "quendor/vm.hpp"
#include "quendor/dictionary.hpp"
#include "quendor/quetzal.hpp"
#include "quendor/text.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <random>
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
  story_image_ = story_bytes;
  const LoadResult r = load_story_bytes(mem_, std::move(story_bytes));
  if (!r.ok) {
    story_image_.clear();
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
  story_image_.assign(mem_.data(), mem_.data() + mem_.size());
  objects_.reset(&mem_, &header_);
  reset();
  return true;
}

void Vm::apply_rst_header_fields() {
  // V3 pause: claim Standard revision 0.0 until later profiles raise it.
  if (mem_.size() >= 0x34) {
    mem_.write8(0x32, 0);
    mem_.write8(0x33, 0);
  }
}

void Vm::reload_dynamic_from_story() {
  const Address dyn = header_.static_memory;
  if (story_image_.empty() || dyn == 0) {
    return;
  }
  const Address n = std::min<Address>(dyn, static_cast<Address>(story_image_.size()));
  const Address lim = std::min<Address>(n, static_cast<Address>(mem_.size()));
  for (Address a = 0; a < lim; ++a) {
    mem_.write8(a, story_image_[a]);
  }
}

void Vm::reset() {
  stack_.reset();
  last_error_.clear();
  state_ = RunState::Running;
  // Random mode is the default after start and restart (03c §14). A fixed
  // seed would replay the same daemon moves every session.
  reseed_unpredictable();
  stream1_ = true;
  stream4_ = false;
  stream3_.clear();
  pending_sread_ = false;
  pending_text_ = 0;
  pending_parse_ = 0;
  apply_rst_header_fields();
  if (header_.version == ZVersion::V6) {
    pc_ = 0;
    do_call(static_cast<Word>(header_.initial_pc), nullptr, 0, true, 0);
  } else {
    pc_ = header_.initial_pc;
  }
}

void Vm::restart() {
  Word preserve = 0;
  if (mem_.size() >= 0x12) {
    preserve = static_cast<Word>(mem_.read16(0x10) & 0x0003);
  }
  reload_dynamic_from_story();
  if (mem_.size() >= 0x12) {
    Word f = mem_.read16(0x10);
    f = static_cast<Word>((f & ~static_cast<Word>(0x0003)) | preserve);
    mem_.write16(0x10, f);
  }
  header_ = parse_header(mem_);
  objects_.reset(&mem_, &header_);
  reset();
  // Preserve Flags2 bits again after reset left story values.
  if (mem_.size() >= 0x12) {
    Word f = mem_.read16(0x10);
    f = static_cast<Word>((f & ~static_cast<Word>(0x0003)) | preserve);
    mem_.write16(0x10, f);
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
  // Flags1 bit 4 = status unavailable (interpreter capability; 03b Sec.10.2.1) - skip draw.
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
  // Position is the byte offset in the text buffer. V1–4 text starts at byte 1;
  // V5+ has a count in byte 1, so characters start at byte 2.
  const int text_origin = (static_cast<int>(header_.version) <= 4) ? 1 : 2;
  const auto tokens = lexical_analyse(mem_, header_, dict_addr, stored, text_origin);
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
    // V5+ aread layout - P2 primarily targets V1-4; still honour count.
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

void Vm::reseed_unpredictable() {
  rng_predictable_ = false;
  rng_pred_mod_ = 0;
  rng_pred_next_ = 1;
  std::uint32_t s = 0;
  try {
    std::random_device rd;
    s = static_cast<std::uint32_t>(rd());
  } catch (...) {
    s = 0;
  }
  const auto ticks = static_cast<std::uint32_t>(
      std::chrono::high_resolution_clock::now().time_since_epoch().count());
  s ^= ticks;
  s *= 0x9E3779B9u;
  if (s == 0) {
    s = 0x6D2B79F5u;
  }
  rng_state_ = s;
}

void Vm::seed_random(int seed) {
  if (seed == 0) {
    reseed_unpredictable();
    return;
  }
  std::uint32_t mag = 0;
  if (seed == -32768) {
    mag = 32768u;
  } else if (seed < 0) {
    mag = static_cast<std::uint32_t>(-seed);
  } else {
    mag = static_cast<std::uint32_t>(seed);
  }
  rng_predictable_ = true;
  rng_pred_mod_ = mag;
  rng_pred_next_ = 1;
  rng_state_ = mag * 0x9E3779B9u + 1u;
  if (rng_state_ == 0) {
    rng_state_ = 1;
  }
}

Word Vm::random_uniform(Word range) {
  // Rejection sampling: a 16-bit LCG modulo range was biased and, with
  // multiplier 0x41C6, collapsed to a 16-state cycle (random 2 always
  // returned 2). This 32-bit LCG has full period; discard the leftover
  // tail so every residue in 0..range-1 is equally likely.
  const std::uint32_t r = range;
  const std::uint64_t bound = (0x100000000ull / r) * static_cast<std::uint64_t>(r);
  std::uint32_t x = 0;
  do {
    rng_state_ = rng_state_ * 1664525u + 1013904223u;
    x = rng_state_;
  } while (static_cast<std::uint64_t>(x) >= bound);
  return static_cast<Word>(static_cast<std::uint32_t>(x % r) + 1u);
}

Word Vm::random_op(Word range) {
  if (range == 0) {
    reseed_unpredictable();
    return 0;
  }
  const auto signed_range = static_cast<std::int16_t>(range);
  if (signed_range < 0) {
    // 0x8000 is -32768; negating that signed value is undefined.
    const std::uint32_t mag =
        (range == 0x8000) ? 32768u : static_cast<std::uint32_t>(-signed_range);
    rng_predictable_ = true;
    rng_pred_mod_ = mag;
    rng_pred_next_ = 1;
    rng_state_ = mag * 0x9E3779B9u + 1u;
    if (rng_state_ == 0) {
      rng_state_ = 1;
    }
    return 0;
  }
  // Standards remark (03c §14): |S| < 1000 cycles 1..S, then folds into 1..range.
  if (rng_predictable_ && rng_pred_mod_ > 0 && rng_pred_mod_ < 1000) {
    const std::uint32_t v = rng_pred_next_;
    rng_pred_next_ = (rng_pred_next_ >= rng_pred_mod_) ? 1u : rng_pred_next_ + 1u;
    return static_cast<Word>(((v - 1u) % range) + 1u);
  }
  return random_uniform(range);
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


void Vm::apply_branch_bytes(Address branch_pc, bool condition) {
  Instruction insn;
  insn.has_branch = true;
  Address pc = branch_pc;
  const Byte b1 = mem_.read8(pc++);
  insn.branch_on_true = (b1 & 0x80) != 0;
  if (b1 & 0x40) {
    insn.branch_offset = b1 & 0x3F;
  } else {
    const Byte b2 = mem_.read8(pc++);
    int off = ((b1 & 0x3F) << 8) | b2;
    if (off & 0x2000) {
      off |= ~0x3FFF;
    }
    insn.branch_offset = off;
  }
  insn.next_pc = pc;
  do_branch(insn, condition);
}

void Vm::do_save(const Instruction& insn) {
  const int ver = static_cast<int>(header_.version);
  Address resume = 0;
  if (ver <= 3) {
    if (!insn.has_branch) {
      fail("save without branch");
      return;
    }
    resume = insn.branch_pc;
  } else {
    if (!insn.has_store) {
      fail("save without store");
      return;
    }
    resume = insn.store_pc;
  }

  try {
    QuetzalEncodeInput in;
    in.header = &header_;
    in.mem = &mem_;
    in.original_dynamic = story_image_.data();
    in.original_dynamic_len = static_cast<Address>(story_image_.size());
    in.stack = &stack_;
    in.resume_pc = resume;
    in.prefer_cmem = true;
    const std::vector<Byte> blob = encode_quetzal(in);
    const bool ok = host_.save_quetzal(blob);
    if (ver <= 3) {
      do_branch(insn, ok);
    } else if (insn.has_store) {
      do_store(insn.store_var, ok ? 1 : 0);
    }
  } catch (const std::exception& ex) {
    fail(std::string("save failed: ") + ex.what());
  }
}

void Vm::restore_soft_fail(const Instruction& insn, const std::string& why) {
  if (!why.empty()) {
    host_.diagnostic(why);
  }
  const int ver = static_cast<int>(header_.version);
  if (ver <= 3) {
    if (insn.has_branch) {
      do_branch(insn, false);
    }
  } else if (insn.has_store) {
    do_store(insn.store_var, 0);
  }
}

void Vm::do_restore(const Instruction& insn) {
  // Any failure here must branch/store false and leave the machine as it was.
  // fatal() is not reachable from restore input.
  try {
    const int ver = static_cast<int>(header_.version);
    std::vector<Byte> blob;
    if (!host_.restore_quetzal(blob)) {
      restore_soft_fail(insn, "");
      return;
    }

    const QuetzalDecodeResult dec = decode_quetzal(blob);
    if (!dec.ok) {
      restore_soft_fail(insn, dec.error.empty() ? "restore: not a Quetzal save" : "restore: " + dec.error);
      return;
    }

    if (dec.save.release != header_.release || dec.save.checksum != header_.checksum ||
        std::memcmp(dec.save.serial, header_.serial, 6) != 0) {
      restore_soft_fail(insn, "restore: story mismatch");
      return;
    }

    const Address dyn_len = header_.static_memory;
    if (dyn_len == 0 || dyn_len > mem_.size() || story_image_.size() < dyn_len) {
      restore_soft_fail(insn, "restore: bad dynamic length");
      return;
    }

    std::string err;
    std::vector<Byte> dyn;
    if (!decode_quetzal_dynamic(dec.save, story_image_.data(), dyn_len, dyn, &err)) {
      restore_soft_fail(insn, err.empty() ? "restore: bad memory chunk" : "restore: " + err);
      return;
    }
    if (dyn.size() != dyn_len || dyn.size() < 64 || dyn[0] < 1 || dyn[0] > 8) {
      restore_soft_fail(insn, "restore: invalid header in save");
      return;
    }

    std::vector<CallFrame> frames;
    std::vector<Word> eval;
    if (!decode_quetzal_stacks(dec.save.stks_chunk, header_.version, frames, eval, &err)) {
      restore_soft_fail(insn, err.empty() ? "restore: bad stack chunk" : "restore: " + err);
      return;
    }

    // Resume PC is checked against the bytes that will be in force after the
    // dynamic image is installed (high memory is not part of the save).
    auto byte_at = [&](Address addr) -> int {
      if (addr < dyn.size()) {
        return dyn[addr];
      }
      if (addr < mem_.size()) {
        return mem_.read8(addr);
      }
      return -1;
    };

    const Address resume = dec.save.resume_pc;
    if (ver <= 3) {
      const int b1 = byte_at(resume);
      if (b1 < 0) {
        restore_soft_fail(insn, "restore: resume PC out of range");
        return;
      }
      int offset = 0;
      if ((b1 & 0x40) != 0) {
        offset = b1 & 0x3F;
      } else {
        const int b2 = byte_at(resume + 1);
        if (b2 < 0) {
          restore_soft_fail(insn, "restore: resume PC out of range");
          return;
        }
        offset = ((b1 & 0x3F) << 8) | b2;
        if ((offset & 0x2000) != 0) {
          offset |= ~0x3FFF;
        }
      }
      // Offset 0/1 returns. do_return() calls fatal with an empty stack.
      if ((offset == 0 || offset == 1) && frames.empty()) {
        restore_soft_fail(insn, "restore: resume branch returns with empty stack");
        return;
      }
    } else {
      const int store_b = byte_at(resume);
      if (store_b < 0) {
        restore_soft_fail(insn, "restore: resume PC out of range");
        return;
      }
      const Byte store_var = static_cast<Byte>(store_b);
      if (store_var >= 1 && store_var <= 15) {
        if (frames.empty() || store_var > frames.back().num_locals) {
          restore_soft_fail(insn, "restore: store variable has no local");
          return;
        }
      } else if (store_var >= 16) {
        const Word globals = static_cast<Word>((static_cast<Word>(dyn[0x0C]) << 8) | dyn[0x0D]);
        const Word static_mem = static_cast<Word>((static_cast<Word>(dyn[0x0E]) << 8) | dyn[0x0F]);
        const Address addr = static_cast<Address>(globals) +
                             static_cast<Address>(store_var - 16) * 2u;
        if (addr + 1 >= mem_.size() || (static_mem != 0 && addr + 1 >= static_mem)) {
          restore_soft_fail(insn, "restore: store variable out of range");
          return;
        }
      }
    }

    Word preserve = 0;
    if (mem_.size() >= 0x12) {
      preserve = static_cast<Word>(mem_.read16(0x10) & 0x0003);
    }

    // Validated. Snapshot so a surprise throw during commit rolls back.
    std::vector<Byte> old_dyn(dyn_len);
    for (Address a = 0; a < dyn_len; ++a) {
      old_dyn[a] = mem_.read8(a);
    }
    const std::vector<CallFrame> old_frames = stack_.frames();
    const std::vector<Word> old_eval = stack_.eval_stack();
    const StoryHeader old_header = header_;
    const auto old_stream3 = stream3_;
    const Address old_pc = pc_;
    const RunState old_state = state_;
    const bool old_pending = pending_sread_;
    const Word old_pending_text = pending_text_;
    const Word old_pending_parse = pending_parse_;
    const bool old_stream1 = stream1_;
    const bool old_stream4 = stream4_;

    auto rollback = [&]() {
      for (Address a = 0; a < dyn_len; ++a) {
        mem_.write8(a, old_dyn[a]);
      }
      stack_.load_state(old_frames, old_eval);
      header_ = old_header;
      objects_.reset(&mem_, &header_);
      stream3_ = old_stream3;
      pc_ = old_pc;
      state_ = old_state;
      pending_sread_ = old_pending;
      pending_text_ = old_pending_text;
      pending_parse_ = old_pending_parse;
      stream1_ = old_stream1;
      stream4_ = old_stream4;
    };

    try {
      for (Address a = 0; a < dyn_len; ++a) {
        mem_.write8(a, dyn[a]);
      }
      if (mem_.size() >= 0x12) {
        Word f = mem_.read16(0x10);
        f = static_cast<Word>((f & ~static_cast<Word>(0x0003)) | preserve);
        mem_.write16(0x10, f);
      }
      stack_.load_state(std::move(frames), std::move(eval));
      apply_rst_header_fields();
      header_ = parse_header(mem_);
      objects_.reset(&mem_, &header_);
      pending_sread_ = false;
      stream3_.clear();
      state_ = RunState::Running;

      if (ver <= 3) {
        apply_branch_bytes(resume, true);
      } else {
        const Byte store_var = mem_.read8(resume);
        pc_ = resume + 1;
        do_store(store_var, 2);
      }
    } catch (const std::exception& ex) {
      rollback();
      restore_soft_fail(insn, std::string("restore: ") + ex.what());
    } catch (...) {
      rollback();
      restore_soft_fail(insn, "restore: failed");
    }
  } catch (const std::exception& ex) {
    restore_soft_fail(insn, std::string("restore: ") + ex.what());
  } catch (...) {
    restore_soft_fail(insn, "restore: failed");
  }
}

}  // namespace quendor
