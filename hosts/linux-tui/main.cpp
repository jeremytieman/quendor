#include <chrono>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "quendor/font3.hpp"
#include "quendor/host_port.hpp"
#include "quendor/status.hpp"
#include "quendor/text.hpp"
#include "quendor/version.hpp"
#include "quendor/vm.hpp"
#include "quendor/zscii.hpp"

#include "keys.hpp"
#include "word_wrap.hpp"

namespace {

volatile sig_atomic_t g_winch_pending = 0;
volatile sig_atomic_t g_term_dirty = 0;
volatile sig_atomic_t g_raw_on = 0;
termios g_saved_termios{};

// Exact teardown, in order: scroll region, attributes, cursor, alternate screen.
// write() only — safe to call from a signal handler. Idempotent.
constexpr char kTeardown[] = "\033[r\033[0m\033[?25h\033[?1049l";

void block_fatal_signals(sigset_t* old) {
  sigset_t block;
  sigemptyset(&block);
  sigaddset(&block, SIGINT);
  sigaddset(&block, SIGTERM);
  sigaddset(&block, SIGHUP);
  sigaddset(&block, SIGQUIT);
  sigprocmask(SIG_BLOCK, &block, old);
}

void restore_terminal() {
  sigset_t old;
  block_fatal_signals(&old);
  // Also runs from the fatal-signal handler. Put the tty back before the
  // process dies so the shell is not left with echo off.
  if (g_raw_on) {
    g_raw_on = 0;
    ::tcsetattr(STDIN_FILENO, TCSANOW, &g_saved_termios);
  }
  if (g_term_dirty) {
    g_term_dirty = 0;
    const ssize_t n = ::write(STDOUT_FILENO, kTeardown, sizeof(kTeardown) - 1);
    (void)n;
  }
  sigprocmask(SIG_SETMASK, &old, nullptr);
}

void restore_terminal_from_stdio() {
  std::fflush(stdout);
  std::fflush(stderr);
  restore_terminal();
}

void on_exit_restore() { restore_terminal_from_stdio(); }

void on_winch(int) { g_winch_pending = 1; }

void on_fatal_signal(int sig) {
  // Default action before unblocking, so a nested delivery cannot re-enter.
  std::signal(sig, SIG_DFL);
  restore_terminal();
  ::raise(sig);
}

class RawInput {
 public:
  bool enter() {
    if (::isatty(STDIN_FILENO) != 1) {
      return false;
    }
    if (::tcgetattr(STDIN_FILENO, &old_) != 0) {
      return false;
    }
    termios next = old_;
    next.c_lflag &= ~(ICANON | ECHO);
    next.c_cc[VMIN] = 0;
    next.c_cc[VTIME] = 0;
    g_saved_termios = old_;
    if (::tcsetattr(STDIN_FILENO, TCSANOW, &next) != 0) {
      return false;
    }
    g_raw_on = 1;
    on_ = true;
    return true;
  }

  ~RawInput() { leave(); }

  void leave() {
    if (!on_) {
      return;
    }
    on_ = false;
    g_raw_on = 0;
    ::tcsetattr(STDIN_FILENO, TCSANOW, &old_);
  }

 private:
  termios old_{};
  bool on_ = false;
};

class StdioHost final : public quendor::HostPort {
 public:
  std::string save_path = "quendor.sav";
  std::string restore_path = "quendor.sav";
  bool prompt_paths = true;
  bool force_line_status = false;
  bool screen_mode_ = false;
  int story_version_ = 3;
  int rows_ = 24;
  int cols_ = 80;
  int upper_lines_ = 0;
  int window_ = 0;
  int cursor_row_ = 1;
  int cursor_col_ = 1;
  int style_ = 0;
  int fg_ = 0;
  int bg_ = 0;
  int font_ = 1;
  std::string editing_;
  struct Cell {
    std::string glyph = " ";
    int style = 0;
    int fg = 0;
    int bg = 0;
  };
  std::vector<Cell> grid_;
  int grid_cols_ = 0;
  /// Called after a terminal resize so the VM can rewrite header $20/$21.
  std::function<void(int rows, int cols)> on_resize;
  int last_out_ = 0;
  std::string status_left_;
  std::string status_right_;
  // Lower-window text only. Status and (when one exists) the upper window
  // write around this buffer.
  quendor::WordWrap lower_{[this] { return lower_width(); },
                           [this](std::string_view bytes) {
                             std::fwrite(bytes.data(), 1, bytes.size(), stdout);
                           }};

