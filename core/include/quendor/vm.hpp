#pragma once

#include "quendor/blorb.hpp"
#include "quendor/decode.hpp"
#include "quendor/header.hpp"
#include "quendor/host_port.hpp"
#include "quendor/loader.hpp"
#include "quendor/memory.hpp"
#include "quendor/objects.hpp"
#include "quendor/stack.hpp"
#include "quendor/types.hpp"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace quendor {

class Vm {
 public:
  explicit Vm(HostPort& host) : host_(host) {}

  bool load(std::vector<Byte> story_bytes, std::string* error_out = nullptr);
  bool load_file(const std::string& path, std::string* error_out = nullptr);
  /// Load a raw story together with a companion resource Blorb.
  bool load_with_blorb(std::vector<Byte> story_bytes, std::vector<Byte> blorb_bytes,
                       std::string* error_out = nullptr);
  [[nodiscard]] bool has_blorb() const noexcept { return has_blorb_; }
  [[nodiscard]] const BlorbFile& blorb() const noexcept { return blorb_; }

  /// Host reports that a channel finished its requested repeats on its own.
  /// A stop or a replacement does not call this. Version 5+ may then run the
  /// finish routine that `sound_effect` stored for that channel.
  void sound_finished(HostPort::SoundChannel channel);

  /// Soft restart: reload initial dynamic, empty stacks, preserve Flags2 bits 0–1.
  void restart();

  /// Initial boot after load (same as restart without preserving Flags2).
  void reset();

  RunState run(std::uint64_t max_instructions = 0);

  /// Complete a pending `sread` after `NeedInput` (or call directly from tests).
  bool provide_input(const std::string& line);
  /// Same, with the ZSCII code that ended the line. 13 is newline.
  bool provide_input_terminated(const std::string& line, Word terminator);

  [[nodiscard]] RunState state() const noexcept { return state_; }
  [[nodiscard]] Address pc() const noexcept { return pc_; }
  [[nodiscard]] const StoryHeader& header() const noexcept { return header_; }
  [[nodiscard]] Memory& memory() noexcept { return mem_; }
  [[nodiscard]] const Memory& memory() const noexcept { return mem_; }
  [[nodiscard]] Stack& stack() noexcept { return stack_; }
  [[nodiscard]] ObjectTable& objects() noexcept { return objects_; }
  [[nodiscard]] const std::string& last_error() const noexcept { return last_error_; }
  [[nodiscard]] const std::vector<Byte>& original_image() const noexcept { return story_image_; }

  [[nodiscard]] Word read_var(Byte var);
  void write_var(Byte var, Word value);

  /// Force status redraw (also used by show_status / before sread).
  void update_status_line();

  /// Testing hook. `seed == 0` reseeds unpredictably (random mode). Any other
  /// value enters predictable mode with modulus `|seed|` (same as `random -|seed|`).
  void seed_random(int seed);

  /// Copy of the RNG plus predictable-mode counters. Does not change state.
  [[nodiscard]] std::string rng_fingerprint() const;

  /// How many hidden `score` probes have run on this VM.
  [[nodiscard]] int score_probe_count() const noexcept { return score_probe_count_; }

  /// Flags 2 bit 1: the game wants a fixed-pitch font.
  [[nodiscard]] bool fixed_pitch() const;

  /// Interpreter capability bits for Versions 1–3 (Flags 1 bits 4–6).
  /// Applied on reset, restart, and restore. Unset leaves the story byte alone.
  struct DisplayCaps {
    bool status_line = true;
    bool screen_split = false;
    bool variable_pitch = false;
  };
  void set_display_caps(DisplayCaps caps);

  /// Version 4+ interpreter header (Standards §11, Rst). Written on reset,
  /// restart, restore, and when the host updates the geometry or capabilities.
  /// Versions 1–3 leave these bytes alone. Capability bits stay clear until a
  /// host turns a feature on. See docs/decisions/0006-v4-interpreter-header.md.
  struct V4Header {
    Byte interpreter_number = 6;
    Byte interpreter_version = 1;
    /// Screen height in lines. 255 means infinite (no [MORE]).
    Byte screen_height_lines = 24;
    Byte screen_width_chars = 80;
    bool bold = false;
    bool italic = false;
    bool fixed_pitch = false;
    bool timed_input = false;
    /// Flags 1 bit 0. Off until a host can draw colours.
    bool colours = false;
    /// When false, a V5 undo request (Flags 2 bit 4) is cleared.
    bool undo = true;
    /// Header `$2C`. Colour 2 is black.
    Byte default_background = 2;
    /// Header `$2D`. Colour 9 is white.
    Byte default_foreground = 9;
  };
  void set_v4_header(V4Header header);
  [[nodiscard]] const V4Header& v4_header() const noexcept { return v4_header_; }

