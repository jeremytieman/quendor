#pragma once

#include "quendor/types.hpp"

#include <stdexcept>
#include <vector>

namespace quendor {

/// One call frame. catch cookie == frames.size() after push (Quetzal §6.2).
struct CallFrame {
  Address return_pc = 0;
  Byte num_locals = 0;
  Word locals[15]{};
  Byte arg_count = 0;
  bool discard_result = false;
  Byte store_var = 0;
  std::size_t eval_stack_base = 0;
};

class Stack {
 public:
  static constexpr std::size_t kDefaultBudget = 32768;

  void reset();

  [[nodiscard]] std::size_t frame_count() const noexcept { return frames_.size(); }
  /// Quetzal / catch cookie: number of frames currently on the system stack.
  [[nodiscard]] Word catch_cookie() const noexcept {
    return static_cast<Word>(frames_.size());
  }

  void push_frame(CallFrame frame);
  CallFrame pop_frame();
  [[nodiscard]] CallFrame& current();
  [[nodiscard]] const CallFrame& current() const;
  [[nodiscard]] bool has_frame() const noexcept { return !frames_.empty(); }

  void push_eval(Word value);
  [[nodiscard]] Word pop_eval();
  [[nodiscard]] Word peek_eval() const;
  void write_eval_top(Word value);
  [[nodiscard]] std::size_t eval_depth() const noexcept;

  [[nodiscard]] Word read_local_or_stack(Byte var);
  void write_local_or_stack(Byte var, Word value);

  [[nodiscard]] const std::vector<CallFrame>& frames() const noexcept { return frames_; }
  [[nodiscard]] const std::vector<Word>& eval_stack() const noexcept { return eval_; }

  /// Replace stack state (used by Quetzal restore).
  void load_state(std::vector<CallFrame> frames, std::vector<Word> eval);

 private:
  std::vector<CallFrame> frames_;
  std::vector<Word> eval_;
};

}  // namespace quendor
