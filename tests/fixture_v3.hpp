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
/// Table at $0460; word 0 must become character count.
[[nodiscard]] std::vector<Byte> make_stream3_v3();

/// show_status then quit — G00=1 (obj "box"), G01=80, G02=733 score game.
[[nodiscard]] std::vector<Byte> make_status_v3();

/// sread into text@$0400 parse@$0440 with dict words "look" and ","; then quit.
[[nodiscard]] std::vector<Byte> make_sread_v3();

/// Pre-filled V1–4 text buffer + VAR tokenise (0xFB) into parse@$0440; then quit.
[[nodiscard]] std::vector<Byte> make_tokenise_v3();

/// Like make_tokenise_v3 but tokenise flag=1; parse slot for unknown word pre-seeded.
[[nodiscard]] std::vector<Byte> make_tokenise_flag_v3();

/// V5 sread into the V5 text buffer (count at byte 1, chars at byte 2).
[[nodiscard]] std::vector<Byte> make_sread_v5();

/// V5 tokenise of a pre-filled buffer. Byte 0 is 120 ('x') so a position of 0
/// would echo that byte. First word's position must be 2.
[[nodiscard]] std::vector<Byte> make_tokenise_v5();

/// V3: save (branch success over quit), print "S", quit. Exercises Quetzal write.
[[nodiscard]] std::vector<Byte> make_save_v3();

/// V3: call routine that pushes local + save; then restore path via host slot.
/// Main: call routine; on return quit. Routine: save; rtrue.
[[nodiscard]] std::vector<Byte> make_save_in_call_v3();

/// V3: restore, branch to print "Y" on success, else print "N", quit.
/// The branch byte (IFhd resume PC for a successful restore into this story)
/// is at 0x04C1.
[[nodiscard]] std::vector<Byte> make_restore_v3();

/// random -4, then five `random 4` into G01..G05, random 0, two `random 7`,
/// random 0x8000, then `random 5` into G10.
[[nodiscard]] std::vector<Byte> make_random_seq_v3();

/// Eight `random 4` results stored in G00..G07. No internal seed.
[[nodiscard]] std::vector<Byte> make_random_draws_v3();

/// Six `random 10` into G00..G05, then six `random 100` into G06..G11.
/// No internal seed; pair with `seed_random(12345)`.
[[nodiscard]] std::vector<Byte> make_random_fixed_v3();

/// Seeds with random -5000, then counts `random G01` into a word histogram
/// at $0100. G00 is the dec_chk counter (samples-1). G01 is the range.
[[nodiscard]] std::vector<Byte> make_random_hist_v3();

/// random -6; random 6 -> G01; failed restore falls through; random 6 -> G02.
[[nodiscard]] std::vector<Byte> make_random_restore_v3();

/// Signed jl/jg/inc_chk/dec_chk. Results in G00..G03; G05 and G06 are mutated.
[[nodiscard]] std::vector<Byte> make_signed_ops_v3();

/// call 0 -> G00; call routine (local init 0x42) -> G01; call with arg 7 -> G02.
[[nodiscard]] std::vector<Byte> make_call_locals_v3();

/// sread, print "out of a possible 400", sread, quit. G01=10, G02=5, object "box".
[[nodiscard]] std::vector<Byte> make_score_probe_v3();

/// sread, print a line with no maximum, quit.
[[nodiscard]] std::vector<Byte> make_score_probe_nomatch_v3();

/// sread then an infinite jump. The probe hits its instruction budget.
[[nodiscard]] std::vector<Byte> make_score_probe_loop_v3();

/// sread then quit.
[[nodiscard]] std::vector<Byte> make_score_probe_quit_v3();

/// sread, save (branch over quit), quit.
[[nodiscard]] std::vector<Byte> make_score_probe_save_v3();

/// sread, divide by zero.
[[nodiscard]] std::vector<Byte> make_score_probe_fatal_v3();

/// sread, random 100 -> G03, print the possible-score phrase, quit.
[[nodiscard]] std::vector<Byte> make_score_probe_rng_v3();

}  // namespace quendor::test
