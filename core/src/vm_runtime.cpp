#include "quendor/vm.hpp"
#include "quendor/dictionary.hpp"
#include "quendor/quetzal.hpp"
#include "quendor/status.hpp"
#include "quendor/story_package.hpp"
#include "quendor/text.hpp"
#include "quendor/unicode.hpp"
#include "quendor/version.hpp"

#include <algorithm>
#include <cctype>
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

namespace {

bool finish_story_load(Vm& vm, Memory& mem, std::vector<Byte>& story_image, StoryHeader& header,
                       bool& has_blorb, BlorbFile& blorb, std::vector<Byte>& blorb_image,
                       ObjectTable& objects, std::string& last_error, const StoryPackage& pkg,
                       std::string* error_out) {
  if (!pkg.ok) {
    story_image.clear();
    has_blorb = false;
    blorb = BlorbFile{};
    blorb_image.clear();
    last_error = pkg.error;
    if (error_out) {
      *error_out = pkg.error;
    }
    return false;
  }
  const LoadResult r = load_story_bytes(mem, pkg.story);
  if (!r.ok) {
    story_image.clear();
    mem.clear();
    has_blorb = false;
    blorb = BlorbFile{};
    blorb_image.clear();
    last_error = r.error;
    if (error_out) {
      *error_out = r.error;
    }
    return false;
  }
  if (!story_version_accepted(static_cast<int>(r.header.version))) {
    story_image.clear();
    mem.clear();
    has_blorb = false;
    blorb = BlorbFile{};
    blorb_image.clear();
    last_error = "story version not supported";
    if (error_out) {
      *error_out = last_error;
    }
    return false;
  }
  header = r.header;
  story_image.assign(mem.data(), mem.data() + mem.size());
  has_blorb = pkg.has_blorb;
  blorb = pkg.blorb;
  blorb_image = pkg.blorb_bytes;
  objects.reset(&mem, &header);
  vm.reset();
  return true;
}

}  // namespace

bool Vm::load(std::vector<Byte> story_bytes, std::string* error_out) {
  clear_score_cache();
  const StoryPackage pkg = unpack_story_bytes(std::move(story_bytes));
  return finish_story_load(*this, mem_, story_image_, header_, has_blorb_, blorb_, blorb_image_,
                           objects_, last_error_, pkg, error_out);
}

bool Vm::load_with_blorb(std::vector<Byte> story_bytes, std::vector<Byte> blorb_bytes,
                         std::string* error_out) {
  clear_score_cache();
  const StoryPackage pkg = attach_companion_blorb(std::move(story_bytes), std::move(blorb_bytes));
  return finish_story_load(*this, mem_, story_image_, header_, has_blorb_, blorb_, blorb_image_,
                           objects_, last_error_, pkg, error_out);
}

bool Vm::load_file(const std::string& path, std::string* error_out) {
  clear_score_cache();
  const StoryPackage pkg = load_story_package_file(path);
  return finish_story_load(*this, mem_, story_image_, header_, has_blorb_, blorb_, blorb_image_,
                           objects_, last_error_, pkg, error_out);
}

void Vm::apply_rst_header_fields() {
  // Claim 1.0 on V5 (Unicode opcodes are present). 1.1 stays unclaimed:
  // set_true_colour and buffer_screen are accepted and ignored.
  if (mem_.size() >= 0x34) {
    const int ver = mem_.read8(0x00);
    if (ver >= 5) {
      mem_.write8(0x32, 1);
      mem_.write8(0x33, 0);
    } else {
      mem_.write8(0x32, 0);
      mem_.write8(0x33, 0);
    }
  }
  apply_display_caps();
  apply_v4_header();
}

void Vm::set_v4_header(V4Header header) {
  v4_header_ = header;
  apply_v4_header();
  note_screen_size();
}

void Vm::apply_v4_header() {
  if (mem_.size() < 0x22) {
    return;
  }
  const int ver = mem_.read8(0x00);
  if (ver < 4) {
    return;
  }
  mem_.write8(0x1E, v4_header_.interpreter_number);
  mem_.write8(0x1F, v4_header_.interpreter_version);
  mem_.write8(0x20, v4_header_.screen_height_lines);
  mem_.write8(0x21, v4_header_.screen_width_chars);
  // Flags 1 in V4+ is entirely interpreter capabilities (spec §7.2.2).
  // Pictures (bit 1), sound (bit 5), and bit 6 stay clear. Colour is V5-only.
  Byte flags = 0;
  if (v4_header_.bold) {
    flags = static_cast<Byte>(flags | 0x04);
  }
  if (v4_header_.italic) {
    flags = static_cast<Byte>(flags | 0x08);
  }
  if (v4_header_.fixed_pitch) {
    flags = static_cast<Byte>(flags | 0x10);
  }
  if (v4_header_.timed_input) {
    flags = static_cast<Byte>(flags | 0x80);
  }
  if (ver >= 5 && v4_header_.colours) {
    flags = static_cast<Byte>(flags | 0x01);
  }
  // Pictures (bit 1) and sound (bit 5) stay clear. Bit 5 is a Version 6 flag.
  mem_.write8(0x01, flags);

  if (ver < 5 || mem_.size() < 0x2E) {
    return;
  }
  const int rows = v4_header_.screen_height_lines == 0 ? 24 : v4_header_.screen_height_lines;
  const int cols = v4_header_.screen_width_chars == 0 ? 80 : v4_header_.screen_width_chars;
  // One unit is one character. The font of '0' is a single cell.
  mem_.write16(0x22, static_cast<Word>(cols));
  mem_.write16(0x24, static_cast<Word>(rows));
  mem_.write8(0x26, 1);
  mem_.write8(0x27, 1);
  // $2C background, $2D foreground (Standards §11 / spec §7.2).
  mem_.write8(0x2C, v4_header_.default_background);
  mem_.write8(0x2D, v4_header_.default_foreground);

  Word f2 = mem_.read16(0x10);
  // Pictures, mouse, and menus are not provided. Sound stays requested only
  // when a Blorb with sounds is loaded and the host can play them.
  f2 = static_cast<Word>(f2 & ~static_cast<Word>(0x0128));
  if (!sound_resources_ready()) {
    f2 = static_cast<Word>(f2 & ~static_cast<Word>(0x0080));
  }
  if (!v4_header_.undo) {
    f2 = static_cast<Word>(f2 & ~static_cast<Word>(0x0010));
  }
  if (!v4_header_.colours) {
    f2 = static_cast<Word>(f2 & ~static_cast<Word>(0x0040));
  }
  mem_.write16(0x10, f2);
}

