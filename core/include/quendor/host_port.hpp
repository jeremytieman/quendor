#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace quendor {

/// Thin host adapter: display / input / files only. No VM logic.
class HostPort {
 public:
  virtual ~HostPort() = default;

  /// Print a single ZSCII character to the screen (stream 1). ZSCII 13 = newline.
  virtual void print_char(std::uint16_t zscii) = 0;

  virtual void print_string(const std::string& s) {
    for (unsigned char c : s) {
      print_char(static_cast<std::uint16_t>(c));
    }
  }

  /// V1-3 status line (left = location short name, right = score/turns or time).
  virtual void draw_status(const std::string& left, const std::string& right) {
    (void)left;
    (void)right;
  }

  /// Read one input line (no terminating CR). Return false on EOF / no input.
  /// Host is responsible for echoing typed characters to the screen if desired.
  virtual bool read_line(std::string& out) {
    (void)out;
    return false;
  }

  /// Line input with an optional timeout, in tenths of a second.
  /// `timeout_tenths` of 0 waits without a timeout.
  /// Returns 1 when `out` is a finished line, 0 on EOF or "ask later",
  /// and -1 when the timeout elapsed. On timeout `out` is the partial line.
  virtual int read_line_timed(std::string& out, int timeout_tenths) {
    (void)timeout_tenths;
    return read_line(out) ? 1 : 0;
  }

  /// One ZSCII key.
  /// Returns 1 and sets `zscii` for a real key, -1 when the timeout elapsed,
  /// and 0 on EOF. 0 is not a key and not "try again": the VM stops.
  /// Unrecognized input should be ignored by the host, which keeps waiting.
  virtual int read_key(std::uint16_t& zscii, int timeout_tenths) {
    (void)zscii;
    (void)timeout_tenths;
    return 0;
  }

  /// The timed routine returned false after printing. Put `partial` back
  /// on the input line. Default hosts that own the editor may ignore this.
  virtual void redraw_input(const std::string& partial) { (void)partial; }

  /// Version 5 line input already contains `existing` characters. Do not
  /// print them again; the game has. The player may delete back into them.
  virtual void begin_line(const std::string& existing) { (void)existing; }

  /// Line input that can end on newline or any code in `terminators`.
  /// `terminator` is the ZSCII code that ended the line (13 for Enter).
  /// Return values match `read_line_timed`: 1 finished, -1 timeout, 0 EOF
  /// or "ask later". 255 in `terminators` means every input-only key.
  virtual int read_line_terminated(std::string& out, std::uint16_t& terminator, int timeout_tenths,
                                   const std::vector<std::uint16_t>& terminators) {
    (void)terminators;
    terminator = 13;
    if (timeout_tenths <= 0) {
      return read_line(out) ? 1 : 0;
    }
    return read_line_timed(out, timeout_tenths);
  }

  /// Auxiliary file (extended save/restore with a table). `prompt` asks the
  /// player to confirm `name` when true. Return false on cancel or I/O failure.
  virtual bool save_auxiliary(const std::vector<std::uint8_t>& data, const std::string& name,
                              bool prompt) {
    (void)data;
    (void)name;
    (void)prompt;
    return false;
  }

  /// Read up to `max_bytes` from an auxiliary file. Return the count, or -1
  /// on failure. A count of 0 is an empty file, which the opcode reports as 0.
  virtual int restore_auxiliary(std::vector<std::uint8_t>& out, std::size_t max_bytes,
                                const std::string& name, bool prompt) {
    (void)out;
    (void)max_bytes;
    (void)name;
    (void)prompt;
    return -1;
  }

  /// V4 screen notifications. Defaults do nothing so a V3 host is unchanged.
  /// Coordinates are 1-based. `style` is the Z-machine bit set (1 reverse,
  /// 2 bold, 4 italic, 8 fixed). The upper window is fixed-pitch; the core
  /// ORs bit 8 into the style it sends while that window is selected.
  virtual void screen_split(int upper_lines) { (void)upper_lines; }
  virtual void screen_set_window(int window) { (void)window; }
  virtual void screen_set_cursor(int line, int column) {
    (void)line;
    (void)column;
  }
  virtual void screen_erase_window(int window) { (void)window; }
  virtual void screen_erase_line() {}
  virtual void screen_set_style(int style) { (void)style; }
  virtual void screen_set_buffer_mode(bool on) { (void)on; }

  /// Resolved colour numbers (2–15, or the header default). Version 5+.
  virtual void screen_set_colour(int foreground, int background) {
    (void)foreground;
    (void)background;
  }
  /// Font 1 normal, 3 character graphics, 4 fixed. Version 5+.
  virtual void screen_set_font(int font) { (void)font; }

  /// A Unicode scalar that is not a ZSCII code the core already printed.
  /// The default draws a question mark. One call is one screen column.
  virtual void print_unicode(std::uint16_t code) {
    (void)code;
    print_char(static_cast<std::uint16_t>('?'));
  }

