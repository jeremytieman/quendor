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

Where this Quendor document restates Standards text, the Standards Document **SHALL** prevail on conflict, except for the documented Quendor elevations in §0.1.1.

### 0.1.1 Quendor deltas / elevations (normative)

These are deliberate Quendor requirements that elevate or amend Standards/Blorb practice. They are the **only** places where Quendor may diverge from a plain reading of Standards Document 1.1:

| Elevation | Quendor requirement | Basis |
| --- | --- | --- |
| Quetzal save interchange | Quendor **MUST** read and write Quetzal 1.4 (`IFZS`) for save/restore | Standards urge Quetzal; Quendor elevates to MUST (§13.2) |
| Quetzal `Stks` / `catch` | Quetzal 1.4 §4 frame layout **MUST**; `catch` cookie **MUST** be the frame count | Quetzal §4 / §6.2 |
| Blorb sound channels | When sound resources are loaded from Blorb, samples and music are separate channels (sample interrupts sample only; music interrupts music only) — **MUST** amend Z-Spec §9.4.2 for Blorb-backed resources | Blorb Formal Specification 2.0.5 |
| Font 2 (picture font) | **MUST** be treated as unavailable; selecting it **MUST** return 0 | Standards §8.1.4 / `set_font` |
| Other elevations | None beyond those already stated as MUST in this document (e.g. V1–8 support, clean-room posture) | — |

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

---

## Continued

Opcode catalog, call/return, object model, and text encoding (§§5–8) continue in [`03a-opcodes-stack-and-objects.md`](03a-opcodes-stack-and-objects.md). I/O / screen / read / save continue in [`03b-io-screen-save-and-conformance.md`](03b-io-screen-save-and-conformance.md).
