#include "android_host.hpp"

#include "quendor/zscii_utf8.hpp"

namespace quendor {

void AndroidHost::print_char(std::uint16_t zscii) {
  if (zscii == 0) {
    return;
  }
  std::lock_guard<std::mutex> lock(mu_);
  if (zscii == 13) {
    text_.push_back('\n');
    return;
  }
  text_ += zscii_to_utf8(zscii);
}

void AndroidHost::draw_status(const std::string& left, const std::string& right) {
  std::lock_guard<std::mutex> lock(mu_);
  status_left_ = left;
  status_right_ = right;
}

bool AndroidHost::read_line(std::string& out) {
  out.clear();
  // The activity supplies the line later through Vm::provide_input.
  return false;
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
  std::string out;
  out.swap(text_);
  return out;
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

}  // namespace quendor