  /// Transcript (output stream 2) - optional; default discards.
  virtual void transcript_char(std::uint16_t zscii) { (void)zscii; }

  /// Command script (output stream 4) - player input only.
  virtual void record_input_char(std::uint16_t zscii) { (void)zscii; }

  /// Quetzal save: write IFZS bytes. Return false if cancelled / I/O failure.
  virtual bool save_quetzal(const std::vector<std::uint8_t>& data) {
    (void)data;
    return false;
  }

  /// Quetzal restore: fill IFZS bytes. Return false if cancelled / I/O failure.
  virtual bool restore_quetzal(std::vector<std::uint8_t>& out) {
    (void)out;
    return false;
  }

  virtual void fatal(const std::string& message) { (void)message; }

  /// Non-fatal note (failed restore, and similar). Default discards.
  virtual void diagnostic(const std::string& message) { (void)message; }

  /// True when this host can play Blorb samples or music, or at least bleep.
  virtual bool sound_available() const { return false; }

  enum class SoundChannel { Sample, Music };
  enum class SoundFormat { Bleep, Aiff, Ogg, Mp3, Mod, Song, Unknown };

  struct SoundCommand {
    int number = 0;
    int effect = 2;     // 1 prepare, 2 start, 3 stop, 4 finish with
    int volume = 8;     // 1–8, or 255 for loudest
    int repeats = 1;    // total plays; 255 means forever
    SoundChannel channel = SoundChannel::Sample;
    SoundFormat format = SoundFormat::Unknown;
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
  };

  /// Prepare, start, stop, or unload a sound. Default ignores the request.
  virtual void sound_command(const SoundCommand& command) { (void)command; }
};

/// Collects printed text into a string (tests / headless).
class StringHost final : public HostPort {
 public:
  std::string buffer;
  std::string transcript;
  std::string input_script;
  std::string status_left;
  std::string status_right;
  std::vector<std::string> input_queue;
  std::size_t input_pos = 0;

  /// Scripted timed input. A timeout step appends `text` to the partial
  /// line and returns -1. A line step finishes that partial plus `text`.
  /// A key step returns `zscii`.
  struct InputStep {
    enum class Kind { Line, Key, Timeout };
    Kind kind = Kind::Line;
    std::string text;
    std::uint16_t zscii = 0;
    /// Line terminator. 0 means newline (13). A function key or arrow is kept.
    std::uint16_t terminator = 0;
  };
  std::vector<InputStep> input_steps;
  std::size_t input_step_pos = 0;
  std::string editing;

  struct ScreenNote {
    enum class Kind {
      Split,
      Window,
      Cursor,
      EraseWindow,
      EraseLine,
      Style,
      Buffer,
      Redraw,
      Colour,
      Font
    };
    Kind kind = Kind::Split;
    int a = 0;
    int b = 0;
    std::string text;
  };
  std::vector<ScreenNote> screen_notes;
  /// In-memory Quetzal slot for save/restore self-tests.
  std::vector<std::uint8_t> save_slot;
  bool save_ok = true;
  bool restore_ok = true;
  std::string primed_line;
  std::vector<std::pair<std::string, std::vector<std::uint8_t>>> aux_files;
  std::string diagnostics;
  bool sounds_enabled = false;
  std::vector<SoundCommand> sound_commands;
  std::vector<std::vector<std::uint8_t>> sound_payloads;

  void print_char(std::uint16_t zscii) override {
    if (zscii == 13) {
      buffer.push_back('\n');
    } else if (zscii >= 32 && zscii < 127) {
      buffer.push_back(static_cast<char>(zscii));
    } else if (zscii == 0) {
      // null: no effect
    } else {
      buffer.push_back('?');
    }
  }

  void draw_status(const std::string& left, const std::string& right) override {
    status_left = left;
    status_right = right;
  }

  bool read_line(std::string& out) override {
    if (input_pos >= input_queue.size()) {
      return false;
    }
    out = input_queue[input_pos++];
    return true;
  }

  int read_line_timed(std::string& out, int timeout_tenths) override {
    if (timeout_tenths <= 0) {
      return read_line(out) ? 1 : 0;
    }
    if (input_step_pos >= input_steps.size()) {
      return 0;
    }
    const InputStep step = input_steps[input_step_pos++];
    if (step.kind == InputStep::Kind::Timeout) {
      editing += step.text;
      out = editing;
      return -1;
    }
    if (step.kind == InputStep::Kind::Line) {
      out = editing + step.text;
      editing.clear();
      return 1;
    }
    return 0;
  }

  int read_key(std::uint16_t& zscii, int timeout_tenths) override {
    (void)timeout_tenths;
    if (input_step_pos >= input_steps.size()) {
      return 0;
    }
    const InputStep step = input_steps[input_step_pos++];
    if (step.kind == InputStep::Kind::Timeout) {
      return -1;
    }
    if (step.kind == InputStep::Kind::Key) {
      zscii = step.zscii;
      return 1;
    }
    return 0;
  }

