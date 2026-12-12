#pragma once

// Word wrap for the Linux TUI lower window. The status line and any upper
// window stay outside this buffer. Escape and style sequences take no columns.
// Each UTF-8 code point (one ZSCII character) takes one column.

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "quendor/zscii_utf8.hpp"

namespace quendor {

// Streams lower-window text. Width is read again whenever a break is chosen.
class WordWrap {
 public:
  using WidthFn = std::function<int()>;
  using Sink = std::function<void(std::string_view)>;

  WordWrap(WidthFn width, Sink sink) : width_(std::move(width)), sink_(std::move(sink)) {}

  // One visible column. `utf8` is a single code point (one or more bytes).
  void put(std::string_view utf8) {
    if (utf8.empty()) {
      return;
    }
    const bool is_space = utf8.size() == 1 && utf8[0] == ' ';
    if (!make_room(is_space)) {
      return;
    }
    pending_.push_back(Piece{std::string(utf8), 1, is_space});
    pending_cols_ += 1;
    if (is_space) {
      last_space_ = static_cast<int>(pending_.size()) - 1;
    }
    if (utf8.size() == 1) {
      last_visible_ = static_cast<unsigned char>(utf8[0]);
    } else {
      last_visible_ = 0;
    }
    if (!buffered_) {
      flush();
    }
  }

  // Style, colour, or fixed-pitch switch. Emitted in place and not counted.
  void style(std::string_view sequence) {
    if (!sequence.empty()) {
      pending_.push_back(Piece{std::string(sequence), 0, false});
    }
  }

  void newline() {
    emit_pending();
    sink_newline();
  }

  // Send the partial line with no extra newline. The column is kept so a
  // following prompt space still lands on this line.
  void flush() {
    emit_pending();
    committed_ += flushed_cols_;
    flushed_cols_ = 0;
  }

  // buffer_mode. On holds a word so the line can break at a space.
  // Off emits each character as it arrives and hard-wraps at the width.
  void set_buffered(bool on) {
    if (!on) {
      flush();
    }
    buffered_ = on;
  }

  // The terminal moved to the next line (Enter). Forget this row's column.
  void reset_column() {
    pending_.clear();
    pending_cols_ = 0;
    committed_ = 0;
    flushed_cols_ = 0;
    last_space_ = -1;
  }

  [[nodiscard]] int last_visible() const { return last_visible_; }

 private:
  struct Piece {
    std::string bytes;
    int cols = 0;
    bool space = false;
  };

  [[nodiscard]] int width() const {
    const int w = width_ ? width_() : 80;
    return w < 1 ? 1 : w;
  }

  [[nodiscard]] int total() const { return committed_ + flushed_cols_ + pending_cols_; }

  void sink_bytes(std::string_view bytes) {
    if (!bytes.empty() && sink_) {
      sink_(bytes);
    }
  }

  void sink_newline() {
    sink_bytes("\n");
    committed_ = 0;
    flushed_cols_ = 0;
    last_visible_ = '\n';
  }

  void restore_last_visible() {
    for (auto it = pending_.rbegin(); it != pending_.rend(); ++it) {
      if (it->cols <= 0 || it->bytes.empty()) {
        continue;
      }
      last_visible_ = it->bytes.size() == 1 ? static_cast<unsigned char>(it->bytes[0]) : 0;
      return;
    }
  }

  void emit_pending() {
    for (const Piece& piece : pending_) {
      sink_bytes(piece.bytes);
      flushed_cols_ += piece.cols;
    }
    pending_.clear();
    pending_cols_ = 0;
    last_space_ = -1;
  }

  void recount() {
    pending_cols_ = 0;
    last_space_ = -1;
    for (std::size_t i = 0; i < pending_.size(); ++i) {
      pending_cols_ += pending_[i].cols;
      if (pending_[i].space) {
        last_space_ = static_cast<int>(i);
      }
    }
  }

  // Break at the last pending space whose column is still within the width.
  bool break_at_space() {
    const int w = width();
    int col = committed_ + flushed_cols_;
    int chosen = -1;
    for (int i = 0; i < static_cast<int>(pending_.size()); ++i) {
      const Piece& piece = pending_[static_cast<std::size_t>(i)];
      if (piece.space && col + piece.cols <= w) {
        chosen = i;
      }
      col += piece.cols;
    }
    if (chosen < 0) {
      return false;
    }
    bool any = committed_ + flushed_cols_ > 0;
    for (int i = 0; i < chosen; ++i) {
      sink_bytes(pending_[static_cast<std::size_t>(i)].bytes);
      any = true;
    }
    pending_.erase(pending_.begin(), pending_.begin() + chosen + 1);
    recount();
    if (any) {
      sink_newline();
      restore_last_visible();
    } else {
      committed_ = 0;
      flushed_cols_ = 0;
    }
    return true;
  }

  // The current word is longer than the width. Keep one width of columns.
  void hard_break() {
    int room = width() - committed_ - flushed_cols_;
    if (room <= 0) {
      emit_pending();
      if (committed_ + flushed_cols_ > 0) {
        sink_newline();
      }
      room = width();
    }
    int taken = 0;
    std::size_t i = 0;
    for (; i < pending_.size(); ++i) {
      const int cols = pending_[i].cols;
      if (cols > 0 && taken + cols > room) {
        break;
      }
      taken += cols;
    }
    if (i == 0 && !pending_.empty()) {
      i = 1;
    }
    bool any = false;
    for (std::size_t j = 0; j < i; ++j) {
      sink_bytes(pending_[j].bytes);
      any = true;
    }
    pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(i));
    recount();
    if (any || committed_ + flushed_cols_ > 0) {
      sink_newline();
      restore_last_visible();
    }
  }

  void reflow() {
    int guard = 0;
    while (total() > width() && guard++ < 10000) {
      const int before = total();
      if (!break_at_space()) {
        hard_break();
      }
      if (total() >= before) {
        break;
      }
    }
  }

  // False means the character was a wrapping space and has been consumed.
  bool make_room(bool is_space) {
    reflow();
    if (total() < width()) {
      return true;
    }
    if (is_space && last_visible_ == '>') {
      // The prompt space has to stay visible, on the next line if need be.
      emit_pending();
      sink_newline();
      return true;
    }
    if (is_space) {
      emit_pending();
      sink_newline();
      return false;
    }
    if (!break_at_space()) {
      emit_pending();
      sink_newline();
    }
    reflow();
    return true;
  }

  WidthFn width_;
  Sink sink_;
  std::vector<Piece> pending_;
  int pending_cols_ = 0;
  int committed_ = 0;
  int flushed_cols_ = 0;
  int last_space_ = -1;
  int last_visible_ = 0;
  bool buffered_ = true;
};

}  // namespace quendor
