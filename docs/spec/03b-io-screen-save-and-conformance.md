# Virtual Z-Machine — Clean-Room Technical Specification (Quendor) (Part 2)

> **Continuation of** [`03-spec-virtual-z-machine.md`](03-spec-virtual-z-machine.md) / [`03a-opcodes-stack-and-objects.md`](03a-opcodes-stack-and-objects.md).  
> This part covers I/O streams (§9), screen model (§10 including fonts §10.7), input/read/parse (§11), and sound (§12). Continues in [`03c-save-quetzal-and-conformance.md`](03c-save-quetzal-and-conformance.md).

## 9. I/O streams

### 9.1 Output streams (§7)

| # | Role |
| --- | --- |
| 1 | Screen |
| 2 | Transcript |
| 3 | Memory table (V3+) |
| 4 | Command script of player input (V3+) |

- V1–2: stream 1 always on; stream 2 via Flags2 bit 0.
- V3+: `output_stream`; stream 2 also mirrored in Flags2 bit 0.
- Echo of player input: V1–5 to streams 1 and 2 (if 2 on); V6 to stream 1 only (game handles transcript).
- Stream 3: nested up to depth 16; while selected, **no** text to other selected streams; newline as ZSCII 13; on deselect, word 0 = character count.
- Stream 4: only commands/keypresses (ideally delays/clicks); not mistypes/deletes.
- Buffering (word-wrap) on streams 1–2: always on V1–3; default on V4+ via `buffer_mode`; upper window never buffered in V3–5.

### 9.2 Input streams (§10)

- 0 = keyboard; 1 = command file (same format as stream 4).
- `input_stream` selects; interpreter **MAY** also switch for testing.
- On stream 1, **SHOULD NOT** pause for `[MORE]`.

### 9.3 Auxiliary files (V5+)

Optional operands on EXT `save`/`restore`. Filename rules §7.6. Interpreters **MAY** omit file support (return failure / warn).

---

## 10. Screen model by version

### 10.1 Common

- Ideal minimum ~60×14 characters (§8.4). Height 255 ⇒ infinite (no `[MORE]`).
- V4+: write height/width chars to `$20`/`$21`; V5+: units to `$22`/`$24`; font metrics `$26`/`$27` (swapped in V6).

### 10.2 V1–V2 (§8.5)

Teletype: clear at start; cursor bottom-left; status line rules §8.2 / §10.2.1.

### 10.2.1 Status line (V1–3) — normative (Standards §8.2)

1. **Versions:** Status-line drawing is meaningful in **Versions 1–3** only. The 0OP opcode `show_status` is defined for Version 3 in Standards §15; if `show_status` is encountered in a later version, Quendor **MUST** treat it as **`nop`** (Wishbringer V5 release 23 accidentally contains it).
2. **Capability:** In Version 3, if the interpreter cannot produce a status line, it **MUST** set Flags 1 bit 4 (status line unavailable). Unless that bit is set by the interpreter, Quendor **MUST** draw the status line as follows.
3. **Left side:** Print the **short name** of the object whose number is in **global variable 0** (first global). Whenever the status line is printed, global 0 **MUST** contain a valid object number (interpreters **SHOULD** protect against violation). If the short name exceeds available room, Quendor **SHOULD** break at the last space and append `...` (Standards author suggestion; expect names up to at least 49 characters).
4. **Score vs time (Flags 1 bit 1):**
   - V1–2: always score games.
   - V3: Flags 1 bit 1 clear ⇒ **score game**; set ⇒ **time game**.
5. **Right side (if room):**
   - **Score game:** score = global 1 (assume −99…999), turns = global 2 (assume 0…9999). Preferred layout fits in 8 characters, e.g. `80/733` (score then `/` then turns), **right-aligned** on the status line.
   - **Time game:** hours = global 1 (0…23), minutes = global 2 (0…59). Display as `hours:minutes`, either 24-hour or 12-hour with `AM`/`PM` appended; the player **MUST** be able to distinguish e.g. 4am from 4pm. Preferred block fits in 8 characters (e.g. `12:03 PM`), **right-aligned**.
