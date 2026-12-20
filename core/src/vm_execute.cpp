#include "quendor/vm.hpp"
#include "quendor/text.hpp"
#include "quendor/unicode.hpp"

#include <stdexcept>
#include <string>

namespace quendor {

void Vm::execute(const Instruction& insn, const Word* ops, int nops) {
  const int ver = static_cast<int>(header_.version);
  auto store = [&](Word v) {
    if (insn.has_store) {
      do_store(insn.store_var, v);
    }
  };
  auto branch = [&](bool c) {
    if (insn.has_branch) {
      do_branch(insn, c);
    }
  };
  auto signed16 = [](Word w) { return static_cast<std::int16_t>(w); };

  // Spec §4.2.3: operand is the variable *number* (never the evaluated contents).
  auto varnum = [&](int idx) -> Byte {
    return static_cast<Byte>(insn.operands[idx] & 0xFF);
  };

  if (insn.count == OpCount::ZeroOP) {
    switch (insn.opcode) {
      case 0:  // rtrue
        do_return(1);
        return;
      case 1:  // rfalse
        do_return(0);
        return;
      case 2:  // print
        print_zstring(insn.text_addr);
        return;
      case 3:  // print_ret
        print_zstring(insn.text_addr);
        print_zscii(13);
        do_return(1);
        return;
      case 4:  // nop
        return;
      case 5:  // save
        do_save(insn);
        return;
      case 6:  // restore
        do_restore(insn);
        return;
      case 7:  // restart
        if (probe_active_) {
          end_probe();
          return;
        }
        restart();
        return;
      case 8:  // ret_popped
        do_return(stack_.pop_eval());
        return;
      case 9:  // pop (V1-4) / catch (V5/6)
        if (ver >= 5) {
          store(stack_.catch_cookie());
        } else {
          (void)stack_.pop_eval();
        }
        return;
      case 10:  // quit
        if (probe_active_) {
          end_probe();
        }
        state_ = RunState::StoppedQuit;
        return;
      case 11:  // new_line
        print_zscii(13);
        return;
      case 12:  // show_status — V1–3 draw; later versions nop
        if (probe_active_) {
          return;
        }
        if (ver <= 3) {
          update_status_line();
        }
        return;
      case 13: {  // verify
        bool ok = true;
        if (header_.file_length > 0x40 && header_.file_length <= mem_.size()) {
          Word sum = 0;
          for (Address a = 0x40; a < header_.file_length; ++a) {
            sum = static_cast<Word>(sum + mem_.read8(a));
          }
          ok = (sum == header_.checksum);
        }
        branch(ok);
        return;
      }
      case 15:  // piracy
        branch(true);
        return;
      default:
        fail("unimplemented 0OP");
        return;
    }
  }

  if (insn.count == OpCount::OneOP) {
    const Word a = (nops > 0) ? ops[0] : 0;
    switch (insn.opcode) {
      case 0:  // jz
        branch(a == 0);
        return;
      case 1: {  // get_sibling
        const Word s = objects_.sibling(a);
        store(s);
        branch(s != 0);
        return;
      }
      case 2: {
        const Word c = objects_.child(a);
        store(c);
        branch(c != 0);
        return;
      }
      case 3:
        store(objects_.parent(a));
        return;
      case 4:
        store(objects_.get_prop_len(a));
        return;
      case 5: {  // inc
        const Byte var = varnum(0);
        if (var == 0) {
          stack_.write_eval_top(static_cast<Word>(stack_.peek_eval() + 1));
        } else {
          write_var(var, static_cast<Word>(read_var(var) + 1));
        }
        return;
      }
      case 6: {  // dec
        const Byte var = varnum(0);
        if (var == 0) {
          stack_.write_eval_top(static_cast<Word>(stack_.peek_eval() - 1));
        } else {
          write_var(var, static_cast<Word>(read_var(var) - 1));
        }
        return;
      }
      case 7:  // print_addr
        print_zstring(a);
        return;
      case 8:  // call_1s (V4+)
        do_call(a, nullptr, 0, false, insn.store_var);
        return;
      case 9:
        objects_.remove_obj(a);
        return;
      case 10: {  // print_obj
        const Address name = objects_.short_name_addr(a);
        print_zstring(name);
        return;
      }
      case 11:  // ret
        do_return(a);
        return;
      case 12: {  // jump
        const auto off = static_cast<std::int16_t>(a);
        pc_ = static_cast<Address>(static_cast<std::int32_t>(insn.next_pc) + off - 2);
        return;
      }
      case 13:  // print_paddr
        print_zstring(header_.unpack_string(a));
        return;
      case 14: {  // load
        const Byte var = varnum(0);
        if (var == 0) {
          store(stack_.peek_eval());
        } else {
          store(read_var(var));
        }
        return;
      }
      case 15:
        if (ver >= 5) {
          do_call(a, nullptr, 0, true, 0);  // call_1n
        } else {
          store(static_cast<Word>(~a));  // not
        }
        return;
      default:
        fail("unimplemented 1OP");
        return;
    }
  }

  if (insn.count == OpCount::TwoOP) {
    const Word a = (nops > 0) ? ops[0] : 0;
    const Word b = (nops > 1) ? ops[1] : 0;
    switch (insn.opcode) {
      case 1: {  // je
        bool eq = false;
        for (int i = 1; i < nops; ++i) {
          if (a == ops[i]) {
            eq = true;
            break;
          }
        }
        branch(eq);
        return;
      }
      case 2:
        branch(signed16(a) < signed16(b));
        return;
      case 3:
        branch(signed16(a) > signed16(b));
        return;
      case 4: {  // dec_chk
        const Byte var = varnum(0);
        Word val;
        if (var == 0) {
          val = static_cast<Word>(stack_.peek_eval() - 1);
          stack_.write_eval_top(val);
        } else {
          val = static_cast<Word>(read_var(var) - 1);
          write_var(var, val);
        }
        branch(signed16(val) < signed16(b));
        return;
      }
      case 5: {  // inc_chk
        const Byte var = varnum(0);
        Word val;
        if (var == 0) {
          val = static_cast<Word>(stack_.peek_eval() + 1);
          stack_.write_eval_top(val);
        } else {
          val = static_cast<Word>(read_var(var) + 1);
          write_var(var, val);
        }
        branch(signed16(val) > signed16(b));
        return;
      }
      case 6:
        branch(objects_.parent(a) == b);
        return;
      case 7:
        branch((a & b) == b);
        return;
      case 8:
        store(static_cast<Word>(a | b));
        return;
      case 9:
        store(static_cast<Word>(a & b));
        return;
      case 10:
        branch(objects_.attr(a, static_cast<int>(b)));
        return;
      case 11:
        objects_.set_attr(a, static_cast<int>(b));
        return;
      case 12:
        objects_.clear_attr(a, static_cast<int>(b));
        return;
      case 13: {  // store (indirect)
        const Byte var = varnum(0);
        if (var == 0) {
          stack_.write_eval_top(b);
        } else {
          write_var(var, b);
        }
        return;
      }
      case 14:
        objects_.insert_obj(a, b);
        return;
      case 15:
        store(mem_.read16(static_cast<Address>(a) + 2u * b));
        return;
      case 16:
        store(mem_.read8(static_cast<Address>(a) + b));
        return;
      case 17:
        store(objects_.get_prop(a, b));
        return;
      case 18:
        store(objects_.get_prop_addr(a, b));
        return;
      case 19:
        store(objects_.get_next_prop(a, b));
        return;
      case 20:
        store(static_cast<Word>(a + b));
        return;
      case 21:
        store(static_cast<Word>(a - b));
        return;
      case 22:
        store(static_cast<Word>(signed16(a) * signed16(b)));
        return;
      case 23:
        if (b == 0) {
          fail("division by zero");
          return;
        }
        store(static_cast<Word>(signed16(a) / signed16(b)));
        return;
      case 24:
        if (b == 0) {
          fail("division by zero");
          return;
        }
        store(static_cast<Word>(signed16(a) % signed16(b)));
        return;
      case 25:  // call_2s
        do_call(a, &b, 1, false, insn.store_var);
        return;
      case 26:  // call_2n
        do_call(a, &b, 1, true, 0);
        return;
      case 27:  // set_colour
        do_set_colour(a, b);
        return;
      case 28:  // throw
        do_throw(a, b);
        return;
      default:
        fail("unimplemented 2OP");
        return;
    }
  }

  if (insn.count == OpCount::VAR) {
    switch (insn.opcode) {
      case 0: {  // call / call_vs
        const Word packed = (nops > 0) ? ops[0] : 0;
        const Word* args = (nops > 1) ? ops + 1 : nullptr;
        const int nargs = (nops > 1) ? nops - 1 : 0;
        do_call(packed, args, nargs, false, insn.store_var);
        return;
      }
      case 1:  // storew
        mem_.write16_game(static_cast<Address>(ops[0]) + 2u * ops[1], ops[2]);
        return;
      case 2:
        mem_.write8_game(static_cast<Address>(ops[0]) + ops[1], static_cast<Byte>(ops[2] & 0xFF));
        return;
      case 3:
        objects_.put_prop(ops[0], ops[1], ops[2]);
        return;
      case 4:  // sread / aread
        do_sread(insn, ops, nops);
        return;
      case 0x1b: {  // tokenise (VAR:251) — 03b §11.1.6
        const Word text = (nops > 0) ? ops[0] : 0;
        const Word parse = (nops > 1) ? ops[1] : 0;
        const Word dictionary = (nops > 2) ? ops[2] : 0;
        const Word flag = (nops > 3) ? ops[3] : 0;
        do_tokenise(text, parse, dictionary, flag);
        return;
      }
      case 5:
        print_zscii(ops[0]);
        return;
      case 6:  // print_num
        print_number(signed16(ops[0]));
        return;
      case 7:
        store(random_op(ops[0]));
        return;
      case 8:
        stack_.push_eval(ops[0]);
        return;
      case 9: {  // pull — varnum operand; single store (Spec §4.2.3)
        const Byte var = varnum(0);
        const Word val = stack_.pop_eval();
        write_var(var, val);
        return;
      }
      case 10:  // split_window
        do_split_window((nops > 0) ? ops[0] : 0);
        return;
      case 11:  // set_window
        do_set_window((nops > 0) ? ops[0] : 0);
        return;
      case 12: {  // call_vs2
        const Word packed = (nops > 0) ? ops[0] : 0;
        const Word* args = (nops > 1) ? ops + 1 : nullptr;
        const int nargs = (nops > 1) ? nops - 1 : 0;
        do_call(packed, args, nargs, false, insn.store_var);
        return;
      }
      case 13:  // erase_window
        do_erase_window(signed16((nops > 0) ? ops[0] : 0));
        return;
      case 14:  // erase_line
        do_erase_line((nops > 0) ? ops[0] : 0);
        return;
      case 15:  // set_cursor
        do_set_cursor((nops > 0) ? ops[0] : 0, (nops > 1) ? ops[1] : 0);
        return;
      case 16:  // get_cursor
        do_get_cursor((nops > 0) ? ops[0] : 0);
        return;
      case 17:  // set_text_style
        do_set_text_style((nops > 0) ? ops[0] : 0);
        return;
      case 18:  // buffer_mode
        do_buffer_mode((nops > 0) ? ops[0] : 0);
        return;
      case 19: {  // output_stream
        const auto num = signed16(ops[0]);
        const Word table = (nops > 1) ? ops[1] : 0;
        output_stream_op(num, table);
        return;
      }
      case 20:  // input_stream — keyboard only in this stage
        if (probe_active_) {
          end_probe();
        }
        return;
      case 21:  // sound_effect
        if (probe_active_) {
          end_probe();
          return;
        }
        do_sound_effect(ops, nops);
        return;
      case 22:  // read_char
        do_read_char(insn, ops, nops);
        return;
      case 23:  // scan_table
        do_scan_table(insn, ops, nops);
        return;
      case 24:  // not (V5)
        store(static_cast<Word>(~((nops > 0) ? ops[0] : 0)));
        return;
      case 25: {  // call_vn
        const Word packed = (nops > 0) ? ops[0] : 0;
        const Word* args = (nops > 1) ? ops + 1 : nullptr;
        const int nargs = (nops > 1) ? nops - 1 : 0;
        do_call(packed, args, nargs, true, 0);
        return;
      }
      case 26: {  // call_vn2
        const Word packed = (nops > 0) ? ops[0] : 0;
        const Word* args = (nops > 1) ? ops + 1 : nullptr;
        const int nargs = (nops > 1) ? nops - 1 : 0;
        do_call(packed, args, nargs, true, 0);
        return;
      }
      case 28:  // encode_text
        do_encode_text((nops > 0) ? ops[0] : 0, (nops > 1) ? ops[1] : 0, (nops > 2) ? ops[2] : 0,
                       (nops > 3) ? ops[3] : 0);
        return;
      case 29:  // copy_table
        do_copy_table((nops > 0) ? ops[0] : 0, (nops > 1) ? ops[1] : 0, (nops > 2) ? ops[2] : 0);
        return;
      case 30:  // print_table. Height defaults to 1, skip to 0.
        do_print_table((nops > 0) ? ops[0] : 0, (nops > 1) ? ops[1] : 0, (nops > 2) ? ops[2] : 1,
                       (nops > 3) ? ops[3] : 0);
        return;
      case 31:  // check_arg_count
        do_check_arg_count(insn, (nops > 0) ? ops[0] : 0);
        return;
      default:
        fail("unimplemented VAR op " + std::to_string(insn.opcode));
        return;
    }
  }

  if (insn.count == OpCount::EXT) {
    execute_extended(insn, ops, nops);
    return;
  }

  fail("unimplemented instruction form");
}

namespace {

// Shift counts outside -15..15 are undefined by the Standard. They are defined
// here so a count of 16 or -16 cannot hit a language-level shift.
Word logical_shift(Word number, int places) {
  if (places >= 16 || places <= -16) {
    return 0;
  }
  const auto value = static_cast<std::uint32_t>(number);
  if (places >= 0) {
    return static_cast<Word>((value << static_cast<unsigned>(places)) & 0xFFFFu);
  }
  return static_cast<Word>(value >> static_cast<unsigned>(-places));
}

Word arithmetic_shift(Word number, int places) {
  if (places >= 16) {
    return 0;
  }
  if (places <= -16) {
    return (number & 0x8000) != 0 ? static_cast<Word>(0xFFFF) : 0;
  }
  if (places >= 0) {
    return logical_shift(number, places);
  }
  const unsigned amount = static_cast<unsigned>(-places);
  const auto value = static_cast<std::uint32_t>(number);
  auto shifted = static_cast<Word>(value >> amount);
  if ((number & 0x8000) != 0) {
    const auto mask = static_cast<Word>(0xFFFFu << (16u - amount));
    shifted = static_cast<Word>(shifted | mask);
  }
  return shifted;
}

}  // namespace

void Vm::execute_extended(const Instruction& insn, const Word* ops, int nops) {
  auto store = [&](Word value) {
    if (insn.has_store) {
      do_store(insn.store_var, value);
    }
  };
  const Word a = (nops > 0) ? ops[0] : 0;
  const Word b = (nops > 1) ? ops[1] : 0;
  switch (insn.opcode) {
    case 0:
      do_save_table(insn, ops, nops);
      return;
    case 1:
      do_restore_table(insn, ops, nops);
      return;
    case 2:
      store(logical_shift(a, static_cast<std::int16_t>(b)));
      return;
    case 3:
      store(arithmetic_shift(a, static_cast<std::int16_t>(b)));
      return;
    case 4:
      do_set_font(insn, a);
      return;
    case 9:
      do_save_undo(insn);
      return;
    case 10:
      do_restore_undo(insn);
      return;
    case 11:
      do_print_unicode(a);
      return;
    case 12: {
      Word bits = 0;
      const bool surrogate = a >= 0xD800 && a <= 0xDFFF;
      const bool control = a < 32 || (a >= 0x7F && a < 0xA0);
      if (!control && !surrogate) {
        bits = static_cast<Word>(bits | 1);
      }
      if (!surrogate && zscii_for_unicode(mem_, header_, a) != 0) {
        bits = static_cast<Word>(bits | 2);
      }
      store(bits);
      return;
    }
    default:
      // V6 picture and window opcodes, set_true_colour, and EXT:29+ do not
      // halt a Version 5 story. A store result is 0 so the next opcode stays
      // aligned. See decision 0009.
      if (insn.opcode >= 5) {
        store(0);
        return;
      }
      fail("unimplemented extended opcode " + std::to_string(insn.opcode));
      return;
  }
}

}  // namespace quendor
