# Virtual Z-Machine — Clean-Room Technical Specification (Quendor) (Part 1b)

> **Continuation of** [`03-spec-virtual-z-machine.md`](03-spec-virtual-z-machine.md).  
> This part covers the opcode catalog (§5, including incorporation §5.0), call/return (§6), object model (§7 including props §7.4), and text encoding (§8). Continues in [`03b-io-screen-save-and-conformance.md`](03b-io-screen-save-and-conformance.md).

## 5. Opcode catalog (normative behaviour by group)

### 5.0 Incorporation by reference (normative)

1. **Z-Machine Standards Document 1.1 §§14–15** are normative **by incorporation** for opcode numbers, store/branch flags, version gates, and the full semantic dictionary. Quendor **MUST** implement every opcode legal for a claimed version per those sections.
2. **Quetzal 1.4** is normative by incorporation for save interchange (Quendor **MUST**; see §0.1.1 and §13.2).
3. Quendor tables in this §5 are **indexes and Quendor deltas only**. Where a table row summarises behaviour, the Standards §15 entry remains authoritative except for documented elevations in §0.1.1.
4. Absent detail in a Quendor table row → implement per Standards §15 (and §14 for encoding/gates).

### 5.1 Version legend in tables

- Blank V column ⇒ from Version 1 unless noted.
- `4`, `5`, `6` ⇒ first legal version.
- `5/*`, `6/*` ⇒ Standards-era additions (1.0/1.1); story **SHOULD** check `$32`/`$33` before use.
- `[illegal]` ⇒ not legal in that version.

### 5.2 2OP opcodes

| Op | Name | St | Br | V | Normative behaviour |
| --- | --- | --- | --- | --- | --- |
| 1 | `je` | | * | | Branch if first equals any later operand. 1-operand form not permitted. VAR form may pass up to 4 operands. |
| 2 | `jl` | | * | | Signed `<` |
| 3 | `jg` | | * | | Signed `>` |
| 4 | `dec_chk` | | * | | Indirect dec; branch if now `<` value |
| 5 | `inc_chk` | | * | | Indirect inc; branch if now `>` value |
| 6 | `jin` | | * | | Branch if parent(obj1)==obj2 |
| 7 | `test` | | * | | Branch if `(bitmap & flags) == flags` |
| 8 | `or` | * | | | Bitwise OR |
| 9 | `and` | * | | | Bitwise AND |
| 10 | `test_attr` | | * | | Branch if attribute set |
| 11 | `set_attr` | | | | Set attribute |
| 12 | `clear_attr` | | | | Clear attribute |
| 13 | `store` | | | | Indirect store (stack in-place if var 0) |
| 14 | `insert_obj` | | | | Make object first child of destination; children move with it |
| 15 | `loadw` | * | | | Word at `array+2*index` (static/dynamic) |
| 16 | `loadb` | * | | | Byte at `array+index` |
| 17 | `get_prop` | * | | | See §7.4: length 1 → low byte; length 2 → BE word; absent → default; other length → Q-ERR-3 |
| 18 | `get_prop_addr` | * | | | Addr of prop data or 0 |
| 19 | `get_next_prop` | * | | | Next prop number; 0=first; illegal if prop missing |
| 20 | `add` | * | | | Signed + |
| 21 | `sub` | * | | | Signed − |
| 22 | `mul` | * | | | Signed × |
| 23 | `div` | * | | | Signed ÷; /0 → halt |
| 24 | `mod` | * | | | Signed remainder; /0 → halt |
| 25 | `call_2s` | * | | 4 | Call with 1 arg; store |
| 26 | `call_2n` | | | 5 | Call with 1 arg; discard |
| 27 | `set_colour` | | | 5 | FG/BG; V6 optional window |
| 28 | `throw` | | | 5/6 | Unwind to caught frame; return value |

### 5.3 1OP opcodes