  // Live terminal width, re-read on each wrap. A pipe has no size: 80 columns,
  // including line mode with stdout not a tty.
  int lower_width() {
    if (screen_mode_) {
      note_resize();
    }
    struct winsize ws;
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
      cols_ = ws.ws_col;
      if (ws.ws_row > 0) {
        rows_ = ws.ws_row;
      }
      return ws.ws_col;
    }
    return 80;
  }

  void flush_text() { lower_.flush(); }

  void query_size() {
    struct winsize ws;
    if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
      cols_ = ws.ws_col;
      rows_ = ws.ws_row;
    } else {
      cols_ = 80;
      rows_ = 24;
    }
  }

  void paint_status() {
    if (!screen_mode_) {
      return;
    }
    const std::string line =
        quendor::compose_status_line(status_left_, status_right_, cols_);
    // Disable autowrap so a full-width row does not scroll the status line.
    std::fputs("\033[?7l\0337\033[1;1H\033[7m", stdout);
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fputs("\033[0m\0338\033[?7h", stdout);
    std::fflush(stdout);
  }

  void note_resize() {
    if (!screen_mode_ || !g_winch_pending) {
      return;
    }
    g_winch_pending = 0;
    query_size();
    if (rows_ < 2) {
      rows_ = 2;
    }
    if (cols_ < 1) {
      cols_ = 1;
    }
    if (story_version_ >= 4) {
      if (upper_lines_ > rows_) {
        upper_lines_ = rows_;
      }
      ensure_grid();
      apply_scroll_region();
      paint_upper_all();
      if (on_resize) {
        on_resize(rows_, cols_);
      }
      return;
    }
    // New scroll region first so row 1 stays outside it, then erase and redraw the bar.
    std::fprintf(stdout, "\033[%d;%dr\033[1;1H\033[2K", 2, rows_);
    std::fflush(stdout);
    paint_status();
  }

  // Fixed top row when stdout is a terminal. Returns false when line mode stays.
  bool enter_screen() {
    if (force_line_status || ::isatty(STDOUT_FILENO) != 1) {
      return false;
    }
    query_size();
    if (rows_ < 2 || cols_ < 1) {
      return false;
    }
    g_term_dirty = 1;
    screen_mode_ = true;
    if (story_version_ >= 4) {
      // No interpreter status row. The game draws the upper window itself.
      std::fprintf(stdout, "\033[?1049h\033[2J\033[H\033[1;%dr\033[%d;1H", rows_, rows_);
      std::fflush(stdout);
    } else {
      // Alternate screen, clear it, then the scroll region under a fixed status row.
      std::fprintf(stdout, "\033[?1049h\033[2J\033[H\033[%d;%dr\033[2;1H", 2, rows_);
      std::fflush(stdout);
      paint_status();
    }

    static bool exit_hook = false;
    if (!exit_hook) {
      std::atexit(on_exit_restore);
      exit_hook = true;
    }

    struct sigaction sa;
    std::memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_winch;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGWINCH, &sa, nullptr);
    sa.sa_handler = on_fatal_signal;
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGHUP, &sa, nullptr);
    sigaction(SIGQUIT, &sa, nullptr);
    return true;
  }

  void print_char(std::uint16_t zscii) override {
    if (zscii == 0) {
      return;
    }
    if (story_version_ >= 4 && window_ == 1 && screen_mode_) {
      paint_upper_char(zscii);
      return;
    }
    if (zscii == 13) {
      lower_.newline();
    } else {
      const std::string glyph =
          (font_ == 3) ? quendor::font3_utf8(zscii) : quendor::zscii_to_utf8(zscii);
      lower_.put(glyph);
    }
    last_out_ = lower_.last_visible();
  }

  void screen_split(int upper_lines) override {
    if (story_version_ < 4) {
      return;
    }
    upper_lines_ = upper_lines < 0 ? 0 : upper_lines;
    if (rows_ > 0 && upper_lines_ > rows_) {
      upper_lines_ = rows_;
    }
    ensure_grid();
    apply_scroll_region();
    if (screen_mode_) {
      paint_upper_all();
    }
  }

  void screen_set_window(int window) override {
    window_ = window;
    if (!screen_mode_ || story_version_ < 4) {
      return;
    }
    if (window == 0) {
      std::fprintf(stdout, "\033[%d;1H", rows_ < 1 ? 1 : rows_);
    } else {
      std::fprintf(stdout, "\033[%d;%dH", cursor_row_ < 1 ? 1 : cursor_row_,
                   cursor_col_ < 1 ? 1 : cursor_col_);
    }
    std::fflush(stdout);
  }

  void screen_set_cursor(int line, int column) override {
    cursor_row_ = line < 1 ? 1 : line;
    cursor_col_ = column < 1 ? 1 : column;
    if (screen_mode_ && story_version_ >= 4 && window_ == 1) {
      std::fprintf(stdout, "\033[%d;%dH", cursor_row_, cursor_col_);
      std::fflush(stdout);
    }
  }

  void screen_erase_window(int window) override {
    if (!screen_mode_ || story_version_ < 4) {
      if (window == -1) {
        upper_lines_ = 0;
        window_ = 0;
        grid_.clear();
      }
      return;
    }
    if (window == -1) {
      upper_lines_ = 0;
      window_ = 0;
      grid_.clear();
      std::fprintf(stdout, "\033[r\033[2J\033[%d;1H", rows_ < 1 ? 1 : rows_);
      std::fflush(stdout);
      lower_.reset_column();
      return;
    }
    if (window == -2) {
      grid_.assign(grid_.size(), Cell{});
      std::fputs("\033[2J", stdout);
      apply_scroll_region();
      std::fflush(stdout);
      lower_.reset_column();
      return;
    }
    if (window == 1) {
      const int cols = cols_ < 1 ? 1 : cols_;
      for (int row = 1; row <= upper_lines_; ++row) {
        std::fprintf(stdout, "\033[%d;1H\033[2K", row);
        for (int col = 0; col < cols; ++col) {
          const std::size_t idx = static_cast<std::size_t>((row - 1) * cols + col);
          if (idx < grid_.size()) {
            grid_[idx] = Cell{};
          }
        }
      }
      std::fflush(stdout);
      return;
    }
    if (window == 0) {
      const int top = upper_lines_ + 1;
      std::fprintf(stdout, "\033[%d;1H\033[J", top < 1 ? 1 : top);
      std::fflush(stdout);
      lower_.reset_column();
    }
  }

  void screen_erase_line() override {
    if (!screen_mode_ || story_version_ < 4) {
      return;
    }
    if (window_ == 1) {
      const int cols = cols_ < 1 ? 1 : cols_;
      if (cursor_row_ >= 1 && cursor_row_ <= upper_lines_) {
        for (int col = cursor_col_; col <= cols; ++col) {
          const std::size_t idx =
              static_cast<std::size_t>((cursor_row_ - 1) * cols + (col - 1));
          if (idx < grid_.size()) {
            grid_[idx] = Cell{};
          }
        }
      }
      std::fprintf(stdout, "\033[%d;%dH\033[K", cursor_row_ < 1 ? 1 : cursor_row_,
                   cursor_col_ < 1 ? 1 : cursor_col_);
      std::fflush(stdout);
      return;
    }
    lower_.flush();
    std::fputs("\033[K", stdout);
    std::fflush(stdout);
  }

  void screen_set_style(int style) override {
    style_ = style;
    if (window_ == 0) {
      lower_.flush();
      lower_.style(quendor::ansi_sgr(style_, fg_, bg_));
    }
  }

  void screen_set_colour(int foreground, int background) override {
    fg_ = foreground;
    bg_ = background;
    if (window_ == 0) {
      lower_.flush();
      lower_.style(quendor::ansi_sgr(style_, fg_, bg_));
    }
  }

  void screen_set_font(int font) override { font_ = font < 1 ? 1 : font; }

  void print_unicode(std::uint16_t code) override {
    if (code < 32 || (code >= 0x7F && code < 0xA0)) {
      return;
    }
    const std::string glyph = quendor::utf8_of(code);
    if (story_version_ >= 4 && window_ == 1 && screen_mode_) {
      paint_upper_glyph(glyph);
      return;
    }
    lower_.put(glyph);
    last_out_ = 0;
  }

  void begin_line(const std::string& existing) override { editing_ = existing; }

  int read_line_terminated(std::string& out, std::uint16_t& terminator, int timeout_tenths,
                           const std::vector<std::uint16_t>& terminators) override {
    terminator = 13;
    if (!screen_mode_) {
      if (timeout_tenths <= 0) {
        return read_line(out) ? 1 : 0;
      }
      return read_raw_line(out, timeout_tenths * 100);
    }
    return edit_line(out, terminator, timeout_tenths * 100, terminators);
  }

  void screen_set_buffer_mode(bool on) override { lower_.set_buffered(on); }

  void redraw_input(const std::string& partial) override {
    editing_ = partial;
    lower_.newline();
    for (unsigned char c : partial) {
      lower_.put(std::string(1, static_cast<char>(c)));
    }
    lower_.flush();
    std::fflush(stdout);
  }

  int read_line_timed(std::string& out, int timeout_tenths) override {
    if (timeout_tenths <= 0) {
      return read_line(out) ? 1 : 0;
    }
    return read_raw_line(out, timeout_tenths * 100);
  }

  int read_key(std::uint16_t& zscii, int timeout_tenths) override {
    RawInput raw;
    raw.enter();
    const bool forever = timeout_tenths <= 0;
    const auto start = std::chrono::steady_clock::now();
    const int budget_ms = timeout_tenths * 100;
    for (;;) {
      int remain = -1;
      if (!forever) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - start)
                                 .count();
        remain = budget_ms - static_cast<int>(elapsed);
        if (remain <= 0) {
          return -1;
        }
      }
      unsigned char buf[16];
      const int n = wait_input(buf, static_cast<int>(sizeof(buf)), remain);
      if (n == 0) {
        return -1;
      }
      if (n < 0) {
        // EOF or a read error. The core stops instead of treating this as a key.
        return 0;
      }
      int used = 0;
      zscii = quendor::zscii_from_key(buf, n, used);
      if (zscii == 0 || used <= 0) {
        continue;
      }
      return 1;
    }
  }

  void draw_status(const std::string& left, const std::string& right) override {
    if (story_version_ >= 4) {
      return;
    }
    status_left_ = left;
    status_right_ = right;
    if (!screen_mode_) {
      int cols = 80;
      struct winsize ws;
      if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        cols = ws.ws_col;
      }
      const std::string line = quendor::compose_status_line(left, right, cols);
      std::fprintf(stderr, "\r\033[7m%s\033[0m\n", line.c_str());
      return;
    }
    note_resize();
    paint_status();
  }

  bool read_line(std::string& out) override {
    out.clear();
    note_resize();
    // Flush before the prompt so wrapped text is visible, then keep "> ".
    lower_.flush();
    last_out_ = lower_.last_visible();
    if (last_out_ == '>') {
      lower_.put(" ");
      lower_.flush();
      last_out_ = lower_.last_visible();
    }
    std::fflush(stdout);
    if (!screen_mode_) {
      const bool ok = static_cast<bool>(std::getline(std::cin, out));
      lower_.reset_column();
      return ok;
    }

    std::string acc;
    char buf[256];
    for (;;) {
      note_resize();
      struct pollfd pfd;
      std::memset(&pfd, 0, sizeof(pfd));
      pfd.fd = STDIN_FILENO;
      pfd.events = POLLIN;
      const int rc = ::poll(&pfd, 1, -1);
      if (rc < 0) {
        if (errno == EINTR) {
          continue;
        }
        lower_.reset_column();
        return false;
      }
      const ssize_t n = ::read(STDIN_FILENO, buf, sizeof(buf));
      if (n < 0) {
        if (errno == EINTR) {
          continue;
        }
        lower_.reset_column();
        return false;
      }
      if (n == 0) {
        lower_.reset_column();
        if (acc.empty()) {
          return false;
        }
        out = std::move(acc);
        return true;
      }
      for (ssize_t i = 0; i < n; ++i) {
        const char ch = buf[i];
        if (ch == '\n') {
          lower_.reset_column();
          out = std::move(acc);
          return true;
        }
        if (ch != '\r') {
          acc.push_back(ch);
        }
      }
    }
  }

  void transcript_char(std::uint16_t zscii) override {
    if (zscii == 13) {
      std::fputc('\n', stderr);
    } else if (zscii >= 32 && zscii < 127) {
      std::fputc(static_cast<int>(zscii), stderr);
    }
  }

  void record_input_char(std::uint16_t zscii) override { (void)zscii; }

  bool save_quetzal(const std::vector<std::uint8_t>& data) override {
    std::string path = save_path;
    if (prompt_paths) {
      std::fprintf(stderr, "\n[save] path [%s]: ", save_path.c_str());
      std::fflush(stderr);
      std::string line;
      if (std::getline(std::cin, line) && !line.empty()) {
        path = line;
        save_path = line;
        restore_path = line;
      }
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
      std::fprintf(stderr, "quendor: cannot write save '%s'\n", path.c_str());
      return false;
    }
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!out) {
      std::fprintf(stderr, "quendor: write failed for '%s'\n", path.c_str());
      return false;
    }
    std::fprintf(stderr, "[save] wrote %zu bytes to '%s'\n", data.size(), path.c_str());
    return true;
  }

  bool restore_quetzal(std::vector<std::uint8_t>& out_bytes) override {
    std::string path = restore_path;
    if (prompt_paths) {
      std::fprintf(stderr, "\n[restore] path [%s]: ", restore_path.c_str());
      std::fflush(stderr);
      std::string line;
      if (std::getline(std::cin, line) && !line.empty()) {
        path = line;
        restore_path = line;
        save_path = line;
      }
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
      std::fprintf(stderr, "quendor: cannot read save '%s'\n", path.c_str());
      return false;
    }
    in.seekg(0, std::ios::end);
    const auto sz = in.tellg();
    if (sz < 0) {
      return false;
    }
    in.seekg(0, std::ios::beg);
    out_bytes.resize(static_cast<std::size_t>(sz));
    in.read(reinterpret_cast<char*>(out_bytes.data()), sz);
    if (!in) {
      std::fprintf(stderr, "quendor: read failed for '%s'\n", path.c_str());
      return false;
    }
    std::fprintf(stderr, "[restore] read %zu bytes from '%s'\n", out_bytes.size(), path.c_str());
    return true;
  }

  void fatal(const std::string& message) override {
    lower_.flush();
    screen_mode_ = false;
    restore_terminal_from_stdio();
    std::fprintf(stderr, "quendor: fatal: %s\n", message.c_str());
  }

  void diagnostic(const std::string& message) override {
    lower_.flush();
    if (screen_mode_) {
      std::fprintf(stdout, "\n[%s]\n", message.c_str());
      std::fflush(stdout);
      lower_.reset_column();
      last_out_ = '\n';
    } else {
      std::fprintf(stderr, "quendor: %s\n", message.c_str());
    }
  }

 private:
  void ensure_grid() {
    const int cols = cols_ < 1 ? 1 : cols_;
    const int rows = upper_lines_ < 0 ? 0 : upper_lines_;
    const int old_cols = grid_cols_ < 1 ? cols : grid_cols_;
    std::vector<Cell> next(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols));
    const int copy_rows = rows;
    const int copy_cols = cols;
    if (!grid_.empty() && old_cols > 0) {
      const int old_rows = static_cast<int>(grid_.size() / static_cast<std::size_t>(old_cols));
      for (int row = 0; row < copy_rows && row < old_rows; ++row) {
        for (int col = 0; col < copy_cols && col < old_cols; ++col) {
          next[static_cast<std::size_t>(row * cols + col)] =
              grid_[static_cast<std::size_t>(row * old_cols + col)];
        }
      }
    }
    grid_.swap(next);
    grid_cols_ = cols;
  }

  void apply_scroll_region() {
    if (!screen_mode_ || story_version_ < 4 || rows_ < 1) {
      return;
    }
    if (upper_lines_ <= 0) {
      std::fprintf(stdout, "\033[1;%dr\033[%d;1H", rows_, rows_);
    } else if (upper_lines_ >= rows_) {
      std::fprintf(stdout, "\033[r\033[1;1H");
    } else {
      std::fprintf(stdout, "\033[%d;%dr", upper_lines_ + 1, rows_);
    }
    std::fflush(stdout);
  }

  void paint_upper_glyph(const std::string& glyph_in) {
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
    std::string glyph = glyph_in.empty() ? " " : glyph_in;
    grid_[idx].glyph = glyph;
    grid_[idx].style = style_;
    grid_[idx].fg = fg_;
    grid_[idx].bg = bg_;
    std::fprintf(stdout, "\0337\033[%d;%dH%s%s\033[0m\0338", cursor_row_, cursor_col_,
                 quendor::ansi_sgr(style_, fg_, bg_).c_str(), glyph.c_str());
    std::fflush(stdout);
  }

  void paint_upper_char(std::uint16_t zscii) {
    if (zscii == 13 || upper_lines_ <= 0) {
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
    std::string glyph = (font_ == 3) ? quendor::font3_utf8(zscii) : quendor::zscii_to_utf8(zscii);
    if (glyph.empty()) {
      glyph = " ";
    }
    grid_[idx].glyph = glyph;
    grid_[idx].style = style_;
    grid_[idx].fg = fg_;
    grid_[idx].bg = bg_;
    std::fprintf(stdout, "\0337\033[%d;%dH%s%s\033[0m\0338", cursor_row_, cursor_col_,
                 quendor::ansi_sgr(style_, fg_, bg_).c_str(), glyph.c_str());
    std::fflush(stdout);
  }

  void paint_upper_all() {
    if (!screen_mode_ || upper_lines_ <= 0) {
      return;
    }
    const int cols = cols_ < 1 ? 1 : cols_;
    for (int row = 1; row <= upper_lines_; ++row) {
      for (int col = 1; col <= cols; ++col) {
        const std::size_t idx = static_cast<std::size_t>((row - 1) * cols + (col - 1));
        if (idx >= grid_.size()) {
          continue;
        }
        const Cell& cell = grid_[idx];
        std::fprintf(stdout, "\033[%d;%dH%s%s", row, col,
                     quendor::ansi_sgr(cell.style, cell.fg, cell.bg).c_str(), cell.glyph.c_str());
      }
    }
    std::fputs("\033[0m", stdout);
    if (window_ == 0) {
      std::fprintf(stdout, "\033[%d;1H", rows_);
    }
    std::fflush(stdout);
  }

  // 1 = got bytes, 0 = timeout, -1 = error.
  int wait_input(unsigned char* buf, int cap, int timeout_ms) {
    if (cap <= 0) {
      return -1;
    }
    for (;;) {
      note_resize();
      struct pollfd pfd;
      std::memset(&pfd, 0, sizeof(pfd));
      pfd.fd = STDIN_FILENO;
      pfd.events = POLLIN;
      const int rc = ::poll(&pfd, 1, timeout_ms);
      if (rc < 0) {
        if (errno == EINTR) {
          continue;
        }
        return -1;
      }
      if (rc == 0) {
        return 0;
      }
      const ssize_t n = ::read(STDIN_FILENO, buf, static_cast<std::size_t>(cap));
      if (n < 0) {
        if (errno == EINTR) {
          continue;
        }
        return -1;
      }
      if (n == 0) {
        return -1;
      }
      if (n == 1 && buf[0] == 27 && cap > 1) {
        struct pollfd more;
        std::memset(&more, 0, sizeof(more));
        more.fd = STDIN_FILENO;
        more.events = POLLIN;
        if (::poll(&more, 1, 30) > 0) {
          const ssize_t extra =
              ::read(STDIN_FILENO, buf + 1, static_cast<std::size_t>(cap - 1));
          if (extra > 0) {
            return static_cast<int>(1 + extra);
          }
        }
      }
      return static_cast<int>(n);
    }
  }

  int read_raw_line(std::string& out, int timeout_ms) {
    RawInput raw;
    raw.enter();
    const auto start = std::chrono::steady_clock::now();
    for (;;) {
      int remain = timeout_ms;
      if (timeout_ms >= 0) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - start)
                                 .count();
        remain = timeout_ms - static_cast<int>(elapsed);
        if (remain < 0) {
          remain = 0;
        }
      }
      unsigned char buf[64];
      const int n = wait_input(buf, static_cast<int>(sizeof(buf)), remain);
      if (n == 0) {
        out = editing_;
        return -1;
      }
      if (n < 0) {
        return 0;
      }
      int i = 0;
      while (i < n) {
        int used = 0;
        const std::uint16_t z = quendor::zscii_from_key(buf + i, n - i, used);
        if (used <= 0) {
          break;
        }
        i += used;
        if (z == 13) {
          out = editing_;
          editing_.clear();
          lower_.newline();
          lower_.flush();
          lower_.reset_column();
          std::fflush(stdout);
          return 1;
        }
        if (z == 8) {
          if (!editing_.empty()) {
            editing_.pop_back();
            std::fputs("\b \b", stdout);
            std::fflush(stdout);
          }
          continue;
        }
        if (z >= 32 && z < 127) {
          editing_.push_back(static_cast<char>(z));
          lower_.put(std::string(1, static_cast<char>(z)));
          lower_.flush();
          std::fflush(stdout);
        }
      }
    }
  }

  static bool line_terminator(std::uint16_t zscii, const std::vector<std::uint16_t>& terminators) {
    if (zscii == 13) {
      return true;
    }
    for (const std::uint16_t code : terminators) {
      if (code == quendor::kZsciiTerminatorWildcard && quendor::zscii_is_input_only(zscii)) {
        return true;
      }
      if (code == zscii) {
        return true;
      }
    }
    return false;
  }

  int edit_line(std::string& out, std::uint16_t& terminator, int timeout_ms,
                const std::vector<std::uint16_t>& terminators) {
    RawInput raw;
    raw.enter();
    const bool forever = timeout_ms <= 0;
    const auto start = std::chrono::steady_clock::now();
    for (;;) {
      int remain = -1;
      if (!forever) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - start)
                                 .count();
        remain = timeout_ms - static_cast<int>(elapsed);
        if (remain <= 0) {
          out = editing_;
          return -1;
        }
      }
      unsigned char buf[64];
      const int n = wait_input(buf, static_cast<int>(sizeof(buf)), remain);
      if (n == 0) {
        out = editing_;
        return -1;
      }
      if (n < 0) {
        return 0;
      }
      int i = 0;
      while (i < n) {
        int used = 0;
        const std::uint16_t z = quendor::zscii_from_key(buf + i, n - i, used);
        if (used <= 0) {
          break;
        }
        i += used;
        if (z == 0) {
          continue;
        }
        if (line_terminator(z, terminators)) {
          terminator = z;
          out = editing_;
          if (z == 13) {
            editing_.clear();
            lower_.newline();
            lower_.flush();
            lower_.reset_column();
            std::fflush(stdout);
          }
          return 1;
        }
        if (z == 8) {
          if (!editing_.empty()) {
            editing_.pop_back();
            std::fputs("\b \b", stdout);
            std::fflush(stdout);
          }
          continue;
        }
        if (z >= 32 && z < 127) {
          editing_.push_back(static_cast<char>(z));
          lower_.put(std::string(1, static_cast<char>(z)));
          lower_.flush();
          std::fflush(stdout);
        }
      }
    }
  }
};

