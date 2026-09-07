#pragma once

#include <cstdint>
#include <string>

namespace quendor {

/// Thin host adapter: display / input / files only. No VM logic.
class HostPort {
 public:
  virtual ~HostPort() = default;

  virtual void print_char(std::uint16_t zscii) = 0;

  virtual void print_string(const std::string& s) {
    for (unsigned char c : s) {
      print_char(static_cast<std::uint16_t>(c));
    }
  }

  virtual void fatal(const std::string& message) { (void)message; }
};

class StringHost final : public HostPort {
 public:
  std::string buffer;

  void print_char(std::uint16_t zscii) override {
    if (zscii == 13) {
      buffer.push_back('\n');
    } else if (zscii >= 32 && zscii < 127) {
      buffer.push_back(static_cast<char>(zscii));
    } else if (zscii == 0) {
    } else {
      buffer.push_back('?');
    }
  }

  void fatal(const std::string& message) override {
    buffer += "\n[fatal] ";
    buffer += message;
    buffer.push_back('\n');
  }
};

}  // namespace quendor
