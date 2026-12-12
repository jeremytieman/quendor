# 0008 — V5 screen units and default colours

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-12 (PT) |
| **Related** | V5 stage layer 1; `docs/spec/02` §7.2 and §7.2.2; Standards §8.3 and §11 |

## Context

Version 5 adds screen width and height in units (`$22`, `$24`), a font cell (`$26`, `$27`), and default colours (`$2C` background, `$2D` foreground). The Standard does not pick the colour numbers or the unit scale for a character-cell interpreter. Flags 2 bits 3, 5, 7, and 8 ask for pictures, a mouse, sound, and menus. This build has none of those devices. Undo (bit 4) and colour (bit 6) are requests the interpreter must clear when it cannot honour them.

## Decision

1. One screen unit is one character. Width and height in units copy the character width and the line height, including 255 for an infinite height. The font of `'0'` is 1 by 1.
2. The default colours are white on black: background **2**, foreground **9**, unless the host supplies another pair. `$2C` is the background and `$2D` is the foreground.
3. Flags 1 bit 0 (colour) is set only when the host turns colour on. Pictures (bit 1) and sound (bit 5) stay clear.
4. On a Version 5 story, Flags 2 bits 3 (pictures), 5 (mouse), 7 (sound), and 8 (menus) are cleared. Bit 4 (undo) is cleared until `save_undo` is implemented, and bit 6 (colour) is cleared unless the host has turned colour on. Transcript and fixed-pitch (bits 0 and 1) are not touched by this mask.
5. The Unicode translation table length is the single byte in Standards §3.8.5.2.1, followed by that many words. A custom table replaces the default table for ZSCII 155 onward; it does not extend it. With no table, ZSCII 155–223 use Standards Table 1 and 224–251 stay undefined.

## Consequences

Hosts that can draw colour call `Vm::set_v4_header` with `colours` set and may replace the default pair. A Version 4 story does not receive `$22`–`$27` or `$2C`–`$2D`. Standard revision `$32`/`$33` stays 0.0 in this layer; the opcode layer is what may claim 1.0.

## Links

- `docs/spec/02-spec-story-file-and-containers.md` §7.2, §7.2.2, §7.3
- `docs/spec/02a-text-objects-and-dictionary.md` §8.6, §8.9.1
- `docs/decisions/0006-v4-interpreter-header.md`
- `docs/decisions/0007-v4-sound-noop.md`
