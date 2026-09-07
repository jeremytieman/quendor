#pragma once

#include "quendor/decode.hpp"
#include "quendor/header.hpp"
#include "quendor/host_port.hpp"
#include "quendor/loader.hpp"
#include "quendor/memory.hpp"
#include "quendor/objects.hpp"
#include "quendor/stack.hpp"
#include "quendor/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace quendor {

class Vm {
 public:
  explicit Vm(HostPort& host) : host_(host) {}

  bool load(std::vector<Byte> story_bytes, std::string* error_out = nullptr);
  bool load_file(const std::string& path, std::string* error_out = nullptr);

  void reset();

  RunState run(std::uint64_t max_instructions = 0);

  [[nodiscard]] RunState state() const noexcept { return state_; }
  [[nodiscard]] Address pc() const noexcept { return pc_; }
  [[nodiscard]] const StoryHeader& header() const noexcept { return header_; }
  [[nodiscard]] Memory& memory() noexcept { return mem_; }
  [[nodiscard]] const Memory& memory() const noexcept { return mem_; }
  [[nodiscard]] Stack& stack() noexcept { return stack_; }
  [[nodiscard]] ObjectTable& objects() noexcept { return objects_; }
  [[nodiscard]] const std::string& last_error() const noexcept { return last_error_; }

  [[nodiscard]] Word read_var(Byte var);
  void write_var(Byte var, Word value);

 private:
  HostPort& host_;
  Memory mem_;
  StoryHeader header_;
  Stack stack_;
  ObjectTable objects_;
  Address pc_ = 0;
  RunState state_ = RunState::StoppedQuit;
  std::string last_error_;
  Word rng_state_ = 1;

  void fail(const std::string& msg);
  void step();
  void execute(const Instruction& insn, const Word* ops, int nops);

  Word eval_operand(OperandType type, Word raw);
  void do_store(Byte var, Word value);
  void do_branch(const Instruction& insn, bool condition);
  void do_call(Word packed, const Word* args, int nargs, bool discard, Byte store_var);
  void do_return(Word value);
  void print_zstring(Address byte_addr);
  void print_zscii(Word z);

  Word random_op(Word range);
};

}  // namespace quendor
