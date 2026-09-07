#pragma once

#include "quendor/types.hpp"

#include <vector>

namespace quendor::test {

/// Build a tiny public synthetic V3 story: prints "Hello", newline, quit.
/// Also includes one object with short name "box" for object/text smoke.
[[nodiscard]] std::vector<Byte> make_hello_v3();

/// V3 story exercising Spec §4.2.3 varnum operands (store/inc/load/pull).
/// Leaves G00==8, G01==8, G02==9 after quit (see test_vm_varnum_operands).
[[nodiscard]] std::vector<Byte> make_varnum_v3();

/// Stream 3 memory capture: select stream 3, print "Hi", deselect, quit.
/// Table at $0480; word 0 must become character count.
[[nodiscard]] std::vector<Byte> make_stream3_v3();

/// show_status then quit — G00=1 (obj "box"), G01=80, G02=733 score game.
[[nodiscard]] std::vector<Byte> make_status_v3();

/// sread into text@$0460 parse@$0470 with dict words "look" and ","; then quit.
[[nodiscard]] std::vector<Byte> make_sread_v3();

}  // namespace quendor::test