| Op | Name | St | Br | V | Behaviour |
| --- | --- | --- | --- | --- | --- |
| 0 | `jz` | | * | | Branch if a==0 |
| 1 | `get_sibling` | * | * | | Store sibling; branch if ≠0 |
| 2 | `get_child` | * | * | | Store child; branch if ≠0 |
| 3 | `get_parent` | * | | | Store parent |
| 4 | `get_prop_len` | * | | | Length of property at address; `@get_prop_len 0` **MUST** return 0 |
| 5 | `inc` | | | | Indirect +1 |
| 6 | `dec` | | | | Indirect −1 |
| 7 | `print_addr` | | | | Print Z-string at byte address |
| 8 | `call_1s` | * | | 4 | Call; store |
| 9 | `remove_obj` | | | | Detach from parent |
| 10 | `print_obj` | | | | Print short name |
| 11 | `ret` | | | | Return value |
| 12 | `jump` | | | | Unconditional; offset as branch formula; not a branch opcode |
| 13 | `print_paddr` | | | | Print at packed address |
| 14 | `load` | * | | | Indirect load |
| 15 | `not` / `call_1n` | * / — | | 1–4 / 5+ | V1–4: bitwise NOT store; V5+: `call_1n` discard |

### 5.4 0OP opcodes

| Op | Name | Notes |
| --- | --- | --- |
| 0 | `rtrue` | Return 1 |
| 1 | `rfalse` | Return 0 |
| 2 | `print` | Literal string |
| 3 | `print_ret` | Print string, newline, return 1 |
| 4 | `nop` | V1; unused historically |
| 5 | `save` | V1–3 branch; V4 store; V5+ **illegal** as 0OP (use EXT) |
| 6 | `restore` | Same version pattern as save |
| 7 | `restart` | Restore story; preserve Flags2 bits 0–1; reset Rst header |
| 8 | `ret_popped` | Return pulled stack value |
| 9 | `pop` / `catch` | V1–4: discard TOS; V5/6: `catch` → frame cookie |
| 10 | `quit` | Exit immediately (no confirm by interpreter) |
| 11 | `new_line` | Print CR (ZSCII 13) |
| 12 | `show_status` | V1–3 meaningful; later versions **MUST** nop; see §10.2.1 |
| 13 | `verify` | Checksum from `$40` for header length; branch if match |
| 14 | *(extended)* | `$BE` prefix |
| 15 | `piracy` | Branch gullibly (always “genuine”) |

### 5.5 VAR opcodes

| Op | Name | V | Behaviour summary |
| --- | --- | --- | --- |
| 0 | `call` / `call_vs` | 1 / 4 | Call ≤3 args; store |
| 1 | `storew` | | Write word in dynamic |
| 2 | `storeb` | | Write byte in dynamic |
| 3 | `put_prop` | | See §7.4: length 1 → low byte; length 2 → BE word; other length → Q-ERR-3 |
| 4 | `sread` / `aread` | 1 / 5 | Line input (+ timed); V5+ stores terminator |
| 5 | `print_char` | | Output ZSCII |
| 6 | `print_num` | | Signed decimal |
| 7 | `random` | | See §12 |
| 8 | `push` | | Push |
| 9 | `pull` | 1 / 6 | Pull to var; V6 may pull user stack → result |
| 10 | `split_window` | 3 | Split upper height; V3 clears upper |
| 11 | `set_window` | 3 | Select window |
| 12 | `call_vs2` | 4 | Call ≤7 args; store; 2 type bytes |
| 13 | `erase_window` | 4 | Erase; −1 unsplit+clear; −2 clear |
| 14 | `erase_line` | 4/6 | See §15 |
| 15 | `set_cursor` | 4/6 | Position; V6 window; V6 −1/−2 cursor off/on |
| 16 | `get_cursor` | 4/6 | Write row/col to array |
| 17 | `set_text_style` | 4 | 0 Roman; 1 rev; 2 bold; 4 italic; 8 fixed; combinations §8.7.1.3 / 1.1 |
| 18 | `buffer_mode` | 4 | Lower-window word wrap buffer; V6 undefined |
| 19 | `output_stream` | 3+ | ±select streams; stream 3 needs table |
| 20 | `input_stream` | 3 | Select input 0/1 |
| 21 | `sound_effect` | 5/3 | See §12 |
| 22 | `read_char` | 4 | Single char (+ timed) |
| 23 | `scan_table` | 4 | Search table; store+branch |
| 24 | `not` | 5/6 | Bitwise NOT |
| 25 | `call_vn` | 5 | Call ≤3; discard |
| 26 | `call_vn2` | 5 | Call ≤7; discard |
| 27 | `tokenise` | 5 | Lexical analysis |
| 28 | `encode_text` | 5 | Dictionary encoding |
| 29 | `copy_table` | 5 | Copy/zero; overlap rules in §15 |
| 30 | `print_table` | 5 | Rectangle of ZSCII |
| 31 | `check_arg_count` | 5 | Branch if arg N was supplied |

