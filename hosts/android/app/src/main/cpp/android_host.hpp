#pragma once

// Thin HostPort for the Android text host. Display and file I/O only.
// The Z-machine stays in quendor-core. read_line returns false so the
// caller can collect a line on the UI thread and pass it to Vm::provide_input.

#include "quendor/host_port.hpp"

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

  void print_char(std::uint16_t zscii) override;
  void draw_status(const std::string& left, const std::string& right) override;
  bool read_line(std::string& out) override;
  void transcript_char(std::uint16_t zscii) override;
  void record_input_char(std::uint16_t zscii) override;
  bool save_quetzal(const std::vector<std::uint8_t>& data) override;
  bool restore_quetzal(std::vector<std::uint8_t>& out) override;
  void fatal(const std::string& message) override;
  void diagnostic(const std::string& message) override;

  [[nodiscard]] std::string take_text();
  [[nodiscard]] std::string status_left() const;
  [[nodiscard]] std::string status_right() const;
  [[nodiscard]] std::string take_diagnostics();
  [[nodiscard]] std::string fatal_message() const;

 private:
  mutable std::mutex mu_;
  std::string text_;
  std::string status_left_;
  std::string status_right_;
  std::string diagnostics_;
  std::string fatal_;
};

}  // namespace quendor
