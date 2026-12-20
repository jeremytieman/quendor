#pragma once

// Thin HostPort for the Android text host. Display and file I/O only.
// The Z-machine stays in quendor-core. read_line returns false so the
// caller can collect a line on the UI thread and pass it to Vm::provide_input.

#include "quendor/host_port.hpp"
#include "quendor/zscii.hpp"

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace quendor {

class AndroidHost final : public HostPort {
 public:
  using SaveFn = std::function<bool(const std::vector<std::uint8_t>&)>;
  using RestoreFn = std::function<bool(std::vector<std::uint8_t>&)>;

  SaveFn save_fn;
  RestoreFn restore_fn;

  /// Timed single-key input. Return 1 and set `zscii`, -1 on timeout, 0 if cancelled.
  using KeyFn = std::function<int(std::uint16_t& zscii, int timeout_tenths)>;
  /// Timed line input. Return 1 and fill `out`, -1 on timeout, 0 if cancelled.
  /// `terminator` is the ZSCII code that ended the line (13 when the player pressed Enter).
  using LineFn = std::function<int(std::string& out, std::uint16_t& terminator, int timeout_tenths)>;
  using SoundFn = std::function<void(const SoundCommand& command)>;
  KeyFn key_fn;
  LineFn line_fn;
  SoundFn sound_fn;
  /// False until JNI has bound QuendorEngine.onSound. A failed lookup must
  /// not leave Flags 2 claiming that sound works.
  bool sound_ready = false;

  void print_char(std::uint16_t zscii) override;
  void draw_status(const std::string& left, const std::string& right) override;
  bool read_line(std::string& out) override;
  int read_line_timed(std::string& out, int timeout_tenths) override;
  int read_key(std::uint16_t& zscii, int timeout_tenths) override;
  void screen_split(int upper_lines) override;
  void screen_set_window(int window) override;
  void screen_set_cursor(int line, int column) override;
  void screen_erase_window(int window) override;
  void screen_erase_line() override;
  void screen_set_style(int style) override;
  void screen_set_colour(int foreground, int background) override;
  void screen_set_font(int font) override;
  void print_unicode(std::uint16_t code) override;
  void begin_line(const std::string& existing) override;
  int read_line_terminated(std::string& out, std::uint16_t& terminator, int timeout_tenths,
                           const std::vector<std::uint16_t>& terminators) override;
  void screen_set_buffer_mode(bool on) override;
  void transcript_char(std::uint16_t zscii) override;
  void record_input_char(std::uint16_t zscii) override;
  bool save_quetzal(const std::vector<std::uint8_t>& data) override;
  bool restore_quetzal(std::vector<std::uint8_t>& out) override;
  void fatal(const std::string& message) override;
  void diagnostic(const std::string& message) override;
  bool sound_available() const override;
  void sound_command(const SoundCommand& command) override;

  [[nodiscard]] std::string take_prefill();
  /// Terminating characters for the read in progress. A 255 in the story table
  /// is expanded to ZSCII 129–154 and 252–254.
  [[nodiscard]] std::vector<int> terminators() const;
  [[nodiscard]] std::string take_text();
  /// Parallel to the text just returned by take_text: style, byte length, style, byte length...
  [[nodiscard]] std::vector<int> take_style_table();
  [[nodiscard]] std::string upper_text() const;
  [[nodiscard]] std::vector<int> upper_style_table() const;
  [[nodiscard]] bool take_lower_clear();
  [[nodiscard]] int upper_lines() const;
  void set_grid_columns(int cols);

  [[nodiscard]] std::string status_left() const;
  [[nodiscard]] std::string status_right() const;
  [[nodiscard]] std::string take_diagnostics();
  [[nodiscard]] std::string fatal_message() const;

 private:
  struct Run {
    std::string text;
    int style = 0;
  };
  struct Cell {
    std::string glyph = " ";
    int style = 0;
  };

  void append_run(const std::string& text, int style);
  void ensure_grid();
  void paint_upper(std::uint16_t zscii);
  [[nodiscard]] int packed_style() const;

  mutable std::mutex mu_;
  std::string text_;
  std::vector<Run> runs_;
  std::vector<int> style_table_;
  std::string status_left_;
  std::string status_right_;
  std::string diagnostics_;
  std::string fatal_;
  int window_ = 0;
  int upper_lines_ = 0;
  int cols_ = 40;
  int cursor_row_ = 1;
  int cursor_col_ = 1;
  int style_ = 0;
  int fg_ = 0;
  int bg_ = 0;
  int font_ = 1;
  std::string primed_;
  std::vector<int> line_terminators_;
  bool lower_clear_ = false;
  std::vector<Cell> grid_;
};

}  // namespace quendor
