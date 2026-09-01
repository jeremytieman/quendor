# Virtual Z-Machine — Clean-Room Technical Specification (Quendor)

| Field | Value |
| --- | --- |
| **Document** | Quendor Virtual Z-Machine (interpreter/VM behaviour) |
| **Status** | Normative draft for implementers |
| **BCP 14** | [RFC 2119](https://www.rfc-editor.org/rfc/rfc2119) / [RFC 8174](https://www.rfc-editor.org/rfc/rfc8174) keywords |
| **Authoritative primary sources** | Z-Machine Standards Document **1.1** (9th revision, May 2006; errors corrected February 2014); Quetzal **1.4** (13 November 1997) |
| **Companion** | Story-file / memory layout details that are purely static are referenced, not fully duplicated; see also `04-open-questions-and-test-corpora.md` |
| **Scope** | Versions **1–8** as real (V7–V8 identical to V5 except packed addressing and maximum story length, per Standards §1 Remarks) |
| **Non-goals** | Application architecture, TUI/GUI product design, implementation plans |

## 0. Status and BCP 14 keywords

The key words **MUST**, **MUST NOT**, **REQUIRED**, **SHALL**, **SHALL NOT**, **SHOULD**, **SHOULD NOT**, **RECOMMENDED**, **MAY**, and **OPTIONAL** in this document are to be interpreted as described in BCP 14 ([RFC 2119](https://www.rfc-editor.org/rfc/rfc2119), [RFC 8174](https://www.rfc-editor.org/rfc/rfc8174)) when, and only when, they appear in all capitals, as shown here.

### 0.1 Authoritative sources

An implementer of the Quendor Virtual Z-Machine **MUST** treat the following as primary normative references for behaviour:

1. **Z-Machine Standards Document, Version 1.1** — web edition:  
   <https://inform-fiction.org/zmachine/standards/z1point1/>  
   Index of the standards family: <https://inform-fiction.org/zmachine/standards/>  
   Historical archive note: last site update 25 February 2014; maintained by the Interactive Fiction Technology Foundation.
2. **Quetzal** (Z-machine Common Save-File Format), version **1.4** (13 November 1997), Martin Frost:  
   <https://inform-fiction.org/zmachine/standards/quetzal/>  
   Text: <https://ifarchive.org/if-archive/infocom/interpreters/specification/savefile_14.txt>
3. Related (non-VM-core but required for multimedia packaging): **Blorb** — referenced factually where sound/pictures are external to the story file.

Ongoing clarification work (not yet a released superseding Standard at the time this Quendor draft was written) lives at:  
<https://github.com/iftechfoundation/Z-Machine-Standard>

Where this Quendor document restates Standards text, the Standards Document **SHALL** prevail on conflict, except that Quendor **MUST** implement Quetzal for save/restore interchange (Standards urge Quetzal but do not require it; Quendor elevates that to a requirement).

### 0.2 Clean-room posture

This specification is written so that an implementer who has **not** read other interpreters’ source code can implement VM behaviour. Citations are to public Standards/Quetzal text and public discussion of ambiguities. Commercial Infocom story binaries **MUST NOT** be downloaded or redistributed as part of Quendor work; public test corpora are listed in the companion open-questions document.

### 0.3 Product orientation (informative only)

Quendor’s later products may include a Linux TUI and Android clients. Version 6’s pixel/window/picture model **MAY** force a GUI (or graphics-capable) host on Linux; that is a host requirement implied by V6 screen/graphics semantics, not an application architecture mandate in this document.

---

## 1. Architecture overview (normative)

### 1.1 Machine model

The Z-machine is an imaginary computer whose **main memory** is an array of bytes addressed from 0. The story file is a snapshot of that memory.

The following are **not** stored in story memory and **MUST** be maintained by the interpreter in private state:

- Program counter (**PC**) — byte address of the next instruction (or of in-progress instruction decoding).
- Evaluation **stack** (and, for call/return, the **call-frame / routine-call state**).
- Screen image, input devices, sound devices, and stream selection state (except where the Standards require header bits to reflect capability or transcript state).

Global variables **MUST** reside in dynamic memory (table of 240 words at the address in header word `$0C`). Local variables **MUST** reside in the current call frame (interpreter-private).

### 1.2 Continuous execution

The interpreter **MUST** repeatedly:

1. Decode and execute the instruction at PC.
2. Advance PC as required by that instruction (including stores, branches, and embedded text).
3. Honour asynchronous interrupts only when previously enabled by the story (timed input, sound completion, V6 newline interrupts).

There is **no** hardware access except via opcodes.

### 1.3 Version byte

Byte `$00` of the story file **MUST** contain the Z-machine version number **1 through 8**. Behaviour throughout this document is version-dependent as marked.

**Versions 7 and 8:** Per Standards §1 Remarks, V7 and V8 are identical to Version 5 except for maximum story length (§1.1.4) and packed-address formulae (§1.2.3). Quendor **MUST** treat them accordingly.

### 1.4 Numbers

- Multi-byte quantities in memory **MUST** be stored **big-endian** (most significant byte first).
- A Z-machine “number” is ordinarily a 16-bit value `$0000`–`$FFFF`.
- Signed interpretation uses two’s complement in the range −32768..32767 (§2.2).
- Signed operations: numerical comparison, `mul`/`add`/`sub`/`div`/`mod`, printing numbers.
- Unsigned: bitwise operations.
- Address comparisons with `jl`/`jg` alone are unsafe (signed).

**Arithmetic overflow:** Formally unspecified; Standards author suggests reduce modulo `$10000`. Quendor implementations **SHOULD** wrap 16-bit results modulo `$10000`.

**Division by zero:** Illegal. The interpreter **SHOULD** halt with an error message (§2.3.1).

**Signed division examples (normative reference):**

```
-11 / 2 = -5       -11 / -2 = 5        11 / -2 = -5
-13 % 5 = -3        13 % -5 = 3       -13 % -5 = -3
```

---

## 2. Processor state

### 2.1 Required interpreter-private state

An implementation **MUST** maintain at least:

| State | Description |
| --- | --- |
| PC | Byte address |
| Call stack / frames | Return PC, locals, arg count, store/discard info, per-frame evaluation stack depth |
| Evaluation stack | 16-bit words; empty at start of each routine |
| I/O selection | Selected output streams; current input stream |
| Screen state | Version-dependent windows, cursors, styles, colours, buffering |
| RNG state | “random” vs “predictable”; seed |
| Undo cache | Optional internal save; not part of “state of play” |
| Sound state | Playing effects, callbacks |
| Standard revision bytes | Header `$32`/`$33` written by interpreter |

### 2.2 State of play (saveable)

Per §6.1, the **state of play** is:

- Contents of **dynamic memory**;
- Contents of the **stack**;
- **PC**;
- **Routine call state** (call chain and locals).

**MUST NOT** include as part of state of play: current window, cursor, split layout, stream selection (except Flags 2 transcript/fixed-pitch bits as specified on restore), RNG state, or the undo cache.

### 2.3 Variables

| Variable number | Meaning |
| --- | --- |
| `$00` | Top of evaluation stack (read = pull; write = push), except indirect-reference opcodes (§6.3.4) |
| `$01`–`$0F` | Locals 1–15 of current routine |
| `$10`–`$FF` | Globals 0–239 |

It is **illegal** to refer to a local that does not exist for the current routine. Operand evaluation order **MUST** be first-to-last (critical when `$00` appears more than once).

**Indirect variable opcodes** (`inc`, `dec`, `inc_chk`, `dec_chk`, `load`, `store`, `pull`): an indirect reference to the stack pointer **MUST NOT** push or pull; it **MUST** read or write the top item **in place** (§6.3.4).

---

## 3. Memory model

> Full static story layout (header fields, abbreviations placement, etc.) is defined in Standards §§1, 11–13. This section states **VM-enforced** rules.

### 3.1 Regions

| Region | Bounds | Access |
| --- | --- | --- |
| Dynamic | `$0000` .. (word at `$0E`)−1 | Read/write (direct and via object opcodes). ≥ 64 bytes. First 64 bytes = header. |
| Static | Follows dynamic; ends by min(EOF, `$FFFF`) | Read via `loadb`/`loadw`. Writing is **illegal**. |
| High | From word at `$04` to EOF | Not directly loadable; holds routines/strings. May overlap static (not dynamic). |

Dynamic + static **MUST NOT** exceed 64K − 2 bytes.

### 3.2 Maximum story length (KB)

| V1–3 | V4–5 | V6–8 |
| --- | --- | --- |
| 128 | 256 | 512 |

### 3.3 Address kinds

| Kind | Meaning |
| --- | --- |
| Byte address | Byte in 0 .. end of static |
| Word address | Even address in bottom 128K as address/2 (abbreviations only) |
| Packed address P | Routine/string in high memory |

**Packed → byte** (§1.2.3):

| Version | Formula |
| --- | --- |
| 1–3 | `2P` |
| 4–5 | `4P` |
| 6–7 routines | `4P + 8×R_O` (header `$28`) |
| 6–7 strings | `4P + 8×S_O` (header `$2A`) |
| 8 | `8P` |

### 3.4 Header (interpreter obligations)

The interpreter **MUST** honour Dyn/Int/Rst columns of Standards §11. After load, restore, and restart, fields marked **Rst** **MUST** be reset correctly. Notable Int/Rst fields include: Flags 1 capability bits, screen dimensions, font sizes, default colours, interpreter number/version, Standard revision `$32`/`$33`.

Quendor interpreters claiming Standards 1.1 conformance **MUST** write `$32`=`1`, `$33`=`1`.

**Flags 2 bit 0** (transcript) **MUST** always reflect whether stream 2 is selected, whether changed by game or by `output_stream`.

Header extension table (§11.1.7): missing/short table → reads return 0; writes are no-ops.

---

## 4. Instruction encoding and decoding

### 4.1 Instruction layout

In order (§4.1):

1. Opcode (1 or 2 bytes)
2. Operand types (0, 1, or 2 bytes) — when required
3. Operands (0–8; each 1 or 2 bytes)
4. Store variable (1 byte) — if store opcode
5. Branch offset (1 or 2 bytes) — if branch opcode
6. Embedded Z-encoded text — `print` / `print_ret` only

### 4.2 Operand types (2-bit)

| Bits | Type | Size |
| --- | --- | --- |
| `00` | Large constant | 2 bytes |
| `01` | Small constant | 1 byte |
| `10` | Variable | 1 byte |
| `11` | Omitted | 0 bytes |

### 4.3 Form selection (§4.3)

Given first opcode byte `op`:

| Condition | Form |
| --- | --- |
| top bits `11` | Variable |
| top bits `10` | Short |
| `op == $BE` and Version ≥ 5 | Extended (second byte = EXT opcode number; count = VAR) |
| otherwise | Long |

**First-byte decode table** (Standards “On disassembly”):

| Range | Form | Count | Notes |
| --- | --- | --- | --- |
| `$00`–`$1F` | long | 2OP | small, small |
| `$20`–`$3F` | long | 2OP | small, variable |
| `$40`–`$5F` | long | 2OP | variable, small |
| `$60`–`$7F` | long | 2OP | variable, variable |
| `$80`–`$8F` | short | 1OP | large |
| `$90`–`$9F` | short | 1OP | small |
| `$A0`–`$AF` | short | 1OP | variable |
| `$B0`–`$BF` | short | 0OP | except `$BE` = extended |
| `$C0`–`$DF` | variable | 2OP | types in next byte |
| `$E0`–`$FF` | variable | VAR | types in next byte(s) |

**Long form types:** bit 6 of opcode = first operand (0=small, 1=variable); bit 5 = second.

**Variable/extended types byte:** four 2-bit fields; bits 7–6 = first operand. Once a type is omitted, subsequent **MUST** be omitted. `call_vs2` / `call_vn2` take a **second** types byte for operands 5–8.

### 4.4 Store

Store opcodes are followed by one byte: destination variable number. Writing `$00` pushes.

### 4.5 Branch (§4.7)

First branch byte:

- Bit 7: 1 = branch on true; 0 = branch on false
- Bit 6: 1 = 1-byte offset (bottom 6 bits, 0..63); 0 = 14-bit signed offset (bits 0–5 of first byte + second byte)

Special offsets:

- `0` → return false from current routine
- `1` → return true from current routine

Otherwise:

```
destination = address_after_branch_data + offset - 2
```

### 4.6 Illegal opcodes

Formally illegal opcodes for the story’s version **SHOULD** cause the interpreter to halt with a message (§14.2).  
**Exception:** EXT:29–255 **SHOULD** be ignored (optional warning) (§14.2.1). EXT:128–255 are reserved for private extensions.

---

## 5. Opcode catalog (normative behaviour by group)

> Complete opcode numbers, store/branch flags, and version gates: Standards §14. Semantic dictionary: §15. Quendor **MUST** implement every opcode legal for a claimed version. Tables below give **MUST** semantics for implementers; absent detail → §15.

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
| 17 | `get_prop` | * | | | Prop value or default; length 1 or 2 only |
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
| 12 | `show_status` | V3 only; treat as nop in later versions if encountered |
| 13 | `verify` | Checksum from `$40` for header length; branch if match |
| 14 | *(extended)* | `$BE` prefix |
| 15 | `piracy` | Branch gullibly (always “genuine”) |

### 5.5 VAR opcodes

| Op | Name | V | Behaviour summary |
| --- | --- | --- | --- |
| 0 | `call` / `call_vs` | 1 / 4 | Call ≤3 args; store |
| 1 | `storew` | | Write word in dynamic |
| 2 | `storeb` | | Write byte in dynamic |
| 3 | `put_prop` | | Write prop (len 1 or 2) |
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
| 21 | `sound_effect` | 5/3 | See §11 |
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
| 4 | `set_font` | 5/6 | Select font; store previous or 0 |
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

Teletype: clear at start; cursor bottom-left; status line rules §8.2.

### 10.3 V3 (§8.6)

- Status line required unless Flags1 bit 4 set (unable).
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

---

## 11. Input (line, character, timed)

### 11.1 `read` / `sread` / `aread` (§15 read)

- Redisplay status in V1–3 before input.
- Text buffer formats differ V1–4 vs V5+ (max length placement; V5 stores count in byte 1; optional continuation if byte 1 > 0).
- Lower-case reduction for stored text.
- Terminating chars table V5+ (`$2E`).
- Lexical parse buffer: word count + 4-byte records (dict addr, length, text pos).
- V5+ store result = terminating ZSCII (Enter → **13**); timeout → 0.
- Timed: every `time/10` seconds call `routine()`; if returns true, wipe input and terminate (code 0).

### 11.2 `read_char`

First operand **MUST** be 1. Optional timed pair as `read`.

### 11.3 Timed capability

If timed input supported, set Flags1 bit 7 (V4+).

### 11.4 Mouse / menus (optional V5/V6)

Flags2 bits; header extension mouse coords; ZSCII 252–254. Clear capability bits if unsupported.

---

## 12. Sound (§9, `sound_effect`)

- Effects ≥3 from Blorb/resources; 1/2 = bleeps.
- Volume 1–8 or −1/255 loudest; repeats in high byte (V5+).
- Effects: 1 prepare, 2 start, 3 stop, 4 finish-with.
- One sample and one music concurrently (1.1 model); callback on natural end only.
- Illegal to `save`/`save_undo` during sound interrupt routine (§6.1.1.3).
- V3: used by public historical titles via restricted forms; repeats unsupported.

---

## 13. Save / restore (VM) and Quetzal

### 13.1 Opcodes

| Situation | Behaviour |
| --- | --- |
| V3 `save`/`restore` | Branch on success (restore never “returns” via fail path if resumed) |
| V4 | Store result |
| V5+ EXT | Store 0 fail, 1 saved OK, **2** resumed-from-save |
| `save_undo` / `restore_undo` | Memory cache; −1 if undo unavailable; clear Flags2 bit 4 if cannot undo |

Preserve on restore/restart: Flags2 bits 0 (transcript) and 1 (fixed pitch). Reset Rst header fields. Do **not** save undo cache inside saved state (§6.1.1.2). Illegal during interrupt routines.

### 13.2 Quetzal (normative for Quendor)

Quendor **MUST** read and write Quetzal **IFZS** IFF files per Quetzal 1.4.

**Required chunks:** `IFhd`, (`CMem` or `UMem`), `Stks`.

**IFhd (13 bytes + pad):** release (`$02`), serial 6 bytes (`$12`), checksum (`$1C`), PC 3 bytes — PC points at branch bytes (V≤3) or store-result byte (V≥4) of the save instruction.

**CMem:** XOR of dynamic vs original story, RLE (zero byte + length ⇒ n+1 zeros). Short decode ⇒ implied trailing zeros.

**UMem:** exact dynamic dump.

**Stks:** frames oldest-first; fields per Quetzal §4; dummy frame for non-V6; `catch` cookie = frame count (§6.2 Quetzal).

Optional: `AUTH`, `(c) `, `ANNO`, `IntD`.

Association check: release + serial + checksum (compute checksum if missing in old files).

---

## 14. Randomness (§2.4, `random`)

- Two modes: **random** (default after start/restart) and **predictable** (seeded).
- `random range`:
  - `range > 0`: uniform in `1..range`; store result.
  - `range < 0`: seed to that value; store 0; enter predictable mode.
  - `range == 0`: reseed unpredictably; store 0.
- Same seed ⇒ identical subsequent sequence until leaving predictable mode.
- Player **MAY** be allowed to force mode for testing.
- Avoid poor host `rand()`; optimize uniformity for small `n`.

Suggested predictable algorithm (Standards remarks, non-mandatory): if `|S| < 1000`, cycle `1..S`; else use seeded PRNG.

RNG state is **not** part of saved state of play.

---

## 15. Termination and restart

| Opcode | Behaviour |
| --- | --- |
| `quit` | Exit immediately |
| `restart` | Reload initial dynamic from story; empty stacks; preserve Flags2 bits 0–1; reset Rst; PC as initial |
| Return from main | **Illegal** |

---

## 16. Error / illegal instruction handling

### 16.1 What Standards say

- Illegal opcode for version: normally halt (§14.2).
- Division by zero: halt (§2.3.1).
- Many out-of-range operands: **undefined** yet still “Standard-compliant” if crash (§15.3).
- EXT:29–255: ignore (§14.2.1).

### 16.2 Appendix A practice (RECOMMENDED)

Offer four levels: never report; first of each type; every error; fatal. Useful detections: illegal opcode, bad call target, jump outside file, bad object, bad property, bad attribute, div0. Provide stack backtrace when feasible. Yield to host periodically to avoid infinite-loop lockup.

### 16.3 Ambiguities

See §18 and companion `04-open-questions-and-test-corpora.md`. When Standards mark behaviour undefined, Quendor **MUST** document chosen behaviour in release notes and **SHOULD** match majority modern interpreter consensus **or** an explicitly selected strict mode.

---

## 17. Version differences matrix

| Feature | V1 | V2 | V3 | V4 | V5 | V6 | V7 | V8 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Max story (KB) | 128 | 128 | 128 | 256 | 256 | 512 | 512 | 512 |
| Packed scale | 2 | 2 | 2 | 4 | 4 | 4+off | 4+off | 8 |
| Locals init in routine | yes | yes | yes | yes | zero | zero | zero | zero |
| Status line | yes | yes | yes | — | — | — | — | — |
| Split windows | — | — | 2 | 2 | 2 | 8 | 2 | 2 |
| Styles/colours | — | — | — | styles | +colour | +true/pix | as V5 | as V5 |
| Timed input | — | — | — | yes | yes | yes | yes | yes |
| Extended opcodes | — | — | — | — | yes | yes | yes | yes |
| Undo | — | — | — | — | yes | yes | yes | yes |
| Sound beyond bleep | — | — | rare | — | yes | yes | yes | yes |
| Pictures/mouse/menus | — | — | — | — | mouse opt | full | mouse opt | mouse opt |
| Call args max | 3 | 3 | 3 | 7 | 7 | 7 | 7 | 7 |
| Objects / attrs | 255 / 32 | 255 / 32 | 255 / 32 | 65535 / 48 | same | same | same | same |
| Dict Z-chars | 6 | 6 | 6 | 9 | 9 | 9 | 9 | 9 |
| Main = routine | — | — | — | — | — | yes | — | — |

---

## 18. Conformance levels

The Standards Document does **not** define numbered subsets such as “Level 1 interpreter”. Practical conformance axes for Quendor:

| Profile | Meaning |
| --- | --- |
| **Core V1–5/V7–V8 text** | Instruction set, objects, streams 1–3, split screen, timed input, Quetzal, undo |
| **Standard revision claim** | Header `$32`/`$33` = 1.0 or 1.1 only if corresponding opcodes/behaviours present (`print_unicode`, `set_true_colour`, `buffer_screen`, etc.) |
| **Multimedia** | Blorb sound + (for V6) pictures |
| **V6 full** | Eight windows, pixel ops, graphics host |
| **Strictness** | Appendix A error levels |

Capability bits in Flags 1/2/3 **MUST** be set/cleared to match actual runtime ability (including missing Blorb resources).

---

## 19. Open questions / ambiguities (summary)

Detailed list: `04-open-questions-and-test-corpora.md`. Major items:

1. Out-of-range / object-0 behaviour — undefined vs generous vs fatal.
2. `split_window` while upper selected (V4/5) — author suggestion only.
3. Cursor past split — implicit split recommendation vs illegal.
4. Indirect `store` with both operands referencing stack — evaluation order edge case (community discussion).
5. V6 user-stack push direction.
6. V6 `buffer_mode` — explicitly undefined.
7. Infocom V6 interpreter-number-dependent quirks (Amiga colours, Zork Zero newline interrupt, Beyond Zork fonts).
8. Stack size — 1024 minimum obsolete.
9. Quetzal vs non-Quetzal legacy saves — Quendor requires Quetzal only.
10. Draft Standard 1.2 / gestalt proposals — not authoritative until adopted.
11. Header globals table length — issue tracker notes not always 240 (§6.2 vs GitHub #138).
12. Whether 2OP in variable form may legally carry >2 operands for `je` — yes historically; decode carefully (GitHub #136).

---

## 20. References

1. Graham Nelson et al., *The Z-Machine Standards Document*, Version **1.1** (May 2006; corrections Feb 2014).  
   <https://inform-fiction.org/zmachine/standards/z1point1/>
2. Standards family index: <https://inform-fiction.org/zmachine/standards/>
3. Martin Frost, *Quetzal* 1.4 (13 Nov 1997).  
   <https://inform-fiction.org/zmachine/standards/quetzal/>
4. RFC 2119 / RFC 8174 (BCP 14).
5. IFTF Z-Machine Standard maintenance: <https://github.com/iftechfoundation/Z-Machine-Standard>
6. Blorb (resource packages): via Standards related-documents links.
7. IF Archive interpreter specification directory:  
   <https://ifarchive.org/indexes/if-archive/infocom/interpreters/specification/>

---

*End of Quendor Virtual Z-Machine specification draft.*