bool Vm::fixed_pitch() const {
  if (mem_.size() < 0x12) {
    return false;
  }
  return (mem_.read16(0x10) & 0x0002) != 0;
}

void Vm::set_display_caps(DisplayCaps caps) {
  caps_ = caps;
  caps_set_ = true;
  apply_display_caps();
}

void Vm::apply_display_caps() {
  if (!caps_set_ || mem_.size() < 2) {
    return;
  }
  const int ver = mem_.read8(0x00);
  if (ver < 1 || ver > 3) {
    return;
  }
  // Flags 1 bits 4, 5, and 6 are interpreter capabilities. Bit 1 (score/time)
  // and the other story bits stay as the game left them.
  Byte flags = mem_.read8(0x01);
  flags = caps_.status_line ? static_cast<Byte>(flags & ~0x10) : static_cast<Byte>(flags | 0x10);
  flags = caps_.screen_split ? static_cast<Byte>(flags | 0x20) : static_cast<Byte>(flags & ~0x20);
  flags = caps_.variable_pitch ? static_cast<Byte>(flags | 0x40) : static_cast<Byte>(flags & ~0x40);
  mem_.write8(0x01, flags);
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
  pending_store_ = false;
  pending_store_var_ = 0;
  clear_undo();
  interrupts_.clear();
  stop_all_sounds();
  apply_rst_header_fields();
  reset_screen();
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

bool Vm::provide_input(const std::string& line) { return provide_input_terminated(line, 13); }

bool Vm::provide_input_terminated(const std::string& line, Word terminator) {
  if (!pending_sread_) {
    return false;
  }
  // A host may deliver the line later. Accept only newline or a code from
  // the story's terminating-characters table (Standards §15 read).
  Word term = terminator;
  if (term == 10) {
    term = kZsciiNewline;
  }
  if (!is_input_terminator(mem_, term)) {
    return false;
  }
  complete_line(pending_text_, pending_parse_, line, term);
  pending_sread_ = false;
  if (state_ == RunState::NeedInput) {
    state_ = RunState::Running;
  }
  return true;
}

void Vm::fail(const std::string& msg) {
  if (probe_active_) {
    end_probe();
    state_ = RunState::StoppedError;
    last_error_ = msg;
    return;
  }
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
  if (!interrupts_.empty() && interrupts_.back().active &&
      stack_.frame_count() == interrupts_.back().depth) {
    stack_.pop_frame();
    interrupts_.back().result = value;
    interrupts_.back().active = false;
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
  if (probe_active_ && stream3_.empty()) {
    // Screen and transcript stay quiet. Stream 3 still writes memory, which
    // the snapshot restore throws away.
    if (stream1_) {
      if (z == 13) {
        probe_capture_.push_back('\n');
      } else if (z >= 32 && z < 127) {
        probe_capture_.push_back(static_cast<char>(z));
      }
    }
    return;
  }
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
    if (static_cast<int>(header_.version) >= 4 && screen_.window == 1) {
      host_.screen_set_cursor(screen_.cursor_row, screen_.cursor_col);
    }
    host_.print_char(z);
    if (static_cast<int>(header_.version) >= 4) {
      advance_cursor(z);
    }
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
  if (probe_active_) {
    return;
  }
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
    right = format_time_status(buf);
  } else {
    const int score = static_cast<int>(static_cast<std::int16_t>(g1));
    const unsigned moves = static_cast<unsigned>(g2);
    std::optional<int> max_score;
    if (score_cached_ && score_known_ && score_cache_matches()) {
      max_score = score_max_;
    }
    right = format_score_moves(score, moves, max_score);
  }
  host_.draw_status(left, right);
}

void Vm::echo_player_input(const std::string& line, bool newline) {
  if (probe_active_) {
    return;
  }
  // Host echoes typed characters to the screen (stream 1) while reading.
  // VM records transcript (stream 2) and command script (stream 4).
  if (stream2_on()) {
    for (unsigned char c : line) {
      host_.transcript_char(c);
    }
    if (newline) {
      host_.transcript_char(13);
    }
  }
  if (stream4_) {
    for (unsigned char c : line) {
      host_.record_input_char(c);
    }
    if (newline) {
      host_.record_input_char(13);
    }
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

Vm::ScoreCacheKey Vm::current_score_key() const {
  ScoreCacheKey key;
  key.release = header_.release;
  key.checksum = header_.checksum;
  std::memcpy(key.serial, header_.serial, 6);
  return key;
}

bool Vm::score_cache_matches() const { return score_cached_ && score_key_ == current_score_key(); }

void Vm::clear_score_cache() {
  score_cached_ = false;
  score_known_ = false;
  score_max_ = 0;
  score_key_ = {};
  score_probe_count_ = 0;
}

void Vm::end_probe() { probe_stop_ = true; }

Vm::VmSnapshot Vm::take_snapshot() const {
  VmSnapshot snap;
  snap.memory.assign(mem_.data(), mem_.data() + mem_.size());
  snap.static_base = mem_.static_base();
  snap.frames = stack_.frames();
  snap.eval = stack_.eval_stack();
  snap.header = header_;
  snap.pc = pc_;
  snap.state = state_;
  snap.last_error = last_error_;
  snap.rng = rng_;
  snap.rng_predictable = rng_predictable_;
  snap.rng_pred_mod = rng_pred_mod_;
  snap.rng_pred_next = rng_pred_next_;
  snap.stream1 = stream1_;
  snap.stream4 = stream4_;
  snap.stream3 = stream3_;
  snap.pending_sread = pending_sread_;
  snap.pending_text = pending_text_;
  snap.pending_parse = pending_parse_;
  snap.pending_store = pending_store_;
  snap.pending_store_var = pending_store_var_;
  snap.screen = screen_;
  return snap;
}

void Vm::restore_snapshot(const VmSnapshot& snap) {
  if (snap.memory.size() == mem_.size()) {
    std::memcpy(mem_.data(), snap.memory.data(), snap.memory.size());
  }
  mem_.set_static_base(snap.static_base);
  header_ = snap.header;
  objects_.reset(&mem_, &header_);
  stack_.load_state(snap.frames, snap.eval);
  pc_ = snap.pc;
  state_ = snap.state;
  last_error_ = snap.last_error;
  rng_ = snap.rng;
  rng_predictable_ = snap.rng_predictable;
  rng_pred_mod_ = snap.rng_pred_mod;
  rng_pred_next_ = snap.rng_pred_next;
  stream1_ = snap.stream1;
  stream4_ = snap.stream4;
  stream3_ = snap.stream3;
  pending_sread_ = snap.pending_sread;
  pending_text_ = snap.pending_text;
  pending_parse_ = snap.pending_parse;
  pending_store_ = snap.pending_store;
  pending_store_var_ = snap.pending_store_var;
  screen_ = snap.screen;
}

void Vm::probe_score_max(Word text_buf, Word parse_buf) {
  if (static_cast<int>(header_.version) != 3 || mem_.size() < 2) {
    return;
  }
  if ((mem_.read8(0x01) & 0x02) != 0) {
    return;  // time game: Flags1 bit 1
  }
  if (score_cache_matches()) {
    return;
  }

  const VmSnapshot snap = take_snapshot();
  probe_capture_.clear();
  probe_stop_ = false;
  probe_active_ = true;
  ++score_probe_count_;

  try {
    finish_sread(text_buf, parse_buf, "score", true);
    std::uint64_t n = 0;
    constexpr std::uint64_t kBudget = 200000;
    while (state_ == RunState::Running && !probe_stop_ && n < kBudget) {
      try {
        step();
      } catch (const std::exception&) {
        end_probe();
        break;
      }
      ++n;
    }
  } catch (const std::exception&) {
    end_probe();
  } catch (...) {
    end_probe();
  }

  const std::string captured = probe_capture_;
  probe_active_ = false;
  probe_stop_ = false;
  probe_capture_.clear();
  restore_snapshot(snap);

  const auto parsed = parse_possible_score(captured);
  score_key_ = current_score_key();
  score_cached_ = true;
  if (parsed.has_value() && *parsed > 0) {
    score_known_ = true;
    score_max_ = *parsed;
  } else {
    score_known_ = false;
    score_max_ = 0;
  }
}

std::string Vm::rng_fingerprint() const {
  auto copy = rng_;
  std::string out = rng_predictable_ ? "P" : "R";
  out += std::to_string(rng_pred_mod_);
  out += '/';
  out += std::to_string(rng_pred_next_);
  out += ':';
  for (int i = 0; i < 4; ++i) {
    out += std::to_string(copy());
    out += ',';
  }
  return out;
}

void Vm::do_sread(const Instruction& insn, const Word* ops, int nops) {
  const Word text_buf = (nops > 0) ? ops[0] : 0;
  const Word parse_buf = (nops > 1) ? ops[1] : 0;
  const Word time = (nops > 2) ? ops[2] : 0;
  const Word routine = (nops > 3) ? ops[3] : 0;
  if (probe_active_) {
    end_probe();
    return;
  }
  probe_score_max(text_buf, parse_buf);
  const int ver = static_cast<int>(header_.version);
  if (ver <= 3) {
    update_status_line();
  }
  pending_store_ = ver >= 5 && insn.has_store;
  pending_store_var_ = insn.store_var;

  std::vector<std::uint16_t> terms;
  std::string prefill;
  if (ver >= 5) {
    prefill = read_text_buffer_chars(text_buf);
    host_.begin_line(prefill);
    for (const Byte code : terminating_characters(mem_)) {
      terms.push_back(code);
    }
  }

  const bool timed = ver >= 4 && time != 0 && routine != 0;
  auto ask_later = [&]() {
    pending_sread_ = true;
    pending_text_ = text_buf;
    pending_parse_ = parse_buf;
    state_ = RunState::NeedInput;
  };

  if (ver <= 4) {
    if (!timed) {
      std::string line;
      if (!host_.read_line(line)) {
        ask_later();
        return;
      }
      complete_line(text_buf, parse_buf, line, 13);
      return;
    }
    std::string line;
    for (;;) {
      const int rc = host_.read_line_timed(line, static_cast<int>(time));
      if (rc < 0) {
        Word result = 0;
        if (!call_interrupt(routine, result)) {
          return;
        }
        if (result != 0) {
          complete_line(text_buf, parse_buf, "", 13);
          return;
        }
        host_.redraw_input(line);
        continue;
      }
      if (rc == 0) {
        ask_later();
        return;
      }
      complete_line(text_buf, parse_buf, line, 13);
      return;
    }
  }

  std::string line;
  std::uint16_t terminator = 13;
  for (;;) {
    const int rc = host_.read_line_terminated(line, terminator, timed ? static_cast<int>(time) : 0, terms);
    if (rc < 0) {
      Word result = 0;
      if (!call_interrupt(routine, result)) {
        return;
      }
      if (result != 0) {
        complete_line(text_buf, parse_buf, "", 0);
        return;
      }
      host_.redraw_input(line);
      continue;
    }
    if (rc == 0) {
      // EOF or a host that will answer later. Do not call the host again here.
      ask_later();
      return;
    }
    if (terminator == 10) {
      terminator = 13;
    }
    complete_line(text_buf, parse_buf, line, terminator);
    return;
  }
}

void Vm::complete_line(Word text_buf, Word parse_buf, const std::string& line, Word terminator) {
  const bool newline = terminator == 13 || terminator == 10;
  finish_sread(text_buf, parse_buf, line, newline);
  if (pending_store_) {
    Word stored = terminator;
    if (stored == 10) {
      stored = 13;
    }
    do_store(pending_store_var_, stored);
    pending_store_ = false;
  }
}

void Vm::finish_sread(Word text_buf, Word parse_buf, const std::string& raw_line, bool newline) {
  const int ver = static_cast<int>(header_.version);
  std::string line = to_lower_zscii(raw_line);

  echo_player_input(line, newline);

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
  std::random_device rd;
  rng_.seed(rd());
}

void Vm::enter_predictable(std::uint32_t mag) {
  rng_predictable_ = true;
  rng_pred_mod_ = mag;
  rng_pred_next_ = 1;
  rng_.seed(mag);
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
  enter_predictable(mag);
}

Word Vm::random_uniform(Word range) {
  // Own rejection sampling, not std::uniform_int_distribution: the Standard
  // library mapping is not required to be identical across platforms.
  // Discard values in the leftover tail so each residue 0..range-1 is equal.
  const std::uint32_t r = range;
  const std::uint64_t bound = (0x100000000ull / r) * static_cast<std::uint64_t>(r);
  std::uint32_t x = 0;
  do {
    x = rng_();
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
    enter_predictable(mag);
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
  if (probe_active_) {
    end_probe();
    return;
  }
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
  if (probe_active_) {
    end_probe();
    return;
  }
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
    const ScreenState old_screen = screen_;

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
      screen_ = old_screen;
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
      // The save has no screen. Collapse to the lower window (V3 rule in
      // spec §10.3; V4 has no saved grid either).
      reset_screen();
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
      // A restore that ran inside a timed-input routine must not leave that
      // interrupt active. The next ordinary return would otherwise be stolen
      // and the PC pulled back to the old read.
      interrupts_.clear();
      clear_undo();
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

void Vm::note_screen_size() {
  if (mem_.size() < 1 || mem_.read8(0x00) < 4) {
    return;
  }
  const int rows = v4_header_.screen_height_lines == 0 ? 24 : v4_header_.screen_height_lines;
  const int cols = v4_header_.screen_width_chars == 0 ? 80 : v4_header_.screen_width_chars;
  if (screen_.window == 0 && screen_.cursor_row == screen_.rows) {
    screen_.cursor_row = rows;
  }
  if (screen_.lower_cursor_row == screen_.rows) {
    screen_.lower_cursor_row = rows;
  }
  screen_.rows = rows;
  screen_.cols = cols;
}

void Vm::reset_screen() {
  const int ver = (mem_.size() < 1) ? 0 : mem_.read8(0x00);
  screen_.rows = 24;
  screen_.cols = 80;
  if (ver >= 4) {
    if (v4_header_.screen_height_lines != 0) {
      screen_.rows = v4_header_.screen_height_lines;
    }
    if (v4_header_.screen_width_chars != 0) {
      screen_.cols = v4_header_.screen_width_chars;
    }
  }
  screen_.upper_lines = 0;
  screen_.window = 0;
  screen_.cursor_row = screen_.rows;
  screen_.cursor_col = 1;
  screen_.style = 0;
  screen_.buffer_mode = true;
  screen_.colour_fg = 1;
  screen_.colour_bg = 1;
  screen_.font = 1;
  screen_.upper_colour_fg = 1;
  screen_.upper_colour_bg = 1;
  screen_.upper_font = 1;
  screen_.lower_cursor_row = screen_.cursor_row;
  screen_.lower_cursor_col = 1;
  if (ver >= 4) {
    host_.screen_erase_window(-1);
    host_.screen_split(0);
    host_.screen_set_window(0);
    host_.screen_set_cursor(screen_.cursor_row, screen_.cursor_col);
    host_.screen_set_style(0);
    host_.screen_set_buffer_mode(true);
  }
  if (ver >= 5) {
    apply_window_colour();
    host_.screen_set_font(1);
  }
}

void Vm::sync_screen_to_host() {
  if (mem_.size() < 1 || mem_.read8(0x00) < 4) {
    return;
  }
  host_.screen_split(screen_.upper_lines);
  host_.screen_set_window(screen_.window);
  host_.screen_set_cursor(screen_.cursor_row, screen_.cursor_col);
  host_.screen_set_style(applied_style());
  host_.screen_set_buffer_mode(screen_.buffer_mode);
  if (mem_.read8(0x00) >= 5) {
    apply_window_colour();
    const int font = screen_.window == 1 ? screen_.upper_font : screen_.font;
    host_.screen_set_font(font);
  }
}

int Vm::applied_style() const {
  if (screen_.window == 1) {
    return screen_.style | 8;
  }
  return screen_.style;
}

void Vm::advance_cursor(Word zscii) {
  if (zscii == 0) {
    return;
  }
  const int width = screen_.cols > 0 ? screen_.cols : 80;
  if (screen_.window == 1) {
    if (zscii == 13) {
      screen_.cursor_col = 1;
      if (screen_.upper_lines > 0 && screen_.cursor_row < screen_.upper_lines) {
        ++screen_.cursor_row;
      }
      return;
    }
    ++screen_.cursor_col;
    if (screen_.cursor_col > width) {
      screen_.cursor_col = 1;
      if (screen_.upper_lines > 0 && screen_.cursor_row < screen_.upper_lines) {
        ++screen_.cursor_row;
      }
    }
    return;
  }
  if (zscii == 13) {
    screen_.cursor_col = 1;
    if (static_cast<int>(header_.version) >= 5 && screen_.rows != 255 &&
        screen_.cursor_row < screen_.rows) {
      ++screen_.cursor_row;
    }
    if (static_cast<int>(header_.version) >= 5) {
      screen_.lower_cursor_row = screen_.cursor_row;
      screen_.lower_cursor_col = screen_.cursor_col;
    }
    return;
  }
  if (screen_.cursor_col < width) {
    ++screen_.cursor_col;
  }
  if (static_cast<int>(header_.version) >= 5) {
    screen_.lower_cursor_row = screen_.cursor_row;
    screen_.lower_cursor_col = screen_.cursor_col;
  }
}

bool Vm::call_interrupt(Word packed, Word& result) {
  result = 0;
  if (packed == 0 || state_ != RunState::Running) {
    return state_ == RunState::Running;
  }
  const Address saved_pc = pc_;
  const std::size_t mark = interrupts_.size();
  InterruptFrame frame;
  frame.depth = stack_.frame_count() + 1;
  frame.active = true;
  interrupts_.push_back(frame);
  do_call(packed, nullptr, 0, true, 0);
  while (interrupts_.size() > mark && interrupts_.back().active && state_ == RunState::Running) {
    try {
      step();
    } catch (const std::exception& ex) {
      fail(ex.what());
      break;
    }
  }
  if (interrupts_.size() <= mark) {
    return false;
  }
  result = interrupts_.back().result;
  interrupts_.pop_back();
  if (state_ != RunState::Running) {
    return false;
  }
  pc_ = saved_pc;
  return true;
}

void Vm::do_read_char(const Instruction& insn, const Word* ops, int nops) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (nops > 0 && ops[0] != 1) {
    host_.diagnostic("read_char: first operand is not 1");
  }
  const Word time = (nops > 1) ? ops[1] : 0;
  const Word routine = (nops > 2) ? ops[2] : 0;
  const bool timed = time != 0 && routine != 0;
  auto store_key = [&](Word key) {
    if (insn.has_store) {
      do_store(insn.store_var, key);
    }
  };
  for (;;) {
    std::uint16_t key = 0;
    const int rc = host_.read_key(key, timed ? static_cast<int>(time) : 0);
    if (rc < 0) {
      Word result = 0;
      if (!call_interrupt(routine, result)) {
        return;
      }
      if (result != 0) {
        store_key(0);
        return;
      }
      host_.redraw_input("");
      continue;
    }
    if (rc == 0) {
      // EOF, not a key and not a timeout. Storing 0 would let a key-wait
      // loop spin. Stop the machine instead.
      state_ = RunState::StoppedQuit;
      return;
    }
    if (stream4_) {
      host_.record_input_char(key);
    }
    store_key(key);
    return;
  }
}

void Vm::do_scan_table(const Instruction& insn, const Word* ops, int nops) {
  const Word needle = (nops > 0) ? ops[0] : 0;
  const Word table = (nops > 1) ? ops[1] : 0;
  const Word len = (nops > 2) ? ops[2] : 0;
  const Word form = (nops > 3) ? ops[3] : static_cast<Word>(0x82);
  const bool words = (form & 0x80) != 0;
  int field = static_cast<int>(form & 0x7F);
  if (field == 0) {
    field = words ? 2 : 1;
  }
  Address found = 0;
  for (Word i = 0; i < len; ++i) {
    const Address addr = static_cast<Address>(table) +
                         static_cast<Address>(i) * static_cast<Address>(field);
    if (words) {
      if (addr + 1 >= mem_.size()) {
        break;
      }
      if (mem_.read16(addr) == needle) {
        found = addr;
        break;
      }
    } else {
      if (addr >= mem_.size()) {
        break;
      }
      if (mem_.read8(addr) == static_cast<Byte>(needle & 0xFF)) {
        found = addr;
        break;
      }
    }
  }
  if (insn.has_store) {
    do_store(insn.store_var, static_cast<Word>(found & 0xFFFF));
  }
  do_branch(insn, found != 0);
}

void Vm::do_split_window(Word lines) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (static_cast<int>(header_.version) < 4) {
    return;
  }
  int n = static_cast<int>(lines);
  if (n < 0) {
    n = 0;
  }
  const int limit = (screen_.rows <= 0 || screen_.rows == 255) ? 255 : screen_.rows;
  if (n > limit) {
    n = limit;
  }
  screen_.upper_lines = n;
  if (screen_.window == 1 && n > 0 && screen_.cursor_row > n) {
    screen_.cursor_row = n;
    host_.screen_set_cursor(screen_.cursor_row, screen_.cursor_col);
  }
  host_.screen_split(n);
}

void Vm::do_set_window(Word window) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (static_cast<int>(header_.version) < 4) {
    return;
  }
  if (window > 1) {
    host_.diagnostic("set_window: window out of range");
    return;
  }
  const int ver = static_cast<int>(header_.version);
  if (ver >= 5 && screen_.window == 0 && window == 1) {
    screen_.lower_cursor_row = screen_.cursor_row;
    screen_.lower_cursor_col = screen_.cursor_col;
  }
  screen_.window = static_cast<int>(window);
  if (window == 0) {
    if (ver >= 5) {
      screen_.cursor_row = screen_.lower_cursor_row < 1 ? 1 : screen_.lower_cursor_row;
      screen_.cursor_col = screen_.lower_cursor_col < 1 ? 1 : screen_.lower_cursor_col;
    } else {
      screen_.cursor_row = screen_.rows == 0 ? 1 : screen_.rows;
      screen_.cursor_col = 1;
    }
  } else {
    screen_.cursor_row = 1;
    screen_.cursor_col = 1;
  }
  host_.screen_set_window(screen_.window);
  host_.screen_set_cursor(screen_.cursor_row, screen_.cursor_col);
  host_.screen_set_style(applied_style());
  if (ver >= 5) {
    apply_window_colour();
    host_.screen_set_font(window == 1 ? screen_.upper_font : screen_.font);
  }
}

void Vm::do_erase_window(std::int16_t window) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (static_cast<int>(header_.version) < 4) {
    return;
  }
  if (window == -1) {
    const int ver = static_cast<int>(header_.version);
    screen_.upper_lines = 0;
    screen_.window = 0;
    if (ver >= 5) {
      screen_.cursor_row = 1;
    } else {
      screen_.cursor_row = screen_.rows == 0 ? 1 : screen_.rows;
    }
    screen_.cursor_col = 1;
    screen_.lower_cursor_row = screen_.cursor_row;
    screen_.lower_cursor_col = 1;
    host_.screen_erase_window(-1);
    host_.screen_split(0);
    host_.screen_set_window(0);
    host_.screen_set_cursor(screen_.cursor_row, screen_.cursor_col);
    host_.screen_set_style(applied_style());
    return;
  }
  if (window == -2) {
    host_.screen_erase_window(-2);
    return;
  }
  if (window == 0) {
    host_.screen_erase_window(0);
    if (screen_.window == 0) {
      screen_.cursor_col = 1;
    }
    return;
  }
  if (window == 1) {
    host_.screen_erase_window(1);
    return;
  }
  host_.diagnostic("erase_window: window out of range");
}

void Vm::do_erase_line(Word value) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (static_cast<int>(header_.version) < 4) {
    return;
  }
  if (value != 1) {
    host_.diagnostic("erase_line: only value 1 is legal in V4");
    return;
  }
  host_.screen_erase_line();
}

