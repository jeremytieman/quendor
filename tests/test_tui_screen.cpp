#include "fixture_v3.hpp"
#include "fixture_v4.hpp"
#include "keys.hpp"
#include "word_wrap.hpp"

#include "quendor/font3.hpp"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

int g_fail = 0;

void expect(bool cond, const char* msg) {
  if (!cond) {
    std::fprintf(stderr, "FAIL: %s\n", msg);
    ++g_fail;
  } else {
    std::printf("ok: %s\n", msg);
  }
}

int count_sub(const std::string& hay, const char* needle) {
  int n = 0;
  const std::size_t len = std::strlen(needle);
  for (std::size_t i = 0; i + len <= hay.size(); ++i) {
    if (std::memcmp(hay.data() + i, needle, len) == 0) {
      ++n;
    }
  }
  return n;
}

bool write_story(const std::vector<quendor::Byte>& bytes, char* path_template) {
  const int fd = ::mkstemp(path_template);
  if (fd < 0) {
    return false;
  }
  const ssize_t n =
      ::write(fd, bytes.data(), bytes.size());
  ::close(fd);
  return n == static_cast<ssize_t>(bytes.size());
}

bool open_pty(int* master, int* slave) {
  *master = ::posix_openpt(O_RDWR | O_NOCTTY);
  if (*master < 0) {
    return false;
  }
  if (::grantpt(*master) != 0 || ::unlockpt(*master) != 0) {
    ::close(*master);
    return false;
  }
  const char* name = ::ptsname(*master);
  if (name == nullptr) {
    ::close(*master);
    return false;
  }
  *slave = ::open(name, O_RDWR | O_NOCTTY);
  if (*slave < 0) {
    ::close(*master);
    return false;
  }
  struct winsize ws;
  std::memset(&ws, 0, sizeof(ws));
  ws.ws_row = 24;
  ws.ws_col = 80;
  ::ioctl(*slave, TIOCSWINSZ, &ws);
  return true;
}

// Captures the child's combined terminal output. Optional signal is delivered
// after the alternate screen is up and the child is still running.
std::string run_tui(const char* const* argv, int signal_after_enter, int* status_out) {
  int master = -1;
  int slave = -1;
  if (!open_pty(&master, &slave)) {
    if (status_out) {
      *status_out = -1;
    }
    return {};
  }
  const pid_t pid = ::fork();
  if (pid < 0) {
    ::close(master);
    ::close(slave);
    if (status_out) {
      *status_out = -1;
    }
    return {};
  }
  if (pid == 0) {
    ::close(master);
    ::setsid();
    ::ioctl(slave, TIOCSCTTY, 0);
    ::dup2(slave, STDIN_FILENO);
    ::dup2(slave, STDOUT_FILENO);
    ::dup2(slave, STDERR_FILENO);
    if (slave > STDERR_FILENO) {
      ::close(slave);
    }
    ::execv(argv[0], const_cast<char* const*>(argv));
    _exit(127);
  }
  ::close(slave);

  const int flags = ::fcntl(master, F_GETFL, 0);
  ::fcntl(master, F_SETFL, flags | O_NONBLOCK);

  std::string out;
  int status = -1;
  bool signaled = false;
  bool saw_enter = false;
  auto entered_at = std::chrono::steady_clock::time_point{};
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < deadline) {
    int st = 0;
    const pid_t w = ::waitpid(pid, &st, WNOHANG);
    struct pollfd pfd;
    std::memset(&pfd, 0, sizeof(pfd));
    pfd.fd = master;
    pfd.events = POLLIN;
    const int pr = ::poll(&pfd, 1, 50);
    if (pr > 0) {
      char buf[2048];
      for (;;) {
        const ssize_t n = ::read(master, buf, sizeof(buf));
        if (n > 0) {
          out.append(buf, buf + n);
        } else {
          break;
        }
      }
    }
    if (w == pid) {
      status = st;
      break;
    }
    if (!saw_enter && out.find("\033[?1049h") != std::string::npos &&
        out.find("\033[2;24r") != std::string::npos) {
      saw_enter = true;
      entered_at = std::chrono::steady_clock::now();
    }
    // Handlers are installed just after the enter sequence is flushed.
    if (signal_after_enter != 0 && !signaled && saw_enter &&
        std::chrono::steady_clock::now() - entered_at > std::chrono::milliseconds(200)) {
      ::kill(pid, signal_after_enter);
      signaled = true;
    }
  }
  if (status == -1) {
    ::kill(pid, SIGKILL);
    ::waitpid(pid, &status, 0);
  }
  // Drain whatever the teardown wrote as the process died.
  for (;;) {
    char buf[2048];
    const ssize_t n = ::read(master, buf, sizeof(buf));
    if (n > 0) {
      out.append(buf, buf + n);
    } else {
      break;
    }
  }
  ::close(master);
  if (status_out) {
    *status_out = status;
  }
  return out;
}

