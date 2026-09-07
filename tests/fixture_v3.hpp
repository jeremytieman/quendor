#pragma once

#include "quendor/types.hpp"

#include <vector>

namespace quendor::test {

/// Build a tiny public synthetic V3 story: prints "Hello", newline, quit.
/// Also includes one object with short name "box" for object/text smoke.
[[nodiscard]] std::vector<Byte> make_hello_v3();

}  // namespace quendor::test
