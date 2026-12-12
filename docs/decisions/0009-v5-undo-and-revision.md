# 0009 — V5 undo, shifts, and Standard revision

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-12 (PT) |
| **Related** | V5 stage layer 2; Standards §15 `save_undo`, `log_shift`, `art_shift`; `docs/spec/03c` §13.1 and §18 |

## Context

`save_undo` has to capture the dynamic memory, the call stack, the evaluation stack, and the PC, then return 1. `restore_undo` resumes that point and the saved `save_undo` returns 2. The Standard leaves the number of slots open, says a shift outside −15..+15 is undefined, and says `save` / `save_undo` inside a timed-input routine are illegal. Standard 1.1 also adds `set_true_colour` and `buffer_screen`, which this text build does not draw.

## Decision

1. One undo slot. A new `save_undo` replaces it. `restore_undo`, `restart`, and Quetzal `restore` discard it. The slot is not written into the process-death session image.
2. The snapshot is taken before the result is stored. Success stores 1. A restore loads that snapshot and stores 2. Failure with undo enabled stores 0. Undo disabled stores −1 and clears Flags 2 bit 4.
3. `restore_undo` drops the timed-input interrupt bookkeeping after it loads the snapshot. A restore that began inside the interrupt routine therefore cannot return into the abandoned `read`. The same cleanup already applies to Quetzal `restore`. It does not redraw the screen: the live split, cursor, colours, and font stay. Quetzal `restore` still collapses the screen, because that save has none. `save_undo` inside a timed-input routine is reported and still records the slot.
4. A shift by 16 or more, or by −16 or less, is defined: a logical shift yields 0, an arithmetic left shift yields 0, and an arithmetic right shift yields 0 or `$FFFF` according to the sign. Counts in −15..+15 follow the Standard. The operation is done on an unsigned 32-bit temporary so a 16-bit shift is not a language-level shift.
5. Header `$32`/`$33` is **1.0** on Version 5. `print_unicode` and `check_unicode` are real. `set_true_colour`, `buffer_screen`, and the Version 6 picture and window opcodes are accepted and do nothing (a store result is 0). Revision 1.1 is not claimed.
6. Extended `save` / `restore` with no operands is the Quetzal game save. With operands, the table is an auxiliary file. An omitted `prompt` asks the host to confirm the name. `copy_table` with a zero destination and a negative size clears the absolute length.
7. Version 5 has one current colour pair (Standards §8.3). `set_colour` updates that pair, and `set_window` keeps it. A separate pair per window is a Version 6 rule and is not used here. `check_unicode` reports a surrogate (`U+D800`–`U+DFFF`) as neither printable nor input. A line delivered after `read` returns only when the terminator is newline or a code from the `$2E` table.

## Consequences

`throw` unwinds real frames and also drops interrupt records that belonged to frames it discarded. Fonts 1, 3, and 4 are available; font 2 stores 0. A host that paints colour and font 3 does that from `screen_set_colour` and `screen_set_font`. The session image keeps the Version 5 colours, fonts, lower-window cursor, and a pending `aread` store variable so a resumed line still stores its terminator.

## Links

- `docs/spec/03a-opcodes-stack-and-objects.md` §5.6
- `docs/spec/03b-io-screen-save-and-conformance.md` §10.7 and §11.1
- `docs/spec/03c-save-quetzal-and-conformance.md` §13.1 and §18
- `docs/decisions/0006-v4-interpreter-header.md`
- `docs/decisions/0008-v5-screen-units-and-colours.md`
