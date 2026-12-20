#include "quendor/blorb.hpp"
#include "quendor/vm.hpp"

#include <cstring>
#include <sstream>
#include <string>
#include <utility>

namespace quendor {
namespace {

constexpr std::uint32_t kMaxBytes = 32u * 1024u * 1024u;
constexpr std::uint32_t kMaxFrames = 8192;
constexpr std::uint32_t kMaxEval = 200000;
constexpr char kMagic[4] = {'Q', 'S', 'E', 'S'};
constexpr std::uint16_t kSessionV1 = 1;
constexpr std::uint16_t kSessionV2 = 2;
constexpr std::uint16_t kSessionV3 = 3;
constexpr std::uint16_t kSessionV4 = 4;
constexpr std::uint16_t kSessionV5 = 5;
constexpr std::uint16_t kSessionV6 = 6;

class Wr {
 public:
  std::vector<Byte> out;
  void u8(std::uint8_t v) { out.push_back(v); }
  void u16(std::uint16_t v) {
    u8(static_cast<std::uint8_t>(v & 0xFF));
    u8(static_cast<std::uint8_t>((v >> 8) & 0xFF));
  }
  void u32(std::uint32_t v) {
    u16(static_cast<std::uint16_t>(v & 0xFFFF));
    u16(static_cast<std::uint16_t>((v >> 16) & 0xFFFF));
  }
  void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
  void raw(const void* data, std::size_t n) {
    const auto* b = static_cast<const Byte*>(data);
    out.insert(out.end(), b, b + n);
  }
  void blob(const std::vector<Byte>& bytes) {
    u32(static_cast<std::uint32_t>(bytes.size()));
    raw(bytes.data(), bytes.size());
  }
  void str(const std::string& s) {
    u32(static_cast<std::uint32_t>(s.size()));
    raw(s.data(), s.size());
  }
};

class Rd {
 public:
  Rd(const Byte* data, std::size_t n) : p_(data), n_(n) {}
  bool ok = true;

  std::uint8_t u8() {
    if (!ok || i_ >= n_) {
      ok = false;
      return 0;
    }
    return p_[i_++];
  }
  std::uint16_t u16() {
    const std::uint16_t lo = u8();
    const std::uint16_t hi = u8();
    return static_cast<std::uint16_t>(lo | (hi << 8));
  }
  std::uint32_t u32() {
    const std::uint32_t lo = u16();
    const std::uint32_t hi = u16();
    return lo | (hi << 16);
  }
  std::int32_t i32() { return static_cast<std::int32_t>(u32()); }

  std::vector<Byte> blob() {
    const std::uint32_t len = u32();
    if (!ok || len > kMaxBytes || i_ > n_ || len > n_ - i_) {
      ok = false;
      return {};
    }
    std::vector<Byte> out(p_ + i_, p_ + i_ + len);
    i_ += len;
    return out;
  }

  std::string str(std::uint32_t limit) {
    const std::uint32_t len = u32();
    if (!ok || len > limit || i_ > n_ || len > n_ - i_) {
      ok = false;
      return {};
    }
    std::string out(reinterpret_cast<const char*>(p_ + i_), len);
    i_ += len;
    return out;
  }

