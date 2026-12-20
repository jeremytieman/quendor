#include "android_host.hpp"

#include "quendor/font3.hpp"
#include "quendor/unicode.hpp"
#include "quendor/zscii_utf8.hpp"

namespace quendor {

int utf16_units(const std::string& utf8) {
  int units = 0;
  for (std::size_t i = 0; i < utf8.size();) {
    const auto lead = static_cast<unsigned char>(utf8[i]);
    if (lead < 0x80) {
      units += 1;
      i += 1;
    } else if ((lead & 0xE0) == 0xC0 && i + 1 < utf8.size()) {
      units += 1;
      i += 2;
    } else if ((lead & 0xF0) == 0xE0 && i + 2 < utf8.size()) {
      units += 1;
      i += 3;
    } else if ((lead & 0xF8) == 0xF0 && i + 3 < utf8.size()) {
      units += 2;
      i += 4;
    } else {
      units += 1;
      i += 1;
    }
  }
  return units;
}

void AndroidHost::append_run(const std::string& text, int style) {
  if (text.empty()) {
    return;
  }
  text_ += text;
  if (!runs_.empty() && runs_.back().style == style) {
    runs_.back().text += text;
    return;
  }
  runs_.push_back(Run{text, style});
}

void AndroidHost::ensure_grid() {
  const int cols = cols_ < 1 ? 1 : cols_;
  const int rows = upper_lines_ < 0 ? 0 : upper_lines_;
  const std::size_t need = static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols);
  if (grid_.size() == need) {
    return;
  }
  std::vector<Cell> next(need);
  const int old_cols = cols;
  const int old_rows = cols == 0 ? 0 : static_cast<int>(grid_.size() / static_cast<std::size_t>(old_cols));
  for (int row = 0; row < rows && row < old_rows; ++row) {
    for (int col = 0; col < cols; ++col) {
      const std::size_t from = static_cast<std::size_t>(row * old_cols + col);
      if (from < grid_.size()) {
        next[static_cast<std::size_t>(row * cols + col)] = grid_[from];
      }
    }
  }
  grid_.swap(next);
}

void AndroidHost::paint_upper(std::uint16_t zscii) {
  if (zscii == 0 || zscii == 13 || upper_lines_ <= 0) {
    return;
  }
  const int cols = cols_ < 1 ? 1 : cols_;
  if (cursor_row_ < 1 || cursor_row_ > upper_lines_ || cursor_col_ < 1 || cursor_col_ > cols) {
    return;
  }
  const std::size_t idx =
      static_cast<std::size_t>((cursor_row_ - 1) * cols + (cursor_col_ - 1));
  if (idx >= grid_.size()) {
    return;
  }
  std::string glyph = (font_ == 3) ? font3_utf8(zscii) : zscii_to_utf8(zscii);
  if (glyph.empty()) {
    glyph = " ";
  }
  grid_[idx].glyph = std::move(glyph);
  grid_[idx].style = packed_style();
}

void AndroidHost::print_char(std::uint16_t zscii) {
  if (zscii == 0) {
    return;
  }
  std::lock_guard<std::mutex> lock(mu_);
  if (window_ == 1) {
    paint_upper(zscii);
    return;
  }
  if (zscii == 13) {
    append_run("\n", packed_style());
    return;
  }
  const std::string glyph = (font_ == 3) ? font3_utf8(zscii) : zscii_to_utf8(zscii);
  append_run(glyph, packed_style());
}

void AndroidHost::draw_status(const std::string& left, const std::string& right) {
  std::lock_guard<std::mutex> lock(mu_);
  status_left_ = left;
  status_right_ = right;
}

bool AndroidHost::read_line(std::string& out) {
  out.clear();
  // Untimed line input stays asynchronous so the IME can stay up.
  return false;
}

int AndroidHost::read_line_timed(std::string& out, int timeout_tenths) {
  out.clear();
  if (timeout_tenths <= 0) {
    return read_line(out) ? 1 : 0;
  }
  if (!line_fn) {
    return 0;
  }
  std::uint16_t ignored = kZsciiNewline;
  return line_fn(out, ignored, timeout_tenths);
}

int AndroidHost::read_key(std::uint16_t& zscii, int timeout_tenths) {
  zscii = 0;
  if (!key_fn) {
    return 0;
  }
  return key_fn(zscii, timeout_tenths);
}