void Vm::do_set_cursor(Word line, Word column) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (static_cast<int>(header_.version) < 4) {
    return;
  }
  int row = static_cast<int>(line);
  int col = static_cast<int>(column);
  if (row < 1) {
    row = 1;
  }
  if (col < 1) {
    col = 1;
  }
  const int width = screen_.cols > 0 && screen_.cols != 255 ? screen_.cols : 80;
  if (col > width) {
    col = width;
  }
  // Standard §8.7.2.3: set_cursor is legal only in the upper window.
  if (screen_.window != 1 || screen_.upper_lines <= 0) {
    host_.diagnostic("set_cursor outside the upper window");
    return;
  }
  if (row > screen_.upper_lines) {
    row = screen_.upper_lines;
  }
  screen_.cursor_row = row;
  screen_.cursor_col = col;
  host_.screen_set_cursor(row, col);
}

void Vm::do_get_cursor(Word array) {
  const Address base = array;
  mem_.write16_game(base, static_cast<Word>(screen_.cursor_row));
  mem_.write16_game(base + 2, static_cast<Word>(screen_.cursor_col));
}

void Vm::do_set_text_style(Word style) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (static_cast<int>(header_.version) < 4) {
    return;
  }
  // Nonzero styles combine. Zero returns to roman.
  if (style == 0) {
    screen_.style = 0;
  } else {
    screen_.style |= static_cast<int>(style);
  }
  host_.screen_set_style(applied_style());
}