void usage(const char* argv0) {
  std::fprintf(stderr,
               "Usage: %s [--run] [--save-file PATH] [--no-save-prompt] [--line-status]\n"
               "          [--rng-seed N] <story-or-zblorb>\n"
               "  (default) load and print header smoke info\n"
               "  --run              execute until quit / need-input / error\n"
               "  --save-file PATH   default Quetzal path (also restore)\n"
               "  --no-save-prompt   use path without prompting\n"
               "  --line-status      scrolling status line (no fixed top bar)\n"
               "  --rng-seed N       predictable RNG seed |N| (0 reseeds from entropy)\n",
               argv0);
}

}  // namespace

int main(int argc, char** argv) {
  bool run = false;
  const char* path = nullptr;
  bool have_rng_seed = false;
  int rng_seed = 0;
  StdioHost host;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--run") {
      run = true;
    } else if (a == "--help" || a == "-h") {
      usage(argv[0]);
      return 0;
    } else if (a == "--no-save-prompt") {
      host.prompt_paths = false;
    } else if (a == "--line-status") {
      host.force_line_status = true;
    } else if (a == "--rng-seed" && i + 1 < argc) {
      have_rng_seed = true;
      rng_seed = std::atoi(argv[++i]);
    } else if (a == "--save-file" && i + 1 < argc) {
      host.save_path = argv[++i];
      host.restore_path = host.save_path;
    } else if (a[0] == '-') {
      std::fprintf(stderr, "unknown option: %s\n", a.c_str());
      usage(argv[0]);
      return 2;
    } else {
      path = argv[i];
    }
  }

  if (!path) {
    std::printf("quendor %s — thin Linux host (P3 Quetzal)\n", quendor::version());
    std::printf("Pass a story path to load. See docs/plan/ and docs/decisions/0001.\n");
    usage(argv[0]);
    return 0;
  }

  quendor::Vm vm(host);
  std::string err;
  if (!vm.load_file(path, &err)) {
    std::fprintf(stderr, "load failed: %s\n", err.c_str());
    return 1;
  }
  if (have_rng_seed) {
    vm.seed_random(rng_seed);
  }

  host.story_version_ = static_cast<int>(vm.header().version);
  if (static_cast<int>(vm.header().version) >= 4) {
    host.query_size();
    quendor::Vm::V4Header hdr = vm.v4_header();
    int lines = host.rows_;
    int width = host.cols_;
    if (lines < 1) {
      lines = 24;
    }
    if (lines > 254) {
      lines = 254;
    }
    if (width < 1) {
      width = 80;
    }
    if (width > 255) {
      width = 255;
    }
    hdr.screen_height_lines = static_cast<quendor::Byte>(lines);
    hdr.screen_width_chars = static_cast<quendor::Byte>(width);
    hdr.bold = true;
    hdr.italic = true;
    hdr.fixed_pitch = true;
    hdr.timed_input = true;
    if (static_cast<int>(vm.header().version) >= 5) {
      hdr.colours = true;
    }
    vm.set_v4_header(hdr);
    host.on_resize = [&vm](int rows, int cols) {
      auto next = vm.v4_header();
      int hlines = rows < 1 ? 24 : rows;
      int hcols = cols < 1 ? 80 : cols;
      if (hlines > 254) {
        hlines = 254;
      }
      if (hcols > 255) {
        hcols = 255;
      }
      next.screen_height_lines = static_cast<quendor::Byte>(hlines);
      next.screen_width_chars = static_cast<quendor::Byte>(hcols);
      vm.set_v4_header(next);
    };
  }

  const auto& h = vm.header();
  std::fprintf(stderr,
               "Loaded V%d release %u serial '%s' static=$%04x high=$%04x pc=$%04x\n",
               static_cast<int>(h.version), static_cast<unsigned>(h.release), h.serial,
               static_cast<unsigned>(h.static_memory), static_cast<unsigned>(h.high_memory),
               static_cast<unsigned>(h.initial_pc));

  if (!run) {
    try {
      if (h.object_table != 0) {
        const auto name_addr = vm.objects().short_name_addr(1);
        const std::string name =
            quendor::decode_ztext_string(vm.memory(), h, name_addr);
        std::fprintf(stderr, "Object 1 short name: \"%s\"\n", name.c_str());
      }
    } catch (...) {
    }
    return 0;
  }

  host.enter_screen();
  struct TermGuard {
    ~TermGuard() { restore_terminal_from_stdio(); }
  } guard;

  for (;;) {
    const auto st = vm.run();
    host.flush_text();
    std::fflush(stdout);
    if (st == quendor::RunState::NeedInput) {
      std::string line;
      if (!host.read_line(line)) {
        std::fprintf(stderr, "\n[stopped: EOF on input]\n");
        return 0;
      }
      if (!vm.provide_input(line)) {
        std::fprintf(stderr, "\n[error] provide_input failed\n");
        return 1;
      }
      continue;
    }
    switch (st) {
      case quendor::RunState::StoppedQuit:
        return 0;
      case quendor::RunState::StoppedError:
        std::fprintf(stderr, "\n[error] %s\n", vm.last_error().c_str());
        return 1;
      case quendor::RunState::Running:
        std::fprintf(stderr, "\n[stopped: instruction limit]\n");
        return 0;
      case quendor::RunState::NeedInput:
        break;
    }
    return 0;
  }
}