void AndroidHost::screen_split(int upper_lines) {
  std::lock_guard<std::mutex> lock(mu_);
  upper_lines_ = upper_lines < 0 ? 0 : upper_lines;
  ensure_grid();
}

void AndroidHost::screen_set_window(int window) {
  std::lock_guard<std::mutex> lock(mu_);
  window_ = window;
}

void AndroidHost::screen_set_cursor(int line, int column) {
  std::lock_guard<std::mutex> lock(mu_);
  cursor_row_ = line < 1 ? 1 : line;
  cursor_col_ = column < 1 ? 1 : column;
}

void AndroidHost::screen_erase_window(int window) {
  std::lock_guard<std::mutex> lock(mu_);
  if (window == -1) {
    upper_lines_ = 0;
    window_ = 0;
    grid_.clear();
    text_.clear();
    runs_.clear();
    lower_clear_ = true;
    return;
  }
  if (window == -2 || window == 1) {
    for (Cell& cell : grid_) {
      cell = Cell{};
    }
    if (window == -2) {
      text_.clear();
      runs_.clear();
      lower_clear_ = true;
    }
    return;
  }
  if (window == 0) {
    text_.clear();
    runs_.clear();
    lower_clear_ = true;
  }
}

void AndroidHost::screen_erase_line() {
  std::lock_guard<std::mutex> lock(mu_);
  if (window_ != 1 || upper_lines_ <= 0) {
    return;
  }
  const int cols = cols_ < 1 ? 1 : cols_;
  if (cursor_row_ < 1 || cursor_row_ > upper_lines_) {
    return;
  }
  for (int col = cursor_col_; col <= cols; ++col) {
    if (col < 1) {
      continue;
    }
    const std::size_t idx = static_cast<std::size_t>((cursor_row_ - 1) * cols + (col - 1));
    if (idx < grid_.size()) {
      grid_[idx] = Cell{};
    }
  }
}

void AndroidHost::screen_set_style(int style) {
  std::lock_guard<std::mutex> lock(mu_);
  style_ = style;
}

void AndroidHost::screen_set_colour(int foreground, int background) {
  std::lock_guard<std::mutex> lock(mu_);
  fg_ = foreground;
  bg_ = background;
}

void AndroidHost::screen_set_font(int font) {
  std::lock_guard<std::mutex> lock(mu_);
  font_ = font < 1 ? 1 : font;
}

void AndroidHost::print_unicode(std::uint16_t code) {
  if (code < 32 || (code >= 0x7F && code < 0xA0)) {
    return;
  }
  std::lock_guard<std::mutex> lock(mu_);
  const std::string glyph = utf8_of(code);
  if (window_ == 1) {
    if (upper_lines_ <= 0) {
      return;
    }
    const int cols = cols_ < 1 ? 1 : cols_;
    if (cursor_row_ < 1 || cursor_row_ > upper_lines_ || cursor_col_ < 1 || cursor_col_ > cols) {
      return;
    }
    const std::size_t idx =
        static_cast<std::size_t>((cursor_row_ - 1) * cols + (cursor_col_ - 1));
    if (idx >= grid_.size()) {
      return;
    }
    grid_[idx].glyph = glyph;
    grid_[idx].style = packed_style();
    return;
  }
  append_run(glyph, packed_style());
}

void AndroidHost::begin_line(const std::string& existing) {
  std::lock_guard<std::mutex> lock(mu_);
  primed_ = existing;
}

std::string AndroidHost::take_prefill() {
  std::lock_guard<std::mutex> lock(mu_);
  std::string out;
  out.swap(primed_);
  return out;
}

int AndroidHost::read_line_terminated(std::string& out, std::uint16_t& terminator, int timeout_tenths,
                                      const std::vector<std::uint16_t>& terminators) {
  {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<Byte> raw;
    raw.reserve(terminators.size());
    for (const std::uint16_t code : terminators) {
      if (code != 0 && code <= 255) {
        raw.push_back(static_cast<Byte>(code));
      }
    }
    line_terminators_ = expanded_terminator_codes(raw);
  }
  terminator = kZsciiNewline;
  if (timeout_tenths <= 0) {
    out.clear();
    return 0;
  }
  if (!line_fn) {
    return 0;
  }
  return line_fn(out, terminator, timeout_tenths);
}

std::vector<int> AndroidHost::terminators() const {
  std::lock_guard<std::mutex> lock(mu_);
  return line_terminators_;
}