6. **When updated:** The status line **MUST** be redisplayed (a) when `show_status` executes, and (b) **immediately before** keyboard line input via `read` / `sread` in V1–3. It is **not** displayed merely because the game begins.
7. **Column placement (MUST-level restatement of §8.2):** Location/short name on the **left**; score/turns or time block on the **right**, right-aligned within the status line width (typically one full screen row above the upper window in V3). Quendor **MUST** reserve sufficient right-side columns for the 8-character score or time block when the screen is wide enough; when too narrow, truncate the left-side name first.

### 10.3 V3 (§8.6)

- Status line required unless Flags1 bit 4 set (unable); see §10.2.1.
- Upper/lower windows; `split_window` / `set_window`; upper cleared on split; optional upper (Flags1 bit 5).
- After restore: collapse upper to 0.
- Upper never scrolls.

### 10.4 V4–V5 (and V7–V8) (§8.7)

- Styles: Roman, Bold, Italic, Reverse, Fixed (VT100-like). Combinations optional; Standard 1.1 combination rules apply.
- Two windows; upper uses fixed pitch; buffering off in upper.
- V4: lower cursor always bottom line; V5: any line not under upper.
- `set_cursor` in upper only (V4/5); (1,1) top-left; illegal outside upper — practice: many games violate; **SHOULD** diagnose; **MAY** implicit-split (Standards recommendation).
- `erase_window −1`: clear, unsplit, select lower; cursor bottom-left (V4) or top-left (V5+).

### 10.5 V6 (§8.8) — factual host requirements

V6 is a **pixel** display with **eight windows** (0–7), properties, attributes, pictures, mouse, menus, true colour / transparency (1.1), and `buffer_screen`.

- Coordinates (y,x) in units; (1,1) top-left.
- Windows clip plotting; no ownership of pixels after draw.
- Attributes: wrapping, scrolling, copy-to-stream-2, buffered printing.
- 16+ properties (coords, size, cursor, margins, interrupt, style, colours, font, etc.).
- Pictures **not** in story file — Blorb or platform resources.
- `split_window` tiles windows 0 and 1 analogously to V4/5.
- Graphics and multi-window pixel output **require** a graphics-capable host surface. A pure character-cell TUI **cannot** fully implement V6 screen/graphics; Quendor **MUST** document that full V6 conformance implies GUI (or equivalent framebuffer) support on Linux hosts.

### 10.6 Colours (§8.3)

Colour codes −1..15 (and true-colour opcodes). Capability: Flags1 bit 0; defaults `$2C`/`$2D`. Transparent (15 / −4) V6-only background.

### 10.7 Fonts and `set_font` (EXT:4) — normative (Standards §8.1 / §15)

Font IDs (Standards §8.1.2):

| ID | Meaning |
| --- | --- |
| 0 | No change; return current font ID |
| 1 | Normal font |
| 2 | Picture font — **MUST** be treated as **unavailable** (Standards §8.1.4); selecting it **MUST** return **0** |
| 3 | Character graphics font |
| 4 | Fixed-pitch Courier-like font |

**`set_font` behaviour (MUST):**

1. If the requested font is **available**, select it for the current window (V6: optional window operand; −3 = current window per Standard 1.1) and **store** the **previous** font ID (always positive).
2. If the requested font is **unavailable**, do not change the font and **store 0**.
3. Font **2** is always unavailable under Quendor (§0.1.1). Beyond Zork depends on correct `set_font` availability returns (especially fonts 3/4).
4. Games **MUST NOT** use fonts other than 1 unless `set_font` has granted permission (Standard 1.0 rule).

---

## 11. Input (line, character, timed)

Cross-link: story-file lexical split/encode/search lives in `02-spec-story-file-and-containers.md` §10.5; **parse-buffer writes and full `read`/`tokenise`/`encode_text` algorithms are normative only here** (§11.1).