// Shrink the terminal while the story is waiting for a line, then send Enter.
std::string run_tui_shrink(const char* const* argv, int* status_out) {
  int master = -1;
  int slave = -1;
  if (!open_pty(&master, &slave)) {
    if (status_out) {
      *status_out = -1;
    }
    return {};
  }
  const pid_t pid = ::fork();
  if (pid < 0) {
    ::close(master);
    ::close(slave);
    if (status_out) {
      *status_out = -1;
    }
    return {};
  }
  if (pid == 0) {
    ::close(master);
    ::setsid();
    ::ioctl(slave, TIOCSCTTY, 0);
    ::dup2(slave, STDIN_FILENO);
    ::dup2(slave, STDOUT_FILENO);
    ::dup2(slave, STDERR_FILENO);
    if (slave > STDERR_FILENO) {
      ::close(slave);
    }
    ::execv(argv[0], const_cast<char* const*>(argv));
    _exit(127);
  }
  ::close(slave);
  const int flags = ::fcntl(master, F_GETFL, 0);
  ::fcntl(master, F_SETFL, flags | O_NONBLOCK);

  std::string out;
  int status = -1;
  bool shrunk = false;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < deadline) {
    int st = 0;
    const pid_t w = ::waitpid(pid, &st, WNOHANG);
    char buf[2048];
    const ssize_t n = ::read(master, buf, sizeof(buf));
    if (n > 0) {
      out.append(buf, buf + n);
    }
    if (!shrunk && out.find("\033[0;1mH") != std::string::npos) {
      struct winsize ws;
      std::memset(&ws, 0, sizeof(ws));
      ws.ws_row = 24;
      ws.ws_col = 20;
      ::ioctl(master, TIOCSWINSZ, &ws);
      ::kill(pid, SIGWINCH);
      const char enter = '\n';
      ::write(master, &enter, 1);
      shrunk = true;
    }
    if (w == pid) {
      status = st;
      break;
    }
    struct pollfd pfd;
    std::memset(&pfd, 0, sizeof(pfd));
    pfd.fd = master;
    pfd.events = POLLIN;
    ::poll(&pfd, 1, 30);
  }
  if (status == -1) {
    ::kill(pid, SIGKILL);
    ::waitpid(pid, &status, 0);
  }
  for (;;) {
    char buf[2048];
    const ssize_t n = ::read(master, buf, sizeof(buf));
    if (n > 0) {
      out.append(buf, buf + n);
    } else {
      break;
    }
  }
  ::close(master);
  if (status_out) {
    *status_out = status;
  }
  return out;
}

}  // namespace

void feed(quendor::WordWrap& wrap, const std::string& text) {
  for (std::size_t i = 0; i < text.size();) {
    const auto c = static_cast<unsigned char>(text[i]);
    if (c == '\n') {
      wrap.newline();
      ++i;
      continue;
    }
    std::size_t n = 1;
    if ((c & 0xE0) == 0xC0) {
      n = 2;
    } else if ((c & 0xF0) == 0xE0) {
      n = 3;
    } else if ((c & 0xF8) == 0xF0) {
      n = 4;
    }
    if (i + n > text.size()) {
      n = text.size() - i;
    }
    wrap.put(std::string_view(text).substr(i, n));
    i += n;
  }
}