 private:
  const Byte* p_;
  std::size_t n_;
  std::size_t i_ = 0;
};

void set_error(std::string* error_out, const std::string& msg) {
  if (error_out != nullptr) {
    *error_out = msg;
  }
}

}  // namespace

bool Vm::export_session(std::vector<Byte>& out, std::string* error_out) const {
  out.clear();
  if (story_image_.empty() || probe_active_) {
    set_error(error_out, story_image_.empty() ? "no story" : "session busy");
    return false;
  }
  if (story_image_.size() > kMaxBytes || mem_.size() > kMaxBytes || blorb_image_.size() > kMaxBytes) {
    set_error(error_out, "story too large");
    return false;
  }
  if (stack_.frame_count() > kMaxFrames || stack_.eval_depth() > kMaxEval) {
    set_error(error_out, "stack too large");
    return false;
  }

  std::ostringstream rng;
  rng << rng_;
  if (!rng) {
    set_error(error_out, "rng export failed");
    return false;
  }
  const std::string rng_text = rng.str();

  Wr w;
  w.raw(kMagic, 4);
  w.u16(kSessionV6);
  w.blob(story_image_);
  w.u32(static_cast<std::uint32_t>(mem_.size()));
  w.raw(mem_.data(), mem_.size());
  w.u32(mem_.static_base());
  w.u32(pc_);
  w.u8(static_cast<std::uint8_t>(state_));
  w.str(last_error_);
  w.str(rng_text);
  w.u8(rng_predictable_ ? 1 : 0);
  w.u32(rng_pred_mod_);
  w.u32(rng_pred_next_);
  w.u8(stream1_ ? 1 : 0);
  w.u8(stream4_ ? 1 : 0);
  w.u32(static_cast<std::uint32_t>(stream3_.size()));
  for (const MemStream& ms : stream3_) {
    w.u32(ms.table);
    w.u16(ms.count);
    w.u16(ms.capacity);
  }
  w.u8(pending_sread_ ? 1 : 0);
  w.u16(pending_text_);
  w.u16(pending_parse_);
  w.u32(static_cast<std::uint32_t>(stack_.frame_count()));
  for (const CallFrame& frame : stack_.frames()) {
    if (frame.eval_stack_base > 0xFFFFFFFFu) {
      set_error(error_out, "eval base too large");
      return false;
    }
    w.u32(frame.return_pc);
    w.u8(frame.num_locals);
    for (int i = 0; i < 15; ++i) {
      w.u16(frame.locals[i]);
    }
    w.u8(frame.arg_count);
    w.u8(frame.discard_result ? 1 : 0);
    w.u8(frame.store_var);
    w.u32(static_cast<std::uint32_t>(frame.eval_stack_base));
  }
  w.u32(static_cast<std::uint32_t>(stack_.eval_depth()));
  for (Word word : stack_.eval_stack()) {
    w.u16(word);
  }
  w.u8(score_cached_ ? 1 : 0);
  w.u8(score_known_ ? 1 : 0);
  w.i32(score_max_);
  w.i32(score_probe_count_);
  w.u16(score_key_.release);
  w.u16(score_key_.checksum);
  w.raw(score_key_.serial, 6);
  w.u16(static_cast<std::uint16_t>(screen_.rows));
  w.u16(static_cast<std::uint16_t>(screen_.cols));
  w.u16(static_cast<std::uint16_t>(screen_.upper_lines));
  w.u8(static_cast<std::uint8_t>(screen_.window));
  w.u16(static_cast<std::uint16_t>(screen_.cursor_row));
  w.u16(static_cast<std::uint16_t>(screen_.cursor_col));
  w.u16(static_cast<std::uint16_t>(screen_.style));
  w.u8(screen_.buffer_mode ? 1 : 0);
  w.u8(v4_header_.interpreter_number);
  w.u8(v4_header_.interpreter_version);
  w.u8(v4_header_.screen_height_lines);
  w.u8(v4_header_.screen_width_chars);
  w.u8(v4_header_.bold ? 1 : 0);
  w.u8(v4_header_.italic ? 1 : 0);
  w.u8(v4_header_.fixed_pitch ? 1 : 0);
  w.u8(v4_header_.timed_input ? 1 : 0);
  w.u8(v4_header_.colours ? 1 : 0);
  w.u8(v4_header_.undo ? 1 : 0);
  w.u8(v4_header_.default_background);
  w.u8(v4_header_.default_foreground);
  w.u8(pending_store_ ? 1 : 0);
  w.u8(pending_store_var_);
  w.u8(static_cast<std::uint8_t>(screen_.colour_fg));
  w.u8(static_cast<std::uint8_t>(screen_.colour_bg));
  w.u8(static_cast<std::uint8_t>(screen_.font));
  w.u8(static_cast<std::uint8_t>(screen_.upper_colour_fg));
  w.u8(static_cast<std::uint8_t>(screen_.upper_colour_bg));
  w.u8(static_cast<std::uint8_t>(screen_.upper_font));
  w.u16(static_cast<std::uint16_t>(screen_.lower_cursor_row));
  w.u16(static_cast<std::uint16_t>(screen_.lower_cursor_col));
  w.blob(blorb_image_);
  out.swap(w.out);
  return true;
}

bool Vm::import_session(const std::vector<Byte>& blob, std::string* error_out) {
  if (blob.size() < 6) {
    set_error(error_out, "session too small");
    return false;
  }
  Rd r(blob.data(), blob.size());
  char magic[4];
  for (int i = 0; i < 4; ++i) {
    magic[i] = static_cast<char>(r.u8());
  }
  if (!r.ok || std::memcmp(magic, kMagic, 4) != 0) {
    set_error(error_out, "not a quendor session");
    return false;
  }
  const std::uint16_t session_ver = r.u16();
  if (session_ver != kSessionV1 && session_ver != kSessionV2 && session_ver != kSessionV3 &&
      session_ver != kSessionV4 && session_ver != kSessionV5 && session_ver != kSessionV6) {
    set_error(error_out, "unsupported session");
    return false;
  }

  const std::vector<Byte> story = r.blob();
  const std::uint32_t mem_len = r.u32();
  if (!r.ok || mem_len > kMaxBytes || mem_len != story.size()) {
    set_error(error_out, "session memory does not match the story");
    return false;
  }
  std::vector<Byte> mem(mem_len);
  for (std::uint32_t i = 0; i < mem_len; ++i) {
    mem[i] = r.u8();
  }
  const Address static_base = r.u32();
  const Address pc = r.u32();
  const std::uint8_t state_b = r.u8();
  const std::string last_error = r.str(64 * 1024);
  const std::string rng_text = r.str(64 * 1024);
  const std::uint8_t predictable = r.u8();
  const std::uint32_t pred_mod = r.u32();
  const std::uint32_t pred_next = r.u32();
  const std::uint8_t stream1 = r.u8();
  const std::uint8_t stream4 = r.u8();
  const std::uint32_t nstream = r.u32();
  if (!r.ok || state_b > static_cast<std::uint8_t>(RunState::NeedInput) || nstream > 16 ||
      (predictable != 0 && predictable != 1) || (stream1 != 0 && stream1 != 1) ||
      (stream4 != 0 && stream4 != 1)) {
    set_error(error_out, "bad session header");
    return false;
  }
  std::vector<MemStream> streams;
  streams.reserve(nstream);
  for (std::uint32_t i = 0; i < nstream; ++i) {
    MemStream ms;
    ms.table = r.u32();
    ms.count = r.u16();
    ms.capacity = r.u16();
    streams.push_back(ms);
  }
  const std::uint8_t pending = r.u8();
  const Word pending_text = r.u16();
  const Word pending_parse = r.u16();
  const std::uint32_t nframes = r.u32();
  if (!r.ok || nframes > kMaxFrames || (pending != 0 && pending != 1)) {
    set_error(error_out, "bad session stack");
    return false;
  }
  std::vector<CallFrame> frames;
  frames.reserve(nframes);
  for (std::uint32_t i = 0; i < nframes; ++i) {
    CallFrame frame;
    frame.return_pc = r.u32();
    frame.num_locals = r.u8();
    for (int n = 0; n < 15; ++n) {
      frame.locals[n] = r.u16();
    }
    frame.arg_count = r.u8();
    const std::uint8_t discard = r.u8();
    frame.store_var = r.u8();
    frame.eval_stack_base = r.u32();
    if (frame.num_locals > 15 || discard > 1) {
      set_error(error_out, "bad call frame");
      return false;
    }
    frame.discard_result = discard == 1;
    frames.push_back(frame);
  }
  const std::uint32_t neval = r.u32();
  if (!r.ok || neval > kMaxEval) {
    set_error(error_out, "bad eval stack");
    return false;
  }
  std::vector<Word> eval;
  eval.reserve(neval);
  for (std::uint32_t i = 0; i < neval; ++i) {
    eval.push_back(r.u16());
  }
  for (const CallFrame& frame : frames) {
    if (frame.eval_stack_base > eval.size()) {
      set_error(error_out, "frame points past the eval stack");
      return false;
    }
  }
  const std::uint8_t score_cached = r.u8();
  const std::uint8_t score_known = r.u8();
  const std::int32_t score_max = r.i32();
  const std::int32_t score_probes = r.i32();
  ScoreCacheKey key;
  key.release = r.u16();
  key.checksum = r.u16();
  for (int i = 0; i < 6; ++i) {
    key.serial[i] = static_cast<char>(r.u8());
  }
  if (!r.ok || (score_cached > 1) || (score_known > 1) || score_probes < 0) {
    set_error(error_out, "bad score cache");
    return false;
  }
  ScreenState screen;
  bool have_screen = false;
  if (session_ver >= kSessionV2) {
    screen.rows = r.u16();
    screen.cols = r.u16();
    screen.upper_lines = r.u16();
    screen.window = r.u8();
    screen.cursor_row = r.u16();
    screen.cursor_col = r.u16();
    screen.style = static_cast<std::int16_t>(r.u16());
    const std::uint8_t buffered = r.u8();
    if (!r.ok || screen.rows < 0 || screen.cols < 0 || screen.upper_lines < 0 ||
        screen.window < 0 || screen.window > 1 || buffered > 1) {
      set_error(error_out, "bad screen");
      return false;
    }
    screen.buffer_mode = buffered == 1;
    have_screen = true;
  }
  V4Header saved_header;
  bool have_header = false;
  if (session_ver >= kSessionV3) {
    saved_header.interpreter_number = r.u8();
    saved_header.interpreter_version = r.u8();
    saved_header.screen_height_lines = r.u8();
    saved_header.screen_width_chars = r.u8();
    const std::uint8_t bold = r.u8();
    const std::uint8_t italic = r.u8();
    const std::uint8_t fixed = r.u8();
    const std::uint8_t timed = r.u8();
    if (!r.ok || bold > 1 || italic > 1 || fixed > 1 || timed > 1) {
      set_error(error_out, "bad interpreter header");
      return false;
    }
    saved_header.bold = bold == 1;
    saved_header.italic = italic == 1;
    saved_header.fixed_pitch = fixed == 1;
    saved_header.timed_input = timed == 1;
    if (session_ver >= kSessionV4) {
      const std::uint8_t colours = r.u8();
      const std::uint8_t undo = r.u8();
      saved_header.default_background = r.u8();
      saved_header.default_foreground = r.u8();
      if (!r.ok || colours > 1 || undo > 1) {
        set_error(error_out, "bad interpreter header");
        return false;
      }
      saved_header.colours = colours == 1;
      saved_header.undo = undo == 1;
    }
    have_header = true;
  }
  bool pending_store = false;
  Byte pending_store_var = 0;
  int colour_fg = 1;
  int colour_bg = 1;
  int font = 1;
  int upper_fg = 1;
  int upper_bg = 1;
  int upper_font = 1;
  int lower_row = 0;
  int lower_col = 1;
  bool have_v5_screen = false;
  if (session_ver >= kSessionV5) {
    const std::uint8_t store = r.u8();
    pending_store_var = r.u8();
    colour_fg = r.u8();
    colour_bg = r.u8();
    font = r.u8();
    upper_fg = r.u8();
    upper_bg = r.u8();
    upper_font = r.u8();
    lower_row = r.u16();
    lower_col = r.u16();
    if (!r.ok || store > 1) {
      set_error(error_out, "bad v5 screen");
      return false;
    }
    pending_store = store == 1;
    have_v5_screen = true;
  }
  std::vector<Byte> blorb_bytes;
  if (session_ver >= kSessionV6) {
    blorb_bytes = r.blob();
    if (!r.ok) {
      set_error(error_out, "bad session blorb");
      return false;
    }
  }
  if (static_base > mem.size()) {
    set_error(error_out, "static base past end of memory");
    return false;
  }

  std::mt19937 rng;
  {
    std::istringstream in(rng_text);
    in >> rng;
    if (in.fail()) {
      set_error(error_out, "bad rng state");
      return false;
    }
  }

  // Parsed. load() replaces the machine; a failure here is reported as-is.
  std::string load_err;
  bool loaded = false;
  if (blorb_bytes.empty()) {
    loaded = load(story, &load_err);
  } else if (looks_like_blorb(blorb_bytes)) {
    const BlorbFile parsed = parse_blorb(blorb_bytes);
    // A .zblorb stores the story inside the container. Reloading that file as
    // a companion would reject the Exec chunk and drop the session.
    if (parsed.ok && parsed.has_exec) {
      loaded = load(blorb_bytes, &load_err);
    } else {
      loaded = load_with_blorb(story, blorb_bytes, &load_err);
    }
  } else {
    loaded = load_with_blorb(story, blorb_bytes, &load_err);
  }
  if (!loaded) {
    set_error(error_out, load_err.empty() ? "session story failed to load" : load_err);
    return false;
  }
  if (mem_.size() != mem.size()) {
    set_error(error_out, "loaded story size changed");
    return false;
  }

  std::memcpy(mem_.data(), mem.data(), mem.size());
  mem_.set_static_base(static_base);
  header_ = parse_header(mem_);
  objects_.reset(&mem_, &header_);
  stack_.load_state(std::move(frames), std::move(eval));
  pc_ = pc;
  state_ = static_cast<RunState>(state_b);
  last_error_ = last_error;
  rng_ = rng;
  rng_predictable_ = predictable == 1;
  rng_pred_mod_ = pred_mod;
  rng_pred_next_ = pred_next;
  stream1_ = stream1 == 1;
  stream4_ = stream4 == 1;
  stream3_ = std::move(streams);
  pending_sread_ = pending == 1;
  pending_text_ = pending_text;
  pending_parse_ = pending_parse;
  pending_store_ = pending_store;
  pending_store_var_ = pending_store_var;
  score_cached_ = score_cached == 1;
  score_known_ = score_known == 1;
  score_max_ = static_cast<int>(score_max);
  score_probe_count_ = static_cast<int>(score_probes);
  score_key_ = key;
  probe_active_ = false;
  probe_stop_ = false;
  probe_capture_.clear();
  apply_display_caps();
  if (have_header) {
    v4_header_ = saved_header;
  }
  apply_v4_header();
  if (have_screen) {
    const int bottom = screen_.rows;
    screen_.upper_lines = screen.upper_lines;
    screen_.window = screen.window;
    screen_.cursor_row = screen.cursor_row;
    screen_.cursor_col = screen.cursor_col;
    screen_.style = screen.style;
    screen_.buffer_mode = screen.buffer_mode;
    if (screen_.window == 0 && screen.cursor_row == screen.rows) {
      screen_.cursor_row = bottom;
    }
    if (have_v5_screen) {
      screen_.colour_fg = colour_fg;
      screen_.colour_bg = colour_bg;
      screen_.font = font;
      screen_.upper_colour_fg = upper_fg;
      screen_.upper_colour_bg = upper_bg;
      screen_.upper_font = upper_font;
      screen_.lower_cursor_row = lower_row;
      screen_.lower_cursor_col = lower_col;
    }
  }
  sync_screen_to_host();
  return true;
}

}  // namespace quendor