### 11.1 `read` / `sread` / `aread` / lexical analysis / `tokenise` / `encode_text` (normative)

Primary wording: Standards Document 1.1 §15 `read`, `tokenise`, `encode_text`; §13.6 lexical analysis; §3.7 dictionary encoding. Quendor **MUST** implement the algorithms below.

#### 11.1.0 Common preamble for line input

1. In Versions **1–3**, the status line **MUST** be redisplayed before reading (see §10.2.1).
2. Characters are read from the current input stream until a carriage return (or, in V5+, any terminating character from the terminating-characters table at header `$2E`, or CR).
3. Stored typed text **MUST** be reduced to **lower case**.
4. If input terminated by the player typing Enter/CR, a carriage return **MUST** be printed (cursor to next line). If interrupted (timeout), the cursor stays at the rightmost end of text typed so far.
5. Interpreters **SHOULD** halt with a suitable error if the text buffer is shorter than 3 bytes or the parse buffer shorter than 6 bytes ( overrun diagnostics ).

#### 11.1.1 Text buffer — Versions 1–4 (`sread`)

| Byte | Role |
| --- | --- |
| 0 | Maximum number of input letters the buffer can hold (**not** counting the terminating 0). Set by the game; interpreter **MUST** leave byte 0 unchanged and **MUST NOT** accept more than this many letters. |
| 1… | Characters stored as ZSCII, reduced to lower case. |
| — | Interpreter **MUST** write a terminating **zero** byte after the characters. No CR code is stored. |

If byte 0 contains *n*, the buffer **MUST** provide at least *n*+1 bytes (Inform “string array” of length *n*).

#### 11.1.2 Text buffer — Versions 5+ (`aread`)

| Byte | Role |
| --- | --- |
| 0 | Maximum number of input characters to accept. Set by the game; leave unchanged. |
| 1 | On entry: number of characters **already** in the buffer (preload / continuation). If byte 1 > 0, those characters are already present and input continues after them (Standards §15 `read`). The interpreter **MUST NOT** redisplay leftover characters (the game does, if desired). After input: store the number of characters actually typed (**not** counting the terminating character). |
| 2… | Character bytes (lower case). V5+ does **not** use a zero terminator in the same way as V1–4; the count in byte 1 is authoritative. (Some interpreters wrongly add a trailing 0; buffers **SHOULD** allow *n*+3 bytes.) |

**Store result (V5+):** terminating character ZSCII. Enter/CR **MUST** return **13** (even if the host delivered 10). Timed-out input **MUST** return **0**.

#### 11.1.3 Timed operands (V4+)

If operands `time` and `routine` are supplied and non-zero: every `time/10` seconds call `routine()` with no arguments. If it returns true: erase input (to zero / empty) and terminate with code 0. If it returns false but printed, the interpreter **SHOULD** redraw the input line so far before continuing.

#### 11.1.4 Parse buffer layout (all versions using lexical analysis)

Initially, **byte 0** of the parse buffer **MUST** hold the maximum number of textual words that can be parsed (set by the game). If this is *n*, the buffer **MUST** be at least `2 + 4*n` bytes.

After analysis:

| Offset | Size | Content |
| --- | --- | --- |
| byte 0 | 1 | Max words (unchanged; set by game) |
| byte 1 | 1 | Number of words parsed |
| byte 2 onward | 4 × word_count | One record per word (stop before exceeding max words) |

Each **4-byte word record**:

| Bytes | Content |
| --- | --- |
| 0–1 | Byte address of dictionary entry, or **0** if not found |
| 2 | Number of letters in the word |
| 3 | Position (byte offset) of the word’s first letter in the text buffer: **V1–4** — offset into the text area starting at byte 1 of the text buffer (first stored character); **V5+** — position among the character bytes starting at byte 2 of the text buffer. Follow Standards §15 `read` / `tokenise` exactly. |