  void redraw_input(const std::string& partial) override {
    editing = partial;
    ScreenNote note;
    note.kind = ScreenNote::Kind::Redraw;
    note.text = partial;
    screen_notes.push_back(note);
  }

  void begin_line(const std::string& existing) override {
    editing = existing;
    primed_line = existing;
  }

  int read_line_terminated(std::string& out, std::uint16_t& terminator, int timeout_tenths,
                           const std::vector<std::uint16_t>& terminators) override {
    (void)terminators;
    terminator = 13;
    const bool scripted = input_step_pos < input_steps.size();
    if (!scripted) {
      if (timeout_tenths <= 0) {
        return read_line(out) ? 1 : 0;
      }
      return 0;
    }
    const InputStep step = input_steps[input_step_pos++];
    if (step.kind == InputStep::Kind::Timeout) {
      editing += step.text;
      out = editing;
      return -1;
    }
    if (step.kind == InputStep::Kind::Line) {
      out = editing + step.text;
      if (step.terminator != 0) {
        terminator = step.terminator;
      }
      editing.clear();
      return 1;
    }
    return 0;
  }

  void screen_set_colour(int foreground, int background) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::Colour;
    note.a = foreground;
    note.b = background;
    screen_notes.push_back(note);
  }

  void screen_set_font(int font) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::Font;
    note.a = font;
    screen_notes.push_back(note);
  }

  void print_unicode(std::uint16_t code) override {
    if (code >= 32 && code < 127) {
      buffer.push_back(static_cast<char>(code));
    } else if (code != 0) {
      buffer.push_back('?');
    }
  }

  bool save_auxiliary(const std::vector<std::uint8_t>& data, const std::string& name,
                      bool prompt) override {
    (void)prompt;
    if (!save_ok) {
      return false;
    }
    for (auto& file : aux_files) {
      if (file.first == name) {
        file.second = data;
        return true;
      }
    }
    aux_files.push_back({name, data});
    return true;
  }

  int restore_auxiliary(std::vector<std::uint8_t>& out, std::size_t max_bytes,
                        const std::string& name, bool prompt) override {
    (void)prompt;
    if (!restore_ok) {
      return -1;
    }
    for (const auto& file : aux_files) {
      if (file.first != name) {
        continue;
      }
      const std::size_t n = file.second.size() < max_bytes ? file.second.size() : max_bytes;
      out.assign(file.second.begin(), file.second.begin() + static_cast<std::ptrdiff_t>(n));
      return static_cast<int>(n);
    }
    return -1;
  }

  void screen_split(int upper_lines) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::Split;
    note.a = upper_lines;
    screen_notes.push_back(note);
  }

  void screen_set_window(int window) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::Window;
    note.a = window;
    screen_notes.push_back(note);
  }

  void screen_set_cursor(int line, int column) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::Cursor;
    note.a = line;
    note.b = column;
    screen_notes.push_back(note);
  }

  void screen_erase_window(int window) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::EraseWindow;
    note.a = window;
    screen_notes.push_back(note);
  }

  void screen_erase_line() override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::EraseLine;
    screen_notes.push_back(note);
  }

  void screen_set_style(int style) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::Style;
    note.a = style;
    screen_notes.push_back(note);
  }

  void screen_set_buffer_mode(bool on) override {
    ScreenNote note;
    note.kind = ScreenNote::Kind::Buffer;
    note.a = on ? 1 : 0;
    screen_notes.push_back(note);
  }

  void transcript_char(std::uint16_t zscii) override {
    if (zscii == 13) {
      transcript.push_back('\n');
    } else if (zscii >= 32 && zscii < 127) {
      transcript.push_back(static_cast<char>(zscii));
    }
  }

  void record_input_char(std::uint16_t zscii) override {
    if (zscii == 13) {
      input_script.push_back('\n');
    } else if (zscii >= 32 && zscii < 127) {
      input_script.push_back(static_cast<char>(zscii));
    }
  }

  bool save_quetzal(const std::vector<std::uint8_t>& data) override {
    if (!save_ok) {
      return false;
    }
    save_slot = data;
    return true;
  }

  bool restore_quetzal(std::vector<std::uint8_t>& out) override {
    if (!restore_ok || save_slot.empty()) {
      return false;
    }
    out = save_slot;
    return true;
  }

  void fatal(const std::string& message) override {
    buffer += "\n[fatal] ";
    buffer += message;
    buffer.push_back('\n');
  }

  void diagnostic(const std::string& message) override {
    if (!diagnostics.empty()) {
      diagnostics.push_back('\n');
    }
    diagnostics += message;
  }

  bool sound_available() const override { return sounds_enabled; }

  void sound_command(const SoundCommand& command) override {
    SoundCommand stored = command;
    if (command.data != nullptr && command.size > 0) {
      sound_payloads.emplace_back(command.data, command.data + command.size);
      stored.data = sound_payloads.back().data();
      stored.size = sound_payloads.back().size();
    } else {
      stored.data = nullptr;
      stored.size = 0;
    }
    sound_commands.push_back(stored);
  }
};

}  // namespace quendor
