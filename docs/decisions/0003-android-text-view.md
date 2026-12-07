# 0003 — Android lower window wraps in the text view

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-07 (PT) |
| **Related** | Android text MVP; `docs/spec/03b` §9.1 and §10.2.1; Flags 1 bit 6 |

## Context

The V3 lower window is a scrolling transcript. The Standard's word wrap is a character column buffer. The Android text MVP is a phone UI: a fixed status bar and a scrolling story view, with the player supplying their own story file.

A second character-grid renderer in the Android host would duplicate the Linux TUI and fight the platform text layout (font size, insets, rotation). V3 games in this pause print prose into the lower window. `split_window` is already a no-op in the core for this pause.

## Decision

1. The Android host appends stream-1 text to a scrolling text view. The view wraps on its width. The core does not count columns for this host.
2. The status bar is a fixed row above that view. The location is on the left and is the first text to be ellipsized. The right side is the core's `Score: N/MAX   Moves: M` or `Time: ...` string.
3. The default font is proportional. The host sets Flags 1 bit 6 (variable-pitch default) through the generic `Vm::set_display_caps` hook. Flags 1 bit 4 stays clear because the status line exists. Bit 5 stays clear because this host does not offer screen splitting. When the game sets Flags 2 bit 1, the transcript switches to a monospace face.
4. Story files are chosen with the Storage Access Framework (`ACTION_OPEN_DOCUMENT`). The interpreter does not ship story files.
5. Rotation keeps the running machine in the activity's view model. Process death reloads a host session image (story, memory, stack, RNG, and the score-probe cache). That image is not a Quetzal save and is not offered as one.

## Consequences

Prose wraps to the screen. Spacing that assumed a fixed character cell can look different until the game sets the fixed-pitch flag. The Linux TUI is unchanged and still wraps on terminal columns. Quetzal, the hidden score probe, and the other Quendor elevations are unchanged. The score probe runs inside the core before the host is asked for a line, so this host does not special-case it.

## Links

- `docs/spec/03b-io-screen-save-and-conformance.md` §9.1, §10.2.1
- `docs/plan/01-implementation-plan.md` §2.3
- `docs/decisions/0001-v3-testing-pause.md`