void Vm::do_buffer_mode(Word flag) {
  if (probe_active_) {
    end_probe();
    return;
  }
  if (static_cast<int>(header_.version) < 4) {
    return;
  }
  screen_.buffer_mode = flag != 0;
  host_.screen_set_buffer_mode(screen_.buffer_mode);
}

void Vm::clear_undo() {
  undo_valid_ = false;
  undo_ = {};
}

int Vm::resolved_colour(int colour, bool foreground) const {
  if (colour == 1) {
    if (mem_.size() < 0x2E) {
      return foreground ? 9 : 2;
    }
    return foreground ? mem_.read8(0x2D) : mem_.read8(0x2C);
  }
  return colour;
}

void Vm::apply_window_colour() {
  const bool upper = screen_.window == 1;
  const int fg = upper ? screen_.upper_colour_fg : screen_.colour_fg;
  const int bg = upper ? screen_.upper_colour_bg : screen_.colour_bg;
  host_.screen_set_colour(resolved_colour(fg, true), resolved_colour(bg, false));
}

void Vm::place_cursor(int row, int column) {
  if (row < 1) {
    row = 1;
  }
  if (column < 1) {
    column = 1;
  }
  const int limit = (screen_.rows > 0 && screen_.rows != 255) ? screen_.rows : 255;
  if (row > limit) {
    row = limit;
  }
  screen_.cursor_row = row;
  screen_.cursor_col = column;
  if (screen_.window == 0) {
    screen_.lower_cursor_row = row;
    screen_.lower_cursor_col = column;
  }
  host_.screen_set_cursor(row, column);
}

