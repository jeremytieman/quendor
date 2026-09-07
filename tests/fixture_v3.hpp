#pragma once

#include "quendor/types.hpp"

#include <vector>

namespace quendor::test {

/// Build a tiny public synthetic V3 story: prints "Hello", newline, quit.
/// Also includes one object with short name "box" for object/text smoke.
[[nodiscard]] std::vector<Byte> make_hello_v3();

/// V3 story exercising Spec §4.2.3 varnum operands (store/inc/load/pull).
/// Leaves G00==43, G01==9 after quit (see test_vm_varnum_operands).
[[nodiscard]] std::vector<Byte> make_varnum_v3();

}  // namespace quendor::test