### 5.6 EXT opcodes (Version ≥ 5; `$BE` + number)

| Ext | Name | V | Behaviour summary |
| --- | --- | --- | --- |
| 0 | `save` | 5 | Optional table/bytes/name/prompt; store 0/1/2 |
| 1 | `restore` | 5 | Optional aux file; 0 fail; else resume |
| 2 | `log_shift` | 5 | Logical shift; places −15..+15 |
| 3 | `art_shift` | 5 | Arithmetic shift |
| 4 | `set_font` | 5/6 | See §10.7 fonts; store previous ID or 0 if unavailable |
| 5–8 | pictures/margins | 6 | `draw_picture`, `picture_data`, `erase_picture`, `set_margins` |
| 9 | `save_undo` | 5 | Internal; −1 if unavailable |
| 10 | `restore_undo` | 5 | Restore undo |
| 11 | `print_unicode` | 5/* | Unicode output |
| 12 | `check_unicode` | 5/* | Capability bits |
| 13 | `set_true_colour` | 5/* | 15-bit colour |
| 16–28 | V6 window/UI | 6 | move/size/style/props/scroll/mouse/menu/form/picture_table |
| 29 | `buffer_screen` | 6/* | Backing-store control |

---

## 6. Call/return and stack frames

### 6.1 Routine encoding (§5)

- Routine at packed-aligned address.
- First byte: number of locals (0–15).
- V1–4: that many initial word values follow.
- V5+: locals init to 0 (no initial words in header).
- Code begins immediately after header. No end marker.

**Initial execution:**

- V6: call packed “main” at header `$06`; returning is illegal.
- Other versions: PC = byte address in `$06`; environment has no locals; return illegal → use `quit`.

### 6.2 Calling (§6.4)

Triggers: call opcodes; timed input; sound end (V5+); V6 startup; V6 newline interrupt.

- Args: 0–3 (V1–3) or 0–7 (V4+).
- Call packed address **0**: no-op, return false.
- Otherwise calling a non-routine is illegal.
- Args write into locals 1..n; excess args discarded; missing locals keep initials.
- All routines return a value (true=1, false=0).

### 6.3 Stack discipline (§6.3)

- Empty at start of each routine; illegal to pull without prior push in that frame’s evaluation stack.
- On return, leftover evaluation stack of the frame is discarded.
- Minimum stack budget historically: sum of (4 + #locals) per frame + game stack `< 1024`. Modern games need more; Quendor **SHOULD** provide a large stack (e.g. ≥ 32768 words evaluation+frames combined, as contemporary practice).

### 6.4 catch / throw

- `catch` returns a stack-frame index (Quetzal §6.2: number of frames on system stack).
- `throw value frame` restores that frame depth and returns `value` as if from the catching routine.

### 6.5 User stacks (V6 only) (§6.6)

Table in dynamic memory; first word = spare slots. Push/pop via V6 opcodes. Underflow not checked by VM.

**Open:** exact push growth direction not fully spelled out in Standards; see companion open questions.

---

## 7. Object model (VM level)

### 7.1 Structure (§12)

- Object table address: header `$0A`.
- Property defaults: 31 words (V1–3) or 63 (V4+).
- Objects numbered from 1; **0 means nothing**.
- V1–3: ≤255 objects, 9-byte entries (32 attrs + parent/sibling/child bytes + prop ptr).
- V4+: ≤65535 objects, 14-byte entries (48 attrs + parent/sibling/child words + prop ptr).
- Attributes packed MSB-first.
- Property tables: short name header + properties in **descending** number order.
- V1–3 size byte: `32*(datalen−1) + propnum`; terminator 0.
- V4+ size encoding per §12.4.2; length 0 in two-byte form means **64** (§12.4.2.1.1).

### 7.2 Tree operations

| Opcode | MUST behaviour |
| --- | --- |
| `insert_obj O D` | O becomes first child of D; former child becomes sibling of O |
| `remove_obj O` | Detach O from parent; children stay with O |
| `jin` / `get_*` | As §15 |

Tree well-foundedness is the **game’s** responsibility (§12.5). Interpreters **MAY** detect corruption for diagnostics.

### 7.3 Illegal object operands

Standards §15.3: behaviour on illegal object numbers (including 0) is **undefined** for compliance, but Appendix A **RECOMMENDS** detectable errors with selectable verbosity. Quendor **SHOULD** provide Appendix A four-level error modes. Note: some released post-Infocom games touch object 0; silent ignore was historical practice.

### 7.4 Property value I/O — `get_prop` / `put_prop` (normative)

Per Standards §15 `get_prop` / `put_prop`, with Quendor packing rules made explicit:

#### 7.4.1 `get_prop` object property → (result)

1. If the object has no such property, the result **MUST** be the corresponding **default property word** from the property defaults table (§7.1).
2. If the property is present and its data length is **1**: the result **MUST** be that single data byte placed in the **low** byte of the result word, with the **high** byte **0**.
3. If the property is present and its data length is **2**: the result **MUST** be the **big-endian** word at the property data address.
4. If the property is present and its data length is **other than 1 or 2**: the opcode is illegal; Quendor **MUST** apply decision-log policy **Q-ERR-3** (halt / warn / truncate — chosen policy documented; default recommendation: detect and halt or warn per Appendix A level).

#### 7.4.2 `put_prop` object property value

1. If the property does not exist for that object, the interpreter **SHOULD** halt with a suitable error message (Standards §15).
2. If the property length is **1**: store **only the least significant (low) byte** of `value` into the property data (e.g. storing −1 yields 255).
3. If the property length is **2**: store `value` as a **big-endian** word at the property data address.
4. If the property length is **other than 1 or 2**: illegal → Quendor **MUST** apply **Q-ERR-3** as in §7.4.1.

---

## 8. Text encoding (VM-relevant)

Full ZSCII/Unicode tables: Standards §3. Summary for VM:

- Text = sequence of words of three 5-bit Z-characters + end bit on last word.
- Alphabets A0/A1/A2; V3+ shifts are single-character (Z-chars 4/5); V1–2 have shift locks.
- Abbreviations: Z-char 1/2/3 (version-dependent) + next char index into abbreviations table.
- A2 Z-char 6: 10-bit ZSCII escape.
- Dictionary encoding constraints: lower case, pad with 5, length 6 (V1–3) or 9 (V4+) Z-chars (§3.7).
- Output/input legal ZSCII ranges: §3.8. Illegal output codes **SHOULD** be filtered.

---

---

## Continued

I/O streams, screen model (including fonts §10.7), input/read/parse (§11), Blorb sound, save/restore/Quetzal, randomness, termination, error handling, version matrix, conformance, open questions, and references continue in [`03b-io-screen-save-and-conformance.md`](03b-io-screen-save-and-conformance.md).