  /// Logical V4 screen. Hosts render it; `get_cursor` reads it.
  /// Rows/cols of 255 mean an infinite screen (header height 255).
  struct ScreenState {
    int rows = 24;
    int cols = 80;
    int upper_lines = 0;
    int window = 0;
    int cursor_row = 24;
    int cursor_col = 1;
    int style = 0;
    bool buffer_mode = true;
    /// Colour numbers. 1 means the header default. Version 5 keeps one pair,
    /// copied into both windows. Version 6 would keep a pair per window.
    int colour_fg = 1;
    int colour_bg = 1;
    int font = 1;
    int upper_colour_fg = 1;
    int upper_colour_bg = 1;
    int upper_font = 1;
    /// Lower-window cursor, remembered while the upper window is selected.
    int lower_cursor_row = 24;
    int lower_cursor_col = 1;
  };
  [[nodiscard]] const ScreenState& screen() const noexcept { return screen_; }

  /// Host session image (not a Quetzal save). Enough to resume after process
  /// death, including the story image and RNG. Empty output means failure.
  bool export_session(std::vector<Byte>& out, std::string* error_out = nullptr) const;
  /// On failure the VM is unchanged when the blob cannot be parsed. A story
  /// that loads and then fails to apply may leave the VM unusable.
  bool import_session(const std::vector<Byte>& blob, std::string* error_out = nullptr);

 private:
  HostPort& host_;
  Memory mem_;
  std::vector<Byte> story_image_;  // pristine story for restart / CMem
  StoryHeader header_;
  bool has_blorb_ = false;
  BlorbFile blorb_{};
  std::vector<Byte> blorb_image_;
  struct PlayingSound {
    int number = 0;
    Word routine = 0;
    bool active = false;
  };
  PlayingSound sample_{};
  PlayingSound music_{};
  Stack stack_;
  ObjectTable objects_;
  Address pc_ = 0;
  RunState state_ = RunState::StoppedQuit;
  std::string last_error_;
  // Not part of Quetzal saved state (03c §14). Seeded per decision 0002.
  std::mt19937 rng_{};
  bool rng_predictable_ = false;
  std::uint32_t rng_pred_mod_ = 0;   // |seed|; cycle 1..mod when 1..999
  std::uint32_t rng_pred_next_ = 1;

  // Output streams (03b §9)
  bool stream1_ = true;
  bool stream4_ = false;
  struct MemStream {
    Address table = 0;
    Word count = 0;
    Word capacity = 0;
  };
  std::vector<MemStream> stream3_;

  bool pending_sread_ = false;
  Word pending_text_ = 0;
  Word pending_parse_ = 0;
  bool pending_store_ = false;
  Byte pending_store_var_ = 0;

  struct UndoSlot {
    std::vector<Byte> dynamic;
    std::vector<CallFrame> frames;
    std::vector<Word> eval;
    Address pc = 0;
    Byte store_var = 0;
  };
  bool undo_valid_ = false;
  UndoSlot undo_;

  // Hidden "score" probe. Not part of the story state that the probe restores.
  struct ScoreCacheKey {
    Word release = 0;
    Word checksum = 0;
    char serial[6]{};
    [[nodiscard]] bool operator==(const ScoreCacheKey& other) const {
      return release == other.release && checksum == other.checksum &&
             std::memcmp(serial, other.serial, 6) == 0;
    }
  };
  bool score_cached_ = false;
  bool score_known_ = false;
  int score_max_ = 0;
  ScoreCacheKey score_key_{};
  int score_probe_count_ = 0;
  bool probe_active_ = false;
  bool probe_stop_ = false;
  std::string probe_capture_;

  struct VmSnapshot {
    std::vector<Byte> memory;
    Address static_base = 0;
    std::vector<CallFrame> frames;
    std::vector<Word> eval;
    StoryHeader header;
    Address pc = 0;
    RunState state = RunState::StoppedQuit;
    std::string last_error;
    std::mt19937 rng{};
    bool rng_predictable = false;
    std::uint32_t rng_pred_mod = 0;
    std::uint32_t rng_pred_next = 1;
    bool stream1 = true;
    bool stream4 = false;
    std::vector<MemStream> stream3;
    bool pending_sread = false;
    Word pending_text = 0;
    Word pending_parse = 0;
    bool pending_store = false;
    Byte pending_store_var = 0;
    ScreenState screen;
  };

