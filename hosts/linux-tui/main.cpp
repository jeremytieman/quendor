#include <cstdio>
#include <iostream>
#include <string>

#include "quendor/host_port.hpp"
#include "quendor/text.hpp"
#include "quendor/version.hpp"
#include "quendor/vm.hpp"

namespace {

class StdioHost final : public quendor::HostPort {
 public:
  void print_char(std::uint16_t zscii) override {
    if (zscii == 13) {
      std::fputc('\n', stdout);
    } else if (zscii >= 32 && zscii < 127) {
      std::fputc(static_cast<int>(zscii), stdout);
    } else if (zscii != 0) {
      std::fputc('?', stdout);
    }
  }

  void draw_status(const std::string& left, const std::string& right) override {
    std::fprintf(stderr, "\r\033[7m %-40.40s %8s \033[0m\n", left.c_str(), right.c_str());
  }

  bool read_line(std::string& out) override {
    out.clear();
    if (!std::getline(std::cin, out)) {
      return false;
    }
    return true;
  }

  void transcript_char(std::uint16_t zscii) override {
    if (zscii == 13) {
      std::fputc('\n', stderr);
    } else if (zscii >= 32 && zscii < 127) {
      std::fputc(static_cast<int>(zscii), stderr);
    }
  }

  void record_input_char(std::uint16_t zscii) override {
    (void)zscii;
  }

  void fatal(const std::string& message) override {
    std::fprintf(stderr, "quendor: fatal: %s\n", message.c_str());
  }
};

void usage(const char* argv0) {
  std::fprintf(stderr,
               "Usage: %s [--run] <story.z3|story.z5>\n"
               "  (default) load and print header smoke info\n"
               "  --run     execute until quit / need-input / error\n",
               argv0);
}

}  // namespace

int main(int argc, char** argv) {
  bool run = false;
  const char* path = nullptr;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--run") {
      run = true;
    } else if (a == "--help" || a == "-h") {
      usage(argv[0]);
      return 0;
    } else if (a[0] == '-') {
      std::fprintf(stderr, "unknown option: %s\n", a.c_str());
      usage(argv[0]);
      return 2;
    } else {
      path = argv[i];
    }
  }

  if (!path) {
    std::printf("quendor %s — thin Linux host (P2 I/O + parse)\n", quendor::version());
    std::printf("Pass a story path to load. See docs/plan/ and docs/decisions/0001.\n");
    usage(argv[0]);
    return 0;
  }

  StdioHost host;
  quendor::Vm vm(host);
  std::string err;
  if (!vm.load_file(path, &err)) {
    std::fprintf(stderr, "load failed: %s\n", err.c_str());
    return 1;
  }

  const auto& h = vm.header();
  std::fprintf(stderr,
               "Loaded V%d release %u serial '%s' static=$%04x high=$%04x pc=$%04x\n",
               static_cast<int>(h.version), static_cast<unsigned>(h.release), h.serial,
               static_cast<unsigned>(h.static_memory), static_cast<unsigned>(h.high_memory),
               static_cast<unsigned>(h.initial_pc));

  if (!run) {
    try {
      if (h.object_table != 0) {
        const auto name_addr = vm.objects().short_name_addr(1);
        const std::string name =
            quendor::decode_ztext_string(vm.memory(), h, name_addr);
        std::fprintf(stderr, "Object 1 short name: \"%s\"\n", name.c_str());
      }
    } catch (...) {
    }
    return 0;
  }

  for (;;) {
    const auto st = vm.run();
    std::fflush(stdout);
    if (st == quendor::RunState::NeedInput) {
      std::string line;
      if (!host.read_line(line)) {
        std::fprintf(stderr, "\n[stopped: EOF on input]\n");
        return 0;
      }
      if (!vm.provide_input(line)) {
        std::fprintf(stderr, "\n[error] provide_input failed\n");
        return 1;
      }
      continue;
    }
    switch (st) {
      case quendor::RunState::StoppedQuit:
        return 0;
      case quendor::RunState::StoppedError:
        std::fprintf(stderr, "\n[error] %s\n", vm.last_error().c_str());
        return 1;
      case quendor::RunState::Running:
        std::fprintf(stderr, "\n[stopped: instruction limit]\n");
        return 0;
      case quendor::RunState::NeedInput:
        break;
    }
    return 0;
  }
}
