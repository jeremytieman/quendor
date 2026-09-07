#include "quendor/stack.hpp"

namespace quendor {

void Stack::reset() {
  frames_.clear();
  eval_.clear();
}

void Stack::push_frame(CallFrame frame) {
  frame.eval_stack_base = eval_.size();
  frames_.push_back(frame);
}

CallFrame Stack::pop_frame() {
  if (frames_.empty()) {
    throw std::runtime_error("pop_frame: no frames");
  }
  CallFrame f = frames_.back();
  eval_.resize(f.eval_stack_base);
  frames_.pop_back();
  return f;
}

CallFrame& Stack::current() {
  if (frames_.empty()) {
    throw std::runtime_error("no current frame");
  }
  return frames_.back();
}

const CallFrame& Stack::current() const {
  if (frames_.empty()) {
    throw std::runtime_error("no current frame");
  }
  return frames_.back();
}

void Stack::push_eval(Word value) {
  eval_.push_back(value);
}

Word Stack::pop_eval() {
  if (!has_frame()) {
    if (eval_.empty()) {
      throw std::runtime_error("evaluation stack underflow");
    }
    const Word v = eval_.back();
    eval_.pop_back();
    return v;
  }
  if (eval_.size() <= current().eval_stack_base) {
    throw std::runtime_error("evaluation stack underflow");
  }
  const Word v = eval_.back();
  eval_.pop_back();
  return v;
}

Word Stack::peek_eval() const {
  if (eval_.empty()) {
    throw std::runtime_error("evaluation stack empty");
  }
  if (has_frame() && eval_.size() <= current().eval_stack_base) {
    throw std::runtime_error("evaluation stack empty in frame");
  }
  return eval_.back();
}

void Stack::write_eval_top(Word value) {
  if (eval_.empty()) {
    throw std::runtime_error("write_eval_top: empty");
  }
  if (has_frame() && eval_.size() <= current().eval_stack_base) {
    throw std::runtime_error("write_eval_top: empty in frame");
  }
  eval_.back() = value;
}

std::size_t Stack::eval_depth() const noexcept {
  if (!has_frame()) {
    return eval_.size();
  }
  return eval_.size() - current().eval_stack_base;
}

Word Stack::read_local_or_stack(Byte var) {
  if (var == 0) {
    return pop_eval();
  }
  if (var <= 15) {
    if (!has_frame() || var > current().num_locals) {
      throw std::runtime_error("read of nonexistent local");
    }
    return current().locals[var - 1];
  }
  throw std::runtime_error("read_local_or_stack: globals belong to Vm");
}

void Stack::write_local_or_stack(Byte var, Word value) {
  if (var == 0) {
    push_eval(value);
    return;
  }
  if (var <= 15) {
    if (!has_frame() || var > current().num_locals) {
      throw std::runtime_error("write of nonexistent local");
    }
    current().locals[var - 1] = value;
    return;
  }
  throw std::runtime_error("write_local_or_stack: globals belong to Vm");
}

void Stack::load_state(std::vector<CallFrame> frames, std::vector<Word> eval) {
  frames_ = std::move(frames);
  eval_ = std::move(eval);
}

}  // namespace quendor
