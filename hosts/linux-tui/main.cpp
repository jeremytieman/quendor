#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "quendor/host_port.hpp"
#include "quendor/text.hpp"
#include "quendor/version.hpp"
#include "quendor/vm.hpp"

namespace {

class StdioHost final : public quendor::HostPort {
 public:
  std::string save_path = "quendor.sav";
  std::string restore_path = "quendor.sav";
  bool prompt_paths = true;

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

  void record_input_char(std::uint16_t zscii) override { (void)zscii; }

  bool save_quetzal(const std::vector<std::uint8_t>& data) override {
    std::string path = save_path;
    if (prompt_paths) {
      std::fprintf(stderr, "\n[save] path [%s]: ", save_path.c_str());
      std::fflush(stderr);
      std::string line;
      if (std::getline(std::cin, line) && !line.empty()) {
        path = line;
        save_path = line;
        restore_path = line;
      }
    }
    std::ofstream out(path, std::ios::binary);
    if (!out) {
      std::fprintf(stderr, "quendor: cannot write save '%s'\n", path.c_str());
      return false;
    }
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!out) {
      std::fprintf(stderr, "quendor: write failed for '%s'\n", path.c_str());
      return false;
    }
    std::fprintf(stderr, "[save] wrote %zu bytes to '%s'\n", data.size(), path.c_str());
    return true;
  }

  bool restore_quetzal(std::vector<std::uint8_t>& out_bytes) override {
    std::string path = restore_path;
    if (prompt_paths) {
      std::fprintf(stderr, "\n[restore] path [%s]: ", restore_path.c_str());
      std::fflush(stderr);
      std::string line;
      if (std::getline(std::cin, line) && !line.empty()) {
        path = line;
        restore_path = line;
        save_path = line;
      }
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
      std::fprintf(stderr, "quendor: cannot read save '%s'\n", path.c_str());
      return false;
    }
    in.seekg(0, std::ios::end);
    const auto sz = in.tellg();
    if (sz < 0) {
      return false;
    }
    in.seekg(0, std::ios::beg);
    out_bytes.resize(static_cast<std::size_t>(sz));
    in.read(reinterpret_cast<char*>(out_bytes.data()), sz);
    if (!in) {
      std::fprintf(stderr, "quendor: read failed for '%s'\n", path.c_str());
      return false;
    }
    std::fprintf(stderr, "[restore] read %zu bytes from '%s'\n", out_bytes.size(), path.c_str());
    return true;
  }

  void fatal(const std::string& message) override {
    std::fprintf(stderr, "quendor: fatal: %s\n", message.c_str());
  }
};

void usage(const char* argv0) {
  std::fprintf(stderr,
               "Usage: %s [--run] [--save-file PATH] [--no-save-prompt] <story>\n"
               "  (default) load and print header smoke info\n"
               "  --run              execute until quit / need-input / error\n"
               "  --save-file PATH   default Quetzal path (also restore)\n"
               "  --no-save-prompt   use path without prompting\n",
               argv0);
}

}  // namespace

int main(int argc, char** argv) {
  bool run = false;
  const char* path = nullptr;
  StdioHost host;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--run") {
      run = true;
    } else if (a == "--help" || a == "-h") {
      usage(argv[0]);
      return 0;
    } else if (a == "--no-save-prompt") {
      host.prompt_paths = false;
    } else if (a == "--save-file" && i + 1 < argc) {
      host.save_path = argv[++i];
      host.restore_path = host.save_path;
    } else if (a[0] == '-') {
      std::fprintf(stderr, "unknown option: %s\n", a.c_str());
      usage(argv[0]);
      return 2;
    } else {
      path = argv[i];
    }
  }

  if (!path) {
    std::printf("quendor %s — thin Linux host (P3 Quetzal)\n", quendor::version());
    std::printf("Pass a story path to load. See docs/plan/ and docs/decisions/0001.\n");
    usage(argv[0]);
    return 0;
  }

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