int run_tui_screen_tests() {
  {
    std::string out;
    int width = 10;
    quendor::WordWrap wrap([&] { return width; }, [&](std::string_view s) { out.append(s); });
    feed(wrap, "hello world");
    wrap.newline();
    expect(out == "hello\nworld\n", "wrap at the last space before the width");

    out.clear();
    width = 4;
    feed(wrap, "abcdefghij");
    wrap.newline();
    expect(out == "abcd\nefgh\nij\n", "a word longer than the width is hard-broken");

    out.clear();
    width = 20;
    feed(wrap, "one two\nthree");
    wrap.newline();
    expect(out == "one two\nthree\n", "explicit newlines are kept");

    out.clear();
    width = 40;
    int reads = 0;
    quendor::WordWrap live(
        [&] {
          ++reads;
          return width;
        },
        [&](std::string_view s) { out.append(s); });
    feed(live, "hello ");
    const int before = reads;
    width = 8;
    feed(live, "world!");
    live.newline();
    expect(before > 0 && reads > before, "width is read again when the line wraps");
    expect(out == "hello\nworld!\n", "a narrower width takes effect before the next word");

    out.clear();
    width = 40;
    quendor::WordWrap prompt([&] { return width; }, [&](std::string_view s) { out.append(s); });
    feed(prompt, "What now?>");
    prompt.flush();
    expect(prompt.last_visible() == '>', "flush leaves the prompt character visible");
    if (prompt.last_visible() == '>') {
      prompt.put(" ");
      prompt.flush();
    }
    expect(out == "What now?> ", "prompt space follows >");
    prompt.reset_column();
    out.clear();
    width = 10;
    feed(prompt, "abcdefghij klmnop");
    prompt.newline();
    expect(out == "abcdefghij\nklmnop\n", "input ends the line so the next text starts at column 0");

    out.clear();
    width = 8;
    quendor::WordWrap styled([&] { return width; }, [&](std::string_view s) { out.append(s); });
    feed(styled, "Hello ");
    styled.style("\033[1m");
    feed(styled, "world");
    styled.style("\033[11m");
    feed(styled, "s");
    styled.newline();
    expect(out == "Hello\n\033[1mworld\033[11ms\n", "style and fixed-width stay mid-line and take no columns");

    out.clear();
    width = 3;
    quendor::WordWrap utf([&] { return width; }, [&](std::string_view s) { out.append(s); });
    utf.put("a");
    utf.put(quendor::zscii_to_utf8(155));
    utf.put("b");
    utf.put("c");
    utf.newline();
    const std::string ae = quendor::zscii_to_utf8(155);
    expect(ae.size() == 2, "ZSCII a-diaeresis is two UTF-8 bytes");
    expect(out == "a" + ae + "b\nc\n", "a multibyte character counts as one column");

    out.clear();
    width = 10;
    quendor::WordWrap raw([&] { return width; }, [&](std::string_view s) { out.append(s); });
    raw.set_buffered(false);
    feed(raw, "hello world");
    raw.newline();
    expect(out == "hello worl\nd\n", "buffer_mode off hard-wraps at the width");
  }

  {
    int used = 0;
    const unsigned char up[] = {27, '[', 'A'};
    expect(quendor::zscii_from_key(up, 3, used) == 129 && used == 3, "cursor up is ZSCII 129");
    const unsigned char cr[] = {'\r'};
    expect(quendor::zscii_from_key(cr, 1, used) == 13 && used == 1, "CR is ZSCII 13");
    const unsigned char del[] = {127};
    expect(quendor::zscii_from_key(del, 1, used) == 8, "DEL is ZSCII delete");
    const unsigned char aye[] = {'A'};
    expect(quendor::zscii_from_key(aye, 1, used) == 'A', "a letter is itself");
    expect(std::string(quendor::ansi_text_style(0)) == "\033[0m", "roman style resets");
    expect(std::string(quendor::ansi_text_style(2)) == "\033[0;1m", "bold style");
    expect(std::string(quendor::ansi_text_style(1 | 4)) == "\033[0;3;7m", "italic reverse combines");
    const unsigned char f1_ss3[] = {27, 'O', 'P'};
    expect(quendor::zscii_from_key(f1_ss3, 3, used) == 133 && used == 3, "SS3 F1 is ZSCII 133");
    const unsigned char f5[] = {27, '[', '1', '5', '~'};
    expect(quendor::zscii_from_key(f5, 5, used) == 137 && used == 5, "CSI F5 is ZSCII 137");
    const unsigned char f12[] = {27, '[', '2', '4', '~'};
    expect(quendor::zscii_from_key(f12, 5, used) == 144 && used == 5, "CSI F12 is ZSCII 144");
    const unsigned char bare[] = {27};
    expect(quendor::zscii_from_key(bare, 1, used) == 27 && used == 1, "bare ESC stays ZSCII 27");
    const unsigned char unknown[] = {27, '[', 'Z'};
    expect(quendor::zscii_from_key(unknown, 3, used) == 0 && used == 3, "unknown CSI is consumed");
    expect(quendor::ansi_sgr(0, 0, 0) == "\033[0m", "no colour leaves the style reset");
    expect(quendor::ansi_sgr(2, 9, 2) == "\033[0;1;37;40m", "bold white on black");
    expect(quendor::font3_code(32) == 0x20, "font 3 space stays a space");
    expect(quendor::font3_code(33) == 0x2190, "font 3 exclamation is a left arrow");
    expect(quendor::font3_code(38) == 0x2500, "font 3 ampersand is a horizontal line");
    expect(quendor::font3_code(54) == 0x2588, "font 3 six is a full block");
    expect(quendor::font3_utf8(33) == quendor::utf8_of(0x2190), "font 3 arrow is one UTF-8 character");
  }

#ifdef QUENDOR_TUI_PATH
  constexpr const char* kEnter = "\033[?1049h\033[2J\033[H\033[2;24r\033[2;1H";
  constexpr const char* kTeardown = "\033[r\033[0m\033[?25h\033[?1049l";

  char hello_path[] = "/tmp/quendor-hello-XXXXXX";
  char sread_path[] = "/tmp/quendor-sread-XXXXXX";
  expect(write_story(quendor::test::make_hello_v3(), hello_path), "write hello story");
  expect(write_story(quendor::test::make_sread_v3(), sread_path), "write sread story");

  {
    const char* argv[] = {QUENDOR_TUI_PATH, "--run", "--no-save-prompt", hello_path, nullptr};
    int status = -1;
    const std::string out = run_tui(argv, 0, &status);
    expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "fullscreen hello exits 0");
    expect(out.find(kEnter) != std::string::npos, "enter sequence is alt screen, clear, scroll region");
    expect(out.size() >= std::strlen(kTeardown) &&
               out.compare(out.size() - std::strlen(kTeardown), std::strlen(kTeardown), kTeardown) == 0,
           "teardown is region, attributes, cursor, alt screen");
    expect(count_sub(out, "\033[?1049h") == 1, "alternate screen entered once");
    expect(count_sub(out, "\033[?1049l") == 1, "alternate screen left once");
    expect(count_sub(out, "\033[?25h") == 1, "cursor restored once");
    expect(out.find("Hello") != std::string::npos, "story text reached the screen");
    if (out.find(kEnter) == std::string::npos ||
        out.find(kTeardown) == std::string::npos) {
      std::fprintf(stderr, "  captured (%zu bytes)\n", out.size());
    }
  }

  {
    const char* argv[] = {QUENDOR_TUI_PATH, "--run", "--no-save-prompt", sread_path, nullptr};
    int status = -1;
    const std::string out = run_tui(argv, SIGINT, &status);
    expect(WIFSIGNALED(status) && WTERMSIG(status) == SIGINT, "SIGINT kills the process");
    expect(out.find(kEnter) != std::string::npos, "SIGINT path entered the alternate screen");
    expect(count_sub(out, kTeardown) == 1, "SIGINT teardown runs exactly once");
    expect(out.size() >= std::strlen(kTeardown) &&
               out.compare(out.size() - std::strlen(kTeardown), std::strlen(kTeardown), kTeardown) == 0,
           "SIGINT teardown sequence is exact");
  }

  {
    const char* argv[] = {QUENDOR_TUI_PATH, "--run",        "--no-save-prompt",
                          "--line-status",  hello_path, nullptr};
    int status = -1;
    const std::string out = run_tui(argv, 0, &status);
    expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "line mode hello exits 0");
    expect(out.find("\033[?1049h") == std::string::npos, "line mode does not enter alt screen");
    expect(out.find("\033[?1049l") == std::string::npos, "line mode does not leave alt screen");
    expect(out.find("\033[2J") == std::string::npos, "line mode does not clear the screen");
    expect(out.find("Hello") != std::string::npos, "line mode still prints the story");
  }

  ::unlink(hello_path);
  ::unlink(sread_path);

  {
    quendor::test::V4Story story(0x0A00, 0x0600, 0x0700);
    story.at(0x0700);
    story.var_op(10, {quendor::test::V4Operand{1, 1}});
    story.var_op(11, {quendor::test::V4Operand{1, 1}});
    story.var_op(15, {quendor::test::V4Operand{1, 1}, quendor::test::V4Operand{1, 1}});
    story.var_op(17, {quendor::test::V4Operand{1, 2}});
    story.var_op(5, {quendor::test::V4Operand{1, 'H'}});
    story.var_op(5, {quendor::test::V4Operand{1, 'i'}});
    story.var_op(11, {quendor::test::V4Operand{1, 0}});
    story.var_op(5, {quendor::test::V4Operand{1, 'L'}});
    story.op0(10);
    char path[] = "/tmp/quendor-v4-screen-XXXXXX";
    expect(write_story(story.finish(), path), "write V4 screen story");
    const char* argv[] = {QUENDOR_TUI_PATH, "--run", "--no-save-prompt", path, nullptr};
    int status = -1;
    const std::string out = run_tui(argv, 0, &status);
    expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "V4 screen story exits 0");
    expect(out.find("\033[1;24r\033[24;1H") != std::string::npos,
           "V4 screen starts with no status row");
    expect(out.find("\033[2;1H") == std::string::npos, "V4 does not home the V3 transcript cursor");
    expect(out.find("\033[0;1mH") != std::string::npos, "V4 upper window shows bold H");
    expect(out.find("\033[0;1mi") != std::string::npos, "V4 upper window shows bold i");
    expect(out.find("\033[0;1mL") != std::string::npos, "V4 lower window shows L");
    ::unlink(path);
  }

  {
    quendor::test::V4Story story(0x0A00, 0x0600, 0x0700);
    story.routine_header(0x0800, 0);
    story.op0(0);
    story.at(0x0700);
    story.var_op(22, {quendor::test::V4Operand{1, 1}, quendor::test::V4Operand{1, 2},
                      quendor::test::V4Operand{0, 0x0200}},
                 0x10);
    story.var_op(5, {quendor::test::V4Operand{1, 'T'}});
    story.op0(10);
    char path[] = "/tmp/quendor-v4-timed-XXXXXX";
    expect(write_story(story.finish(), path), "write V4 timed story");
    const char* argv[] = {QUENDOR_TUI_PATH, "--run", "--no-save-prompt", path, nullptr};
    int status = -1;
    const std::string out = run_tui(argv, 0, &status);
    expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "V4 timed read_char exits 0");
    expect(out.find('T') != std::string::npos, "V4 timeout routine lets the story continue");
    ::unlink(path);
  }

  {
    quendor::test::V4Story story(0x0A00, 0x0600, 0x0700);
    story.at(0x0700);
    story.var_op(10, {quendor::test::V4Operand{1, 1}});
    story.var_op(11, {quendor::test::V4Operand{1, 1}});
    story.var_op(15, {quendor::test::V4Operand{1, 1}, quendor::test::V4Operand{1, 1}});
    story.var_op(17, {quendor::test::V4Operand{1, 2}});
    story.var_op(5, {quendor::test::V4Operand{1, 'H'}});
    story.var_op(11, {quendor::test::V4Operand{1, 0}});
    story.var_op(4, {quendor::test::V4Operand{0, quendor::test::V4Story::kText},
                     quendor::test::V4Operand{0, quendor::test::V4Story::kParse}});
    story.op0(10);
    char path[] = "/tmp/quendor-v4-shrink-XXXXXX";
    expect(write_story(story.finish(), path), "write V4 shrink story");
    const char* argv[] = {QUENDOR_TUI_PATH, "--run", "--no-save-prompt", path, nullptr};
    int status = -1;
    const std::string out = run_tui_shrink(argv, &status);
    expect(WIFEXITED(status) && WEXITSTATUS(status) == 0, "shrinking the window still exits 0");
    expect(out.find("\033[0;1mH") != std::string::npos, "the upper window survives the shrink");
    ::unlink(path);
  }
#else
  std::printf("ok: tui screen tests skipped (no tui binary)\n");
#endif
  return g_fail;
}
