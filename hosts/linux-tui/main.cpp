#include <cstdio>

#include "quendor/version.hpp"

// Thin Linux TUI host stub (P0). Real terminal I/O arrives with P2+.
int main(int argc, char** argv) {
  (void)argc;
  (void)argv;
  std::printf("quendor %s — Linux TUI stub (not yet playable)\n", quendor::version());
  std::printf("Shared core only; no story load yet. See docs/plan/ and docs/decisions/0001.\n");
  return 0;
}
