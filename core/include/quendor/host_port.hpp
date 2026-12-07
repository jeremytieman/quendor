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
  /// In-memory Quetzal slot for save/restore self-tests.
  std::vector<std::uint8_t> save_slot;
  bool save_ok = true;
  bool restore_ok = true;
  std::string diagnostics;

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
};

}  // namespace quendor