  void fail(const std::string& msg);
  void step();
  void execute(const Instruction& insn, const Word* ops, int nops);
  void execute_extended(const Instruction& insn, const Word* ops, int nops);

  Word eval_operand(OperandType type, Word raw);
  void do_store(Byte var, Word value);
  void do_branch(const Instruction& insn, bool condition);
  void do_call(Word packed, const Word* args, int nargs, bool discard, Byte store_var);
  void do_return(Word value);
  void print_zstring(Address byte_addr);
  void print_zscii(Word z);
  void print_number(std::int16_t n);

  void output_stream_op(std::int16_t number, Word table);
  void do_sread(const Instruction& insn, const Word* ops, int nops);
  void finish_sread(Word text_buf, Word parse_buf, const std::string& line, bool newline);
  void complete_line(Word text_buf, Word parse_buf, const std::string& line, Word terminator);
  /// Run `packed` with no arguments. Returns false if the machine stopped
  /// or restarted before the routine returned. `result` is the return value.
  bool call_interrupt(Word packed, Word& result);
  void do_read_char(const Instruction& insn, const Word* ops, int nops);
  void do_scan_table(const Instruction& insn, const Word* ops, int nops);
  void do_split_window(Word lines);
  void do_set_window(Word window);
  void do_erase_window(std::int16_t window);
  void do_erase_line(Word value);
  void do_set_cursor(Word line, Word column);
  void do_get_cursor(Word array);
  void do_set_text_style(Word style);
  void do_buffer_mode(Word flag);
  void do_set_colour(Word foreground, Word background);
  void do_set_font(const Instruction& insn, Word font);
  void do_copy_table(Word first, Word second, Word size);
  void do_print_table(Word text, Word width, Word height, Word skip);
  void do_encode_text(Word text, Word length, Word from, Word coded);
  void do_throw(Word value, Word cookie);
  void do_check_arg_count(const Instruction& insn, Word argument);
  void do_print_unicode(Word code);
  void do_save_undo(const Instruction& insn);
  void do_restore_undo(const Instruction& insn);
  void do_save_table(const Instruction& insn, const Word* ops, int nops);
  void do_restore_table(const Instruction& insn, const Word* ops, int nops);
  void place_cursor(int row, int column);
  [[nodiscard]] int resolved_colour(int colour, bool foreground) const;
  void apply_window_colour();
  void clear_undo();
  void reset_screen();
  void note_screen_size();
  void sync_screen_to_host();
  void advance_cursor(Word zscii);
  [[nodiscard]] int applied_style() const;
  void probe_score_max(Word text_buf, Word parse_buf);
  [[nodiscard]] ScoreCacheKey current_score_key() const;
  [[nodiscard]] bool score_cache_matches() const;
  void clear_score_cache();
  [[nodiscard]] VmSnapshot take_snapshot() const;
  void restore_snapshot(const VmSnapshot& snap);
  void end_probe();
  void do_tokenise(Word text_buf, Word parse_buf, Word dictionary, Word flag);
  [[nodiscard]] std::string read_text_buffer_chars(Word text_buf) const;
  void echo_player_input(const std::string& line, bool newline);

  [[nodiscard]] bool stream2_on() const;
  void set_stream2(bool on);

  Word random_op(Word range);
  void reseed_unpredictable();
  void enter_predictable(std::uint32_t mag);
  [[nodiscard]] Word random_uniform(Word range);

  void apply_rst_header_fields();
  void apply_display_caps();
  void apply_v4_header();
  bool caps_set_ = false;
  DisplayCaps caps_{};
  V4Header v4_header_{};
  ScreenState screen_{};
  struct InterruptFrame {
    std::size_t depth = 0;
    Word result = 0;
    bool active = false;
  };
  std::vector<InterruptFrame> interrupts_;
  void reload_dynamic_from_story();
  void do_save(const Instruction& insn);
  void do_restore(const Instruction& insn);
  void do_sound_effect(const Word* ops, int nops);
  void stop_all_sounds();
  [[nodiscard]] bool sound_resources_ready() const;
  /// V3: branch false. V4+: store 0. Does not stop the machine.
  void restore_soft_fail(const Instruction& insn, const std::string& why);
  void apply_branch_bytes(Address branch_pc, bool condition);
};

}  // namespace quendor