void Vm::do_set_colour(Word foreground, Word background) {
  if (static_cast<int>(header_.version) < 5) {
    return;
  }
  auto accept = [](Word colour) -> int {
    const auto signed_colour = static_cast<std::int16_t>(colour);
    if (signed_colour == 0) {
      return 0;
    }
    if (signed_colour < 0 || signed_colour == 1) {
      return 1;
    }
    if (signed_colour >= 2 && signed_colour <= 15) {
      return signed_colour;
    }
    return 0;
  };
  const int fg = accept(foreground);
  const int bg = accept(background);
  // Standards §8.3: Version 5 has one current colour pair. Each window keeps
  // its own pair only in Version 6, which this build does not run.
  if (fg != 0) {
    screen_.colour_fg = fg;
    screen_.upper_colour_fg = fg;
  }
  if (bg != 0) {
    screen_.colour_bg = bg;
    screen_.upper_colour_bg = bg;
  }
  apply_window_colour();
}

void Vm::do_set_font(const Instruction& insn, Word font) {
  auto store = [&](Word value) {
    if (insn.has_store) {
      do_store(insn.store_var, value);
    }
  };
  const bool upper = screen_.window == 1;
  const int previous = upper ? screen_.upper_font : screen_.font;
  if (font == 0) {
    store(static_cast<Word>(previous));
    return;
  }
  if (font != 1 && font != 3 && font != 4) {
    store(0);
    return;
  }
  if (upper) {
    screen_.upper_font = static_cast<int>(font);
  } else {
    screen_.font = static_cast<int>(font);
  }
  host_.screen_set_font(static_cast<int>(font));
  store(static_cast<Word>(previous));
}

