# 0006 — V4 interpreter header

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-11 (PT) |
| **Related** | V4 stage layer 1; `docs/spec/02` §7.2.2 and §7.7; `docs/spec/03` §3.4 |

## Context

Version 4 requires the interpreter to fill header fields the story file does not: interpreter number (`$1E`), interpreter version (`$1F`), screen height in lines (`$20`), screen width in characters (`$21`), and Flags 1 capability bits. The Standard lists Infocom’s historical interpreter numbers and does not assign one to a new implementation. Flags 1 in Version 4 is entirely a capability mask. Quendor’s elevation still requires `$32`/`$33` to stay 0 until every Standard 1.1 behaviour being claimed is actually present.

## Decision

1. Interpreter number is **6** (the Standard’s IBM PC value). Version 4 desk games that still branch on the number are aiming at a character-cell machine, and 6 is that entry in `docs/spec/02` §7.7. Interpreter version byte is **1** for this stage.
2. Until a host reports a real size, the header is **24 lines by 80 characters**. A host overwrites both bytes when it knows the window. **255** in the height byte means an infinite screen, as in the Standard.
3. Flags 1 bits that this build can honour are bold (bit 2), italic (bit 3), fixed-pitch style (bit 4), and timed input (bit 7). They are written only when the host turns that feature on. Colour (bit 0), pictures (bit 1), sound (bit 5), and the unassigned bit 6 are cleared. Versions 1–3 do not use this mask; their Flags 1 path is unchanged.
4. Standard revision `$32`/`$33` stays **0.0**. V4 text does not include colour, Unicode, undo, or the rest of 1.1, so claiming 1.1 would violate the honest-revision elevation.

## Consequences

`Vm::set_v4_header` stores the values and writes them on load, restart, restore, and on the call itself when a Version 4+ story is already loaded. A Version 1–3 story is left byte-for-byte on `$01` and `$1E`–`$21`. Later hosts (Linux TUI, Android) report the live screen size and turn on the style and timed-input bits they implement.

## Links

- `docs/spec/02-spec-story-file-and-containers.md` §7.2.2, §7.7
- `docs/spec/03-spec-virtual-z-machine.md` §3.4
- `docs/plan/01-implementation-plan.md` §1.4 (honest `$32`/`$33`)
