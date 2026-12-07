#pragma once

// Word wrap for the Linux TUI lower window. The status line and any upper
// window stay outside this buffer. Escape and style sequences take no columns.
// Each UTF-8 code point (one ZSCII character) takes one column.

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace quendor {

// Standards Document Table 1, ZSCII 155..223. Values are Unicode hex.
inline constexpr std::uint16_t kZasciiExtra[] = {
    0x00E4, 0x00F6, 0x00FC, 0x00C4, 0x00D6, 0x00DC, 0x00DF, 0x00BB, 0x00AB, 0x00EB,
    0x00EF, 0x00FF, 0x00CB, 0x00CF, 0x00E1, 0x00E9, 0x00ED, 0x00F3, 0x00FA, 0x00FD,
    0x00C1, 0x00C9, 0x00CD, 0x00D3, 0x00DA, 0x00DD, 0x00E0, 0x00E8, 0x00EC, 0x00F2,
    0x00F9, 0x00C0, 0x00C8, 0x00CC, 0x00D2, 0x00D9, 0x00E2, 0x00EA, 0x00EE, 0x00F4,
    0x00FB, 0x00C2, 0x00CA, 0x00CE, 0x00D4, 0x00DB, 0x00E5, 0x00C5, 0x00F8, 0x00D8,
    0x00E3, 0x00F1, 0x00F5, 0x00C3, 0x00D1, 0x00D5, 0x00E6, 0x00C6, 0x00E7, 0x00C7,
    0x00FE, 0x00F0, 0x00DE, 0x00D0, 0x00A3, 0x0153, 0x0152, 0x00A1, 0x00BF,
};
static_assert(sizeof(kZasciiExtra) / sizeof(kZasciiExtra[0]) == 69,
              "default ZSCII extra table is 155..223");

[[nodiscard]] inline std::string utf8_of(std::uint16_t code) {
  std::string out;
  if (code < 0x80) {
    out.push_back(static_cast<char>(code));
  } else if (code < 0x800) {
    out.push_back(static_cast<char>(0xC0 | (code >> 6)));
    out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xE0 | (code >> 12)));
    out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
  }
  return out;
}

// One column of screen text. ASCII stays one byte. ZSCII 155..223 uses the
// default Unicode table. Anything else printable becomes '?'. Null is empty.
[[nodiscard]] inline std::string zscii_to_utf8(std::uint16_t zscii) {
  if (zscii >= 32 && zscii < 127) {
    return std::string(1, static_cast<char>(zscii));
  }
  if (zscii >= 155 && zscii <= 223) {
    return utf8_of(kZasciiExtra[zscii - 155]);
  }
  if (zscii == 0 || zscii == 13) {
    return {};
  }
  return "?";
}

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
};

}  // namespace quendor