void Vm::do_copy_table(Word first, Word second, Word size_word) {
  const auto signed_size = static_cast<std::int16_t>(size_word);
  int length = 0;
  bool forward_only = false;
  if (signed_size < 0) {
    forward_only = true;
    length = (size_word == 0x8000) ? 32768 : -static_cast<int>(signed_size);
  } else {
    length = static_cast<int>(signed_size);
  }
  if (second == 0) {
    for (int i = 0; i < length; ++i) {
      mem_.write8_game(static_cast<Address>(first) + static_cast<Address>(i), 0);
    }
    return;
  }
  if (length == 0) {
    return;
  }
  const Address src = first;
  const Address dst = second;
  const bool backward = !forward_only && dst > src && dst < src + static_cast<Address>(length);
  if (backward) {
    for (int i = length - 1; i >= 0; --i) {
      const auto off = static_cast<Address>(i);
      mem_.write8_game(dst + off, mem_.read8(src + off));
    }
    return;
  }
  for (int i = 0; i < length; ++i) {
    const auto off = static_cast<Address>(i);
    mem_.write8_game(dst + off, mem_.read8(src + off));
  }
}

void Vm::do_print_table(Word text, Word width, Word height, Word skip) {
  if (width == 0 || height == 0) {
    return;
  }
  const int start_col = screen_.cursor_col;
  Address addr = text;
  for (Word row = 0; row < height; ++row) {
    if (row > 0) {
      place_cursor(screen_.cursor_row + 1, start_col);
    }
    for (Word col = 0; col < width; ++col) {
      if (addr >= mem_.size()) {
        return;
      }
      print_zscii(mem_.read8(addr));
      ++addr;
    }
    addr += skip;
  }
}