int AndroidHost::packed_style() const {
  int style = style_;
  if (font_ == 3 || font_ == 4) {
    style |= 8;
  }
  style |= (fg_ & 0xFF) << 16;
  style |= (bg_ & 0xFF) << 24;
  return style;
}

void AndroidHost::screen_set_buffer_mode(bool) {}

void AndroidHost::set_grid_columns(int cols) {
  std::lock_guard<std::mutex> lock(mu_);
  cols_ = cols < 1 ? 1 : cols;
  ensure_grid();
}

void AndroidHost::transcript_char(std::uint16_t) {}

void AndroidHost::record_input_char(std::uint16_t) {}

bool AndroidHost::save_quetzal(const std::vector<std::uint8_t>& data) {
  if (!save_fn) {
    return false;
  }
  return save_fn(data);
}

bool AndroidHost::restore_quetzal(std::vector<std::uint8_t>& out) {
  out.clear();
  if (!restore_fn) {
    return false;
  }
  return restore_fn(out);
}

void AndroidHost::fatal(const std::string& message) {
  std::lock_guard<std::mutex> lock(mu_);
  fatal_ = message;
}

void AndroidHost::diagnostic(const std::string& message) {
  std::lock_guard<std::mutex> lock(mu_);
  if (!diagnostics_.empty()) {
    diagnostics_.push_back('\n');
  }
  diagnostics_ += message;
}

std::string AndroidHost::take_text() {
  std::lock_guard<std::mutex> lock(mu_);
  style_table_.clear();
  std::string out;
  if (!runs_.empty()) {
    for (const Run& run : runs_) {
      style_table_.push_back(run.style);
      style_table_.push_back(utf16_units(run.text));
      out += run.text;
    }
    runs_.clear();
    text_.clear();
    return out;
  }
  out.swap(text_);
  return out;
}

std::vector<int> AndroidHost::take_style_table() {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<int> out;
  out.swap(style_table_);
  return out;
}

std::string AndroidHost::upper_text() const {
  std::lock_guard<std::mutex> lock(mu_);
  if (upper_lines_ <= 0 || cols_ <= 0) {
    return {};
  }
  std::string out;
  for (int row = 0; row < upper_lines_; ++row) {
    if (row > 0) {
      out.push_back('\n');
    }
    for (int col = 0; col < cols_; ++col) {
      const std::size_t idx = static_cast<std::size_t>(row * cols_ + col);
      if (idx < grid_.size()) {
        out += grid_[idx].glyph;
      }
    }
  }
  return out;
}

std::vector<int> AndroidHost::upper_style_table() const {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<int> out;
  if (upper_lines_ <= 0 || cols_ <= 0) {
    return out;
  }
  for (int row = 0; row < upper_lines_; ++row) {
    if (row > 0) {
      out.push_back(0);
      out.push_back(1);
    }
    for (int col = 0; col < cols_; ++col) {
      const std::size_t idx = static_cast<std::size_t>(row * cols_ + col);
      const Cell cell = idx < grid_.size() ? grid_[idx] : Cell{};
      out.push_back(cell.style);
      out.push_back(utf16_units(cell.glyph));
    }
  }
  return out;
}

bool AndroidHost::take_lower_clear() {
  std::lock_guard<std::mutex> lock(mu_);
  const bool clear = lower_clear_;
  lower_clear_ = false;
  return clear;
}

int AndroidHost::upper_lines() const {
  std::lock_guard<std::mutex> lock(mu_);
  return upper_lines_;
}

std::string AndroidHost::status_left() const {
  std::lock_guard<std::mutex> lock(mu_);
  return status_left_;
}

std::string AndroidHost::status_right() const {
  std::lock_guard<std::mutex> lock(mu_);
  return status_right_;
}

std::string AndroidHost::take_diagnostics() {
  std::lock_guard<std::mutex> lock(mu_);
  std::string out;
  out.swap(diagnostics_);
  return out;
}

std::string AndroidHost::fatal_message() const {
  std::lock_guard<std::mutex> lock(mu_);
  return fatal_;
}

bool AndroidHost::sound_available() const {
  return sound_ready && static_cast<bool>(sound_fn);
}

void AndroidHost::sound_command(const SoundCommand& command) {
  if (sound_fn) {
    sound_fn(command);
  }
}

}  // namespace quendor