In Versions 5+, if the parse-buffer operand is **zero**, lexical analysis **MUST** be omitted.

#### 11.1.5 Lexical analysis algorithm (MUST)

Uses the dictionary at header `$08` unless `tokenise` supplies another (see §11.1.6). Separators come from that dictionary’s header (`02` §10.2).

1. **Split** the text into words (Standards §13.6.1):
   - Spaces (ZSCII 32) divide words and are otherwise ignored.
   - Each word-separator character is its **own** word.
   - Example: `"fred,go fishing"` → `fred` / `,` / `go` / `fishing`.
2. **Encode** each word via dictionary encoding (`02` §8.8 / Standards §3.7): lower case; **no** abbreviations; pad with Z-character **5**; length **6** Z-characters (V1–3) or **9** (V4+); leave multi-Z-char constructions incomplete if they do not fit; V1–2 use shift-lock 4/5 when the next two characters share an alphabet.
3. **Search** the dictionary (binary search is appropriate for the sorted main dictionary; user dictionaries with negative entry counts are unsorted — linear search).
4. **Write** parse records per §11.1.4 (dict address 0 if not found, unless `tokenise` flag says otherwise).

#### 11.1.6 `tokenise` (VAR:251) — Version 5+

Operands: `text`, `parse`, optional `dictionary`, optional `flag`.

1. Perform the same lexical analysis as §11.1.5 into the supplied parse buffer, reading characters from the text buffer in the V5+ layout (§11.1.2) (or the buffer format appropriate to the story version).
2. If a non-zero `dictionary` operand is supplied, use that dictionary (same header/entry layout as the main dictionary). If the number of entries is given as **−n**, treat as *n* unsorted entries.
3. If `flag` is set: unrecognised words **MUST NOT** overwrite parse-buffer slots (leave prior contents unchanged). If `flag` is clear: unrecognised words get dictionary address **0**.

#### 11.1.7 `encode_text` (VAR:252) — Version 5+

Operands: `zscii-text`, `length`, `from`, `coded-text`.

Encode `length` ZSCII characters beginning at offset `from` in `zscii-text` into dictionary-form Z-encoded text (6 Z-chars / 4 bytes in V1–3; 9 Z-chars / 6 bytes in V4+) stored at `coded-text`, using the same encoding rules as §11.1.5 step 2 (Standards §15 `encode_text` / §3.7).

### 11.2 `read_char`

First operand **MUST** be 1. Optional timed pair as `read` (§11.1.3).

### 11.3 Timed capability

If timed input supported, set Flags1 bit 7 (V4+).

### 11.4 Mouse / menus (optional V5/V6)

Flags2 bits; header extension mouse coords; ZSCII 252–254. Clear capability bits if unsupported.

---

## 12. Sound (§9, `sound_effect`)

- Effects ≥3 from Blorb/resources; 1/2 = bleeps.
- Volume 1–8 or −1/255 loudest; repeats in high byte (V5+).
- Effects: 1 prepare, 2 start, 3 stop, 4 finish-with.
- Z-Spec §9.4.2 default model: one sample-like effect at a time with the stated interrupt rules; callback on natural end only.
- **Blorb amendment (Quendor elevation):** When sound resources are loaded from **Blorb**, Quendor **MUST** follow **Blorb Formal Specification 2.0.5**: samples and music are **separate channels** (a sample interrupts sample only; music interrupts music only). This **MUST** be treated as amending Z-Spec §9.4.2 for Blorb-backed resources. Cite: <https://eblong.com/zarf/blorb/blorb.html> / Blorb-Spec 2.0.5.
- Illegal to `save`/`save_undo` during sound interrupt routine (§6.1.1.3).
- V3: used by public historical titles via restricted forms; repeats unsupported.

---

---

## Continued

Save/restore/Quetzal (§13), randomness, termination, error handling (§16.3), version matrix, conformance, open questions, and references continue in [`03c-save-quetzal-and-conformance.md`](03c-save-quetzal-and-conformance.md).