void Vm::do_encode_text(Word text, Word length, Word from, Word coded) {
  std::string slice;
  slice.reserve(length);
  for (Word i = 0; i < length; ++i) {
    const Address addr = static_cast<Address>(text) + from + i;
    if (addr >= mem_.size()) {
      break;
    }
    slice.push_back(static_cast<char>(mem_.read8(addr)));
  }
  int words = 0;
  const auto encoded = encode_dictionary_word(mem_, header_, slice, &words);
  for (int i = 0; i < words; ++i) {
    mem_.write16_game(static_cast<Address>(coded) + static_cast<Address>(i) * 2, encoded[static_cast<std::size_t>(i)]);
  }
}

void Vm::do_throw(Word value, Word cookie) {
  if (cookie == 0 || static_cast<std::size_t>(cookie) > stack_.frame_count()) {
    fail("throw to an invalid stack frame");
    return;
  }
  while (stack_.frame_count() > cookie) {
    stack_.pop_frame();
  }
  while (!interrupts_.empty() && interrupts_.back().depth > cookie) {
    interrupts_.pop_back();
  }
  do_return(value);
}

void Vm::do_check_arg_count(const Instruction& insn, Word argument) {
  Byte supplied = 0;
  if (stack_.has_frame()) {
    supplied = stack_.current().arg_count;
  }
  do_branch(insn, argument >= 1 && supplied >= argument);
}

void Vm::do_print_unicode(Word code) {
  const Word zscii = zscii_for_unicode(mem_, header_, code);
  if (zscii != 0) {
    print_zscii(zscii);
    return;
  }
  const bool control = code < 32 || (code >= 0x7F && code < 0xA0);
  if (control || !stream3_.empty() || probe_active_) {
    print_zscii(static_cast<Word>('?'));
    return;
  }
  if (stream1_) {
    if (static_cast<int>(header_.version) >= 4 && screen_.window == 1) {
      host_.screen_set_cursor(screen_.cursor_row, screen_.cursor_col);
    }
    host_.print_unicode(code);
    advance_cursor(static_cast<Word>(' '));
  }
  if (stream2_on()) {
    host_.transcript_char(static_cast<Word>('?'));
  }
}

void Vm::do_save_undo(const Instruction& insn) {
  if (!insn.has_store) {
    fail("save_undo without store");
    return;
  }
  if (!v4_header_.undo) {
    do_store(insn.store_var, static_cast<Word>(-1));
    return;
  }
  if (!interrupts_.empty()) {
    host_.diagnostic("save_undo during a timed input routine");
  }
  try {
    UndoSlot slot;
    const Address dyn = header_.static_memory;
    const Address n = std::min<Address>(dyn, static_cast<Address>(mem_.size()));
    slot.dynamic.assign(mem_.data(), mem_.data() + n);
    slot.frames = stack_.frames();
    slot.eval = stack_.eval_stack();
    slot.pc = pc_;
    slot.store_var = insn.store_var;
    undo_ = std::move(slot);
    undo_valid_ = true;
  } catch (const std::exception&) {
    clear_undo();
    do_store(insn.store_var, 0);
    return;
  }
  do_store(insn.store_var, 1);
}

void Vm::do_restore_undo(const Instruction& insn) {
  if (!undo_valid_) {
    if (insn.has_store) {
      do_store(insn.store_var, 0);
    }
    return;
  }
  const UndoSlot slot = undo_;
  clear_undo();
  Word preserve = 0;
  if (mem_.size() >= 0x12) {
    preserve = static_cast<Word>(mem_.read16(0x10) & 0x0003);
  }
  const Address n = std::min<Address>(static_cast<Address>(slot.dynamic.size()),
                                      static_cast<Address>(mem_.size()));
  for (Address a = 0; a < n; ++a) {
    mem_.write8(a, slot.dynamic[a]);
  }
  if (mem_.size() >= 0x12) {
    Word flags = mem_.read16(0x10);
    flags = static_cast<Word>((flags & ~static_cast<Word>(0x0003)) | preserve);
    mem_.write16(0x10, flags);
  }
  stack_.load_state(slot.frames, slot.eval);
  pc_ = slot.pc;
  stream3_.clear();
  pending_sread_ = false;
  pending_store_ = false;
  state_ = RunState::Running;
  last_error_.clear();
  interrupts_.clear();
  header_ = parse_header(mem_);
  objects_.reset(&mem_, &header_);
  apply_rst_header_fields();
  // The screen is still live. Standards §15 restore_undo does not redraw it,
  // unlike Quetzal restore, whose save has no screen.
  do_store(slot.store_var, 2);
}

namespace {

std::string counted_ascii(const Memory& mem, Word addr) {
  if (addr == 0 || addr >= mem.size()) {
    return {};
  }
  const int count = mem.read8(addr);
  std::string name;
  name.reserve(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i) {
    const Address at = static_cast<Address>(addr) + 1u + static_cast<Address>(i);
    if (at >= mem.size()) {
      break;
    }
    const Byte byte = mem.read8(at);
    if (byte >= 32 && byte < 127) {
      name.push_back(static_cast<char>(byte));
    }
  }
  return name;
}

}  // namespace

void Vm::do_save_table(const Instruction& insn, const Word* ops, int nops) {
  if (nops <= 0) {
    do_save(insn);
    return;
  }
  const Word table = ops[0];
  const Word bytes = (nops > 1) ? ops[1] : 0;
  const Word name_addr = (nops > 2) ? ops[2] : 0;
  const bool prompt = (nops > 3) ? ops[3] != 0 : true;
  std::vector<Byte> data;
  data.reserve(bytes);
  for (Word i = 0; i < bytes; ++i) {
    const Address addr = static_cast<Address>(table) + i;
    if (addr >= mem_.size()) {
      break;
    }
    data.push_back(mem_.read8(addr));
  }
  const bool ok = host_.save_auxiliary(data, counted_ascii(mem_, name_addr), prompt);
  if (insn.has_store) {
    do_store(insn.store_var, ok ? 1 : 0);
  }
}

