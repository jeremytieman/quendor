#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "quendor/host_port.hpp"
#include "quendor/text.hpp"
#include "quendor/version.hpp"
#include "quendor/vm.hpp"

namespace {

volatile sig_atomic_t g_winch_pending = 0;
volatile sig_atomic_t g_term_dirty = 0;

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

std::string fit_left(const std::string& left, int room) {
  if (room <= 0) {
    return {};
  }
  if (static_cast<int>(left.size()) <= room) {
    return left;
  }
  if (room <= 3) {
    return left.substr(0, static_cast<std::size_t>(room));
  }
  const int keep = room - 3;
  int brk = -1;
  for (int i = keep - 1; i >= 0; --i) {
    if (left[static_cast<std::size_t>(i)] == ' ') {
      brk = i;
      break;
    }
  }
  std::string out = (brk > 0) ? left.substr(0, static_cast<std::size_t>(brk))
                              : left.substr(0, static_cast<std::size_t>(keep));
  out += "...";
  if (static_cast<int>(out.size()) > room) {
    out.resize(static_cast<std::size_t>(room));
  }
  return out;
}

// Whole row, location on the left, score/time block flush right.
// At least 8 columns are held for the right block when the row is wide enough.
std::string format_status_line(const std::string& left, const std::string& right, int cols) {
  if (cols < 1) {
    return {};
  }
  std::string line(static_cast<std::size_t>(cols), ' ');
  int rsz = static_cast<int>(right.size());
  if (rsz > cols) {
    rsz = cols;
  }
  const int rpos = cols - rsz;
  for (int i = 0; i < rsz; ++i) {
    line[static_cast<std::size_t>(rpos + i)] = right[static_cast<std::size_t>(i)];
  }
  int reserve = static_cast<int>(right.size());
  if (reserve < 8) {
    reserve = 8;
  }
  if (reserve > cols) {
    reserve = cols;
  }
  int left_room = cols - reserve;
  if (left_room > 0) {
    --left_room;
  }
  if (left_room < 0) {
    left_room = 0;
  }
  const std::string fitted = fit_left(left, left_room);
  for (int i = 0; i < static_cast<int>(fitted.size()) && i < cols; ++i) {
    line[static_cast<std::size_t>(i)] = fitted[static_cast<std::size_t>(i)];
  }
  return line;
}

class StdioHost final : public quendor::HostPort {
 public:
  std::string save_path = "quendor.sav";
  std::string restore_path = "quendor.sav";
  bool prompt_paths = true;
  bool force_line_status = false;
  bool screen_mode_ = false;
  int rows_ = 24;
  int cols_ = 80;
  int last_out_ = 0;
  std::string status_left_;
  std::string status_right_;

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
    const std::string line = format_status_line(status_left_, status_right_, cols_);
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
    // Alternate screen, clear it, then the scroll region under a fixed status row.
    std::fprintf(stdout, "\033[?1049h\033[2J\033[H\033[%d;%dr\033[2;1H", 2, rows_);
    std::fflush(stdout);
    paint_status();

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

  void note_output(int ch) {
    if (ch != 0) {
      last_out_ = ch;
    }
  }

  void print_char(std::uint16_t zscii) override {
    note_resize();
    if (zscii == 13) {
      std::fputc('\n', stdout);
      note_output('\n');
    } else if (zscii >= 32 && zscii < 127) {
      std::fputc(static_cast<int>(zscii), stdout);
      note_output(static_cast<int>(zscii));
    } else if (zscii != 0) {
      std::fputc('?', stdout);
      note_output('?');
    }
  }

  void draw_status(const std::string& left, const std::string& right) override {
    status_left_ = left;
    status_right_ = right;
    if (!screen_mode_) {
      std::fprintf(stderr, "\r\033[7m %-40.40s %8s \033[0m\n", left.c_str(), right.c_str());
      return;
    }
    note_resize();
    paint_status();
  }

  void prompt_space() {
    // Games often print ">" with no trailing space. Don't add one if they already did.
    if (last_out_ == '>') {
      std::fputc(' ', stdout);
      last_out_ = ' ';
    }
  }

  bool read_line(std::string& out) override {
    out.clear();
    note_resize();
    prompt_space();
    std::fflush(stdout);
    if (!screen_mode_) {
      if (!std::getline(std::cin, out)) {
        return false;
      }
      return true;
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
        return false;
      }
      const ssize_t n = ::read(STDIN_FILENO, buf, sizeof(buf));
      if (n < 0) {
        if (errno == EINTR) {
          continue;
        }
        return false;
      }
      if (n == 0) {
        if (acc.empty()) {
          return false;
        }
        out = std::move(acc);
        return true;
      }
      for (ssize_t i = 0; i < n; ++i) {
        const char ch = buf[i];
        if (ch == '\n') {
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
    screen_mode_ = false;
    restore_terminal_from_stdio();
    std::fprintf(stderr, "quendor: fatal: %s\n", message.c_str());
  }

  void diagnostic(const std::string& message) override {
    if (screen_mode_) {
      std::fprintf(stdout, "\n[%s]\n", message.c_str());
      std::fflush(stdout);
      last_out_ = '\n';
    } else {
      std::fprintf(stderr, "quendor: %s\n", message.c_str());
    }
  }
};

void usage(const char* argv0) {
  std::fprintf(stderr,
               "Usage: %s [--run] [--save-file PATH] [--no-save-prompt] [--line-status]\n"
               "          [--rng-seed N] <story>\n"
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
