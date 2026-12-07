#include "quendor/quetzal.hpp"

#include <cstring>
#include <stdexcept>

namespace quendor {
namespace {

void append_be32(std::vector<Byte>& out, std::uint32_t v) {
  out.push_back(static_cast<Byte>((v >> 24) & 0xFF));
  out.push_back(static_cast<Byte>((v >> 16) & 0xFF));
  out.push_back(static_cast<Byte>((v >> 8) & 0xFF));
  out.push_back(static_cast<Byte>(v & 0xFF));
}

void append_be16(std::vector<Byte>& out, Word v) {
  out.push_back(static_cast<Byte>((v >> 8) & 0xFF));
  out.push_back(static_cast<Byte>(v & 0xFF));
}

void append_id(std::vector<Byte>& out, const char id[4]) {
  out.push_back(static_cast<Byte>(id[0]));
  out.push_back(static_cast<Byte>(id[1]));
  out.push_back(static_cast<Byte>(id[2]));
  out.push_back(static_cast<Byte>(id[3]));
}

void append_chunk(std::vector<Byte>& out, const char id[4], const std::vector<Byte>& data) {
  append_id(out, id);
  append_be32(out, static_cast<std::uint32_t>(data.size()));
  out.insert(out.end(), data.begin(), data.end());
  if (data.size() & 1u) {
    out.push_back(0);
  }
}

[[nodiscard]] std::uint32_t read_be32(const Byte* p) {
  return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
         (static_cast<std::uint32_t>(p[2]) << 8) | static_cast<std::uint32_t>(p[3]);
}

[[nodiscard]] Word read_be16(const Byte* p) {
  return static_cast<Word>((static_cast<Word>(p[0]) << 8) | p[1]);
}

[[nodiscard]] Address read_pc24(const Byte* p) {
  return (static_cast<Address>(p[0]) << 16) | (static_cast<Address>(p[1]) << 8) |
         static_cast<Address>(p[2]);
}

void write_pc24(std::vector<Byte>& out, Address pc) {
  out.push_back(static_cast<Byte>((pc >> 16) & 0xFF));
  out.push_back(static_cast<Byte>((pc >> 8) & 0xFF));
  out.push_back(static_cast<Byte>(pc & 0xFF));
}

[[nodiscard]] std::size_t count_stks_frames(const std::vector<Byte>& stks) {
  std::size_t o = 0;
  std::size_t count = 0;
  while (o + 8 <= stks.size()) {
    const Byte flags = stks[o + 3];
    const Byte nloc = static_cast<Byte>(flags & 0x0F);
    const Word en = read_be16(&stks[o + 6]);
    const std::size_t need =
        8u + static_cast<std::size_t>(nloc) * 2u + static_cast<std::size_t>(en) * 2u;
    if (o + need > stks.size()) {
      break;
    }
    o += need;
    ++count;
  }
  return count;
}

}  // namespace

std::vector<Byte> encode_cmem(const Byte* dynamic, const Byte* original, Address len) {
  // Quetzal: trailing zeros in the XOR'd dynamic image may be omitted.
  // Drop them up front. Stripping encoded pairs from the tail is wrong: a
  // run-length byte of 0 (a single unchanged byte) looks like a run marker
  // and the strip leaves a lone 0 with no count ("CMem incomplete zero-run").
  Address end = len;
  while (end > 0 && static_cast<Byte>(dynamic[end - 1] ^ original[end - 1]) == 0) {
    --end;
  }

  std::vector<Byte> out;
  out.reserve(static_cast<std::size_t>(end) / 2 + 8);
  Address i = 0;
  while (i < end) {
    const Byte x = static_cast<Byte>(dynamic[i] ^ original[i]);
    if (x != 0) {
      out.push_back(x);
      ++i;
      continue;
    }
    // A count byte stores n-1, so one run is at most 256 zeros. Longer
    // runs are split. `end` lands on a nonzero byte, so a run never stops
    // exactly at `end` without a following literal.
    Address run = 0;
    while (i + run < end && run < 256 &&
           static_cast<Byte>(dynamic[i + run] ^ original[i + run]) == 0) {
      ++run;
    }
    out.push_back(0);
    out.push_back(static_cast<Byte>(run - 1));
    i += run;
  }
  return out;
}

std::vector<Byte> encode_stks_body(const Stack& stack, ZVersion version) {
  std::vector<Byte> body;
  const auto& frames = stack.frames();
  const auto& eval = stack.eval_stack();
  const bool need_dummy = (version != ZVersion::V6);

  auto append_frame = [&](Address return_pc, bool discard, Byte num_locals, Byte store_var,
                          Byte arg_count, const Word* locals, const Word* eval_words,
                          Word eval_n) {
    write_pc24(body, return_pc);
    Byte flags = static_cast<Byte>(num_locals & 0x0F);
    if (discard) {
      flags = static_cast<Byte>(flags | 0x10);
    }
    body.push_back(flags);
    body.push_back(discard ? static_cast<Byte>(0) : store_var);
    Byte args = 0;
    for (int i = 0; i < static_cast<int>(arg_count) && i < 7; ++i) {
      args = static_cast<Byte>(args | (1u << i));
    }
    body.push_back(args);
    append_be16(body, eval_n);
    for (Byte i = 0; i < num_locals; ++i) {
      append_be16(body, locals[i]);
    }
    for (Word i = 0; i < eval_n; ++i) {
      append_be16(body, eval_words[i]);
    }
  };

  if (need_dummy) {
    const std::size_t top_n =
        frames.empty() ? eval.size() : static_cast<std::size_t>(frames.front().eval_stack_base);
    Word scratch = 0;
    const Word* top_ptr = (top_n > 0) ? eval.data() : &scratch;
    Word zero_local = 0;
    append_frame(0, false, 0, 0, 0, &zero_local, top_ptr, static_cast<Word>(top_n));
  }

  for (std::size_t fi = 0; fi < frames.size(); ++fi) {
    const CallFrame& f = frames[fi];
    const std::size_t base = f.eval_stack_base;
    const std::size_t end =
        (fi + 1 < frames.size()) ? frames[fi + 1].eval_stack_base : eval.size();
    const Word n = static_cast<Word>(end - base);
    Word scratch = 0;
    const Word* eptr = (n > 0) ? &eval[base] : &scratch;
    append_frame(f.return_pc, f.discard_result, f.num_locals, f.store_var, f.arg_count, f.locals,
                 eptr, n);
  }
  return body;
}

bool decode_quetzal_stacks(const std::vector<Byte>& stks_data, ZVersion version,
                           std::vector<CallFrame>& frames, std::vector<Word>& eval,
                           std::string* error_out) {
  frames.clear();
  eval.clear();
  const bool expect_dummy = (version != ZVersion::V6);
  std::size_t off = 0;
  bool first = true;

  auto fail = [&](const char* msg) {
    frames.clear();
    eval.clear();
    if (error_out) {
      *error_out = msg;
    }
    return false;
  };

  while (off < stks_data.size()) {
    if (stks_data.size() - off < 8) {
      return fail("Stks truncated frame header");
    }
    const Address ret_pc = read_pc24(&stks_data[off]);
    const Byte flags = stks_data[off + 3];
    const Byte store_var = stks_data[off + 4];
    const Byte args_mask = stks_data[off + 5];
    const Word eval_n = read_be16(&stks_data[off + 6]);
    const Byte num_locals = static_cast<Byte>(flags & 0x0F);
    const bool discard = (flags & 0x10) != 0;
    off += 8;

    const std::size_t need =
        static_cast<std::size_t>(num_locals) * 2u + static_cast<std::size_t>(eval_n) * 2u;
    if (need > stks_data.size() - off) {
      return fail("Stks truncated frame body");
    }

    CallFrame frame;
    frame.return_pc = ret_pc;
    frame.num_locals = num_locals;
    frame.discard_result = discard;
    frame.store_var = store_var;
    Byte argc = 0;
    for (int i = 0; i < 7; ++i) {
      if (args_mask & (1u << i)) {
        ++argc;
      }
    }
    frame.arg_count = argc;
    for (Byte i = 0; i < num_locals; ++i) {
      frame.locals[i] = read_be16(&stks_data[off]);
      off += 2;
    }
    std::vector<Word> frame_eval(eval_n);
    for (Word i = 0; i < eval_n; ++i) {
      frame_eval[i] = read_be16(&stks_data[off]);
      off += 2;
    }

    if (first && expect_dummy) {
      eval.insert(eval.end(), frame_eval.begin(), frame_eval.end());
      first = false;
      continue;
    }
    first = false;
    frame.eval_stack_base = eval.size();
    eval.insert(eval.end(), frame_eval.begin(), frame_eval.end());
    frames.push_back(frame);
  }

  if (expect_dummy && first) {
    return fail("Stks missing dummy oldest frame");
  }
  return true;
}

bool apply_quetzal_stacks(Stack& stack, const std::vector<Byte>& stks_data, ZVersion version,
                          std::string* error_out) {
  std::vector<CallFrame> frames;
  std::vector<Word> eval;
  if (!decode_quetzal_stacks(stks_data, version, frames, eval, error_out)) {
    return false;
  }
  stack.load_state(std::move(frames), std::move(eval));
  return true;
}

bool decode_quetzal_dynamic(const QuetzalSave& save, const Byte* original, Address dyn_len,
                            std::vector<Byte>& out, std::string* error_out) {
  out.clear();
  auto fail = [&](const char* msg) {
    out.clear();
    if (error_out) {
      *error_out = msg;
    }
    return false;
  };
  if (dyn_len == 0 || !original) {
    return fail("bad dynamic length for Quetzal memory apply");
  }
  if (!save.used_cmem) {
    if (save.mem_chunk.size() != dyn_len) {
      return fail("UMem length mismatch");
    }
    out = save.mem_chunk;
    return true;
  }

  out.assign(original, original + dyn_len);
  Address di = 0;
  std::size_t ei = 0;
  const auto& enc = save.mem_chunk;
  while (ei < enc.size()) {
    const Byte b = enc[ei++];
    if (b != 0) {
      if (di >= dyn_len) {
        return fail("CMem decoded longer than dynamic memory");
      }
      out[di] = static_cast<Byte>(out[di] ^ b);
      ++di;
      continue;
    }
    if (ei >= enc.size()) {
      return fail("CMem incomplete zero-run");
    }
    const Byte n = enc[ei++];
    const Address zeros = static_cast<Address>(n) + 1;
    if (di > dyn_len || zeros > dyn_len - di) {
      return fail("CMem zero-run past dynamic end");
    }
    di += zeros;
  }
  return true;
}

bool apply_quetzal_memory(Memory& mem, const QuetzalSave& save, const Byte* original,
                          Address dyn_len, std::string* error_out) {
  if (dyn_len > mem.size()) {
    if (error_out) {
      *error_out = "bad dynamic length for Quetzal memory apply";
    }
    return false;
  }
  std::vector<Byte> dyn;
  if (!decode_quetzal_dynamic(save, original, dyn_len, dyn, error_out)) {
    return false;
  }
  for (Address a = 0; a < dyn_len; ++a) {
    mem.write8(a, dyn[a]);
  }
  return true;
}

std::vector<Byte> encode_quetzal(const QuetzalEncodeInput& in) {
  if (!in.header || !in.mem || !in.stack) {
    throw std::invalid_argument("encode_quetzal: missing inputs");
  }
  const Address dyn_len = in.header->static_memory;
  if (dyn_len == 0 || dyn_len > in.mem->size()) {
    throw std::runtime_error("encode_quetzal: bad dynamic length");
  }
  if (!in.original_dynamic || in.original_dynamic_len < dyn_len) {
    throw std::runtime_error("encode_quetzal: missing original dynamic");
  }

  std::vector<Byte> ifhd;
  append_be16(ifhd, in.header->release);
  for (int i = 0; i < 6; ++i) {
    ifhd.push_back(static_cast<Byte>(static_cast<unsigned char>(in.header->serial[i])));
  }
  append_be16(ifhd, in.header->checksum);
  write_pc24(ifhd, in.resume_pc);

  std::vector<Byte> mem_chunk;
  const bool use_cmem = in.prefer_cmem;
  if (use_cmem) {
    mem_chunk = encode_cmem(in.mem->data(), in.original_dynamic, dyn_len);
  } else {
    mem_chunk.assign(in.mem->data(), in.mem->data() + dyn_len);
  }

  const std::vector<Byte> stks = encode_stks_body(*in.stack, in.header->version);

  std::vector<Byte> form_body;
  append_id(form_body, "IFZS");
  append_chunk(form_body, "IFhd", ifhd);
  append_chunk(form_body, use_cmem ? "CMem" : "UMem", mem_chunk);
  append_chunk(form_body, "Stks", stks);

  std::vector<Byte> file;
  append_id(file, "FORM");
  append_be32(file, static_cast<std::uint32_t>(form_body.size()));
  file.insert(file.end(), form_body.begin(), form_body.end());
  return file;
}

QuetzalDecodeResult decode_quetzal(const std::vector<Byte>& data) {
  QuetzalDecodeResult r;
  if (data.size() < 12) {
    r.error = "Quetzal too short";
    return r;
  }
  if (std::memcmp(data.data(), "FORM", 4) != 0) {
    r.error = "not an IFF FORM";
    return r;
  }
  const std::uint32_t form_len = read_be32(data.data() + 4);
  // Compare in size_t so a huge declared length cannot wrap the sum.
  if (static_cast<std::size_t>(form_len) > data.size() - 8) {
    r.error = "FORM length past EOF";
    return r;
  }
  if (std::memcmp(data.data() + 8, "IFZS", 4) != 0) {
    r.error = "FORM type is not IFZS";
    return r;
  }

  bool got_ifhd = false;
  bool got_mem = false;
  bool got_stks = false;

  std::size_t off = 12;
  const std::size_t end = 8 + static_cast<std::size_t>(form_len);
  while (off + 8 <= end && off + 8 <= data.size()) {
    const char* id = reinterpret_cast<const char*>(data.data() + off);
    const std::uint32_t clen = read_be32(data.data() + off + 4);
    off += 8;
    // Payload is exactly `clen` bytes. An odd length is followed by a pad
    // byte that is NOT part of the chunk (a pad of 0 must not be fed to CMem
    // or it becomes a zero-run with no count).
    if (static_cast<std::size_t>(clen) > data.size() - off ||
        static_cast<std::size_t>(clen) > end - off) {
      r.error = "chunk past EOF";
      return r;
    }
    const Byte* cdata = data.data() + off;
    if (std::memcmp(id, "IFhd", 4) == 0) {
      if (clen < 13) {
        r.error = "IFhd too short";
        return r;
      }
      if (!got_ifhd) {
        r.save.release = read_be16(cdata);
        std::memcpy(r.save.serial, cdata + 2, 6);
        r.save.checksum = read_be16(cdata + 8);
        r.save.resume_pc = read_pc24(cdata + 10);
        got_ifhd = true;
      }
    } else if (std::memcmp(id, "CMem", 4) == 0) {
      if (!got_mem) {
        r.save.mem_chunk.assign(cdata, cdata + clen);
        r.save.used_cmem = true;
        got_mem = true;
      }
    } else if (std::memcmp(id, "UMem", 4) == 0) {
      if (!got_mem) {
        r.save.mem_chunk.assign(cdata, cdata + clen);
        r.save.used_cmem = false;
        got_mem = true;
      }
    } else if (std::memcmp(id, "Stks", 4) == 0) {
      if (!got_stks) {
        r.save.stks_chunk.assign(cdata, cdata + clen);
        got_stks = true;
      }
    }
    off += static_cast<std::size_t>(clen);
    if ((clen & 1u) != 0 && off < end && off < data.size()) {
      ++off;  // skip IFF pad; not payload
    }
  }

  if (!got_ifhd || !got_mem || !got_stks) {
    r.error = "missing required IFhd / [CU]Mem / Stks";
    return r;
  }

  r.save.stks_frame_count = count_stks_frames(r.save.stks_chunk);
  r.save.has_dummy_oldest = r.save.stks_frame_count >= 1;
  r.ok = true;
  return r;
}

}  // namespace quendor