void Vm::do_restore_table(const Instruction& insn, const Word* ops, int nops) {
  if (nops <= 0) {
    do_restore(insn);
    return;
  }
  const Word table = ops[0];
  const Word bytes = (nops > 1) ? ops[1] : 0;
  const Word name_addr = (nops > 2) ? ops[2] : 0;
  const bool prompt = (nops > 3) ? ops[3] != 0 : true;
  std::vector<Byte> data;
  const int loaded =
      host_.restore_auxiliary(data, bytes, counted_ascii(mem_, name_addr), prompt);
  if (loaded < 0) {
    if (insn.has_store) {
      do_store(insn.store_var, 0);
    }
    return;
  }
  const int count = loaded < static_cast<int>(data.size()) ? loaded : static_cast<int>(data.size());
  for (int i = 0; i < count; ++i) {
    mem_.write8_game(static_cast<Address>(table) + static_cast<Address>(i), data[static_cast<std::size_t>(i)]);
  }
  if (insn.has_store) {
    do_store(insn.store_var, static_cast<Word>(count));
  }
}

bool Vm::sound_resources_ready() const {
  return has_blorb_ && !blorb_.sounds.empty() && host_.sound_available();
}

void Vm::stop_all_sounds() {
  HostPort::SoundCommand stop;
  stop.number = 0;
  stop.effect = 3;
  if (sample_.active || music_.active || host_.sound_available()) {
    host_.sound_command(stop);
  }
  sample_ = PlayingSound{};
  music_ = PlayingSound{};
}

void Vm::sound_finished(HostPort::SoundChannel channel) {
  PlayingSound& slot = (channel == HostPort::SoundChannel::Music) ? music_ : sample_;
  if (!slot.active) {
    return;
  }
  const Word routine = slot.routine;
  slot = PlayingSound{};
  if (routine == 0 || probe_active_) {
    return;
  }
  const RunState saved = state_;
  if (saved == RunState::NeedInput) {
    state_ = RunState::Running;
  }
  Word result = 0;
  call_interrupt(routine, result);
  if (state_ == RunState::Running && saved == RunState::NeedInput) {
    state_ = RunState::NeedInput;
  }
}

void Vm::do_sound_effect(const Word* ops, int nops) {
  const int ver = static_cast<int>(header_.version);
  int number = (nops > 0) ? static_cast<int>(ops[0]) : 1;
  int effect = (nops > 1) ? static_cast<int>(ops[1]) : 2;
  Word volume_word = (nops > 2) ? ops[2] : 8;
  const Word routine = (nops > 3) ? ops[3] : 0;

  if (nops == 0) {
    number = 1;
    effect = 2;
  }

  int volume = static_cast<int>(volume_word & 0xFF);
  int repeats = static_cast<int>((volume_word >> 8) & 0xFF);
  if (nops <= 2) {
    volume = (volume == 0) ? 8 : volume;
    repeats = 1;
  }
  if (volume == 0) {
    volume = 8;
  }
  if (repeats == 0) {
    repeats = 1;
  }
  if (ver < 5) {
    repeats = 1;
    if (has_blorb_) {
      for (const auto& loop : blorb_.loops) {
        if (loop.number == static_cast<std::uint32_t>(number) && loop.repeats == 0) {
          repeats = 255;
          break;
        }
      }
    }
  }

  if (number == 1 || number == 2) {
    HostPort::SoundCommand bleep;
    bleep.number = number;
    bleep.effect = 2;
    bleep.format = HostPort::SoundFormat::Bleep;
    bleep.channel = HostPort::SoundChannel::Sample;
    host_.sound_command(bleep);
    return;
  }

  auto channel_of = [&](const BlorbSound* snd) {
    if (snd == nullptr) {
      return HostPort::SoundChannel::Sample;
    }
    switch (snd->kind) {
      case BlorbSoundKind::Ogg:
      case BlorbSoundKind::Mp3:
      case BlorbSoundKind::Mod:
      case BlorbSoundKind::Song:
        return HostPort::SoundChannel::Music;
      case BlorbSoundKind::Aiff:
      case BlorbSoundKind::Unknown:
        return HostPort::SoundChannel::Sample;
    }
    return HostPort::SoundChannel::Sample;
  };
  auto format_of = [&](const BlorbSound* snd) {
    if (snd == nullptr) {
      return HostPort::SoundFormat::Unknown;
    }
    switch (snd->kind) {
      case BlorbSoundKind::Aiff:
        return HostPort::SoundFormat::Aiff;
      case BlorbSoundKind::Ogg:
        return HostPort::SoundFormat::Ogg;
      case BlorbSoundKind::Mp3:
        return HostPort::SoundFormat::Mp3;
      case BlorbSoundKind::Mod:
        return HostPort::SoundFormat::Mod;
      case BlorbSoundKind::Song:
        return HostPort::SoundFormat::Song;
      case BlorbSoundKind::Unknown:
        return HostPort::SoundFormat::Unknown;
    }
    return HostPort::SoundFormat::Unknown;
  };

  if (number == 0 && (effect == 3 || effect == 4)) {
    stop_all_sounds();
    return;
  }

  const BlorbSound* snd = has_blorb_ ? blorb_.sound(static_cast<std::uint32_t>(number)) : nullptr;
  const HostPort::SoundChannel channel = channel_of(snd);
  PlayingSound& slot = (channel == HostPort::SoundChannel::Music) ? music_ : sample_;

  HostPort::SoundCommand cmd;
  cmd.number = number;
  cmd.effect = effect;
  cmd.volume = volume;
  cmd.repeats = repeats;
  cmd.channel = channel;
  cmd.format = format_of(snd);
  if (snd != nullptr) {
    cmd.data = snd->bytes.data();
    cmd.size = snd->bytes.size();
  }

  if (effect == 1) {
    host_.sound_command(cmd);
    return;
  }
  if (effect == 3 || effect == 4) {
    if (slot.active && (number == 0 || slot.number == number)) {
      host_.sound_command(cmd);
      slot = PlayingSound{};
    } else if (snd != nullptr) {
      host_.sound_command(cmd);
    }
    return;
  }

  // Start. A new sound on this channel replaces the current one. The finish
  // routine of the interrupted sound is not called.
  if (slot.active) {
    HostPort::SoundCommand halt;
    halt.number = slot.number;
    halt.effect = 3;
    halt.channel = channel;
    host_.sound_command(halt);
    slot = PlayingSound{};
  }
  host_.sound_command(cmd);
  if (snd != nullptr) {
    slot.number = number;
    slot.routine = routine;
    slot.active = true;
  }
}

}  // namespace quendor
