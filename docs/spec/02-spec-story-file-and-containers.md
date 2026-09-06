# Quendor Specification: Z-Machine Story Files and Related Containers

**Document type:** Clean-room BCP 14 technical specification  
**Project:** quendor  
**Scope:** Story-file layout, tables, text encoding, version differences (Z-machine Versions 1–8), and Blorb / related packaging  
**Normative basis:** Z-Machine Standards Document 1.1 (errors corrected February 2014); Blorb Formal Specification 2.0.5; Quetzal 1.4 (relationship only)  
**Out of scope:** Opcode semantics, screen model detail, full save/restore VM behaviour (see Quetzal / VM spec)  
**Status:** Draft for implementers who MUST NOT rely on other interpreters’ source

---

## 1. Status and BCP 14 keywords

### 1.1. Keyword definitions

The key words **MUST**, **MUST NOT**, **REQUIRED**, **SHALL**, **SHALL NOT**, **SHOULD**, **SHOULD NOT**, **RECOMMENDED**, **NOT RECOMMENDED**, **MAY**, and **OPTIONAL** in this document are to be interpreted as described in [BCP 14](https://www.rfc-editor.org/info/bcp14) ([RFC 2119](https://www.rfc-editor.org/rfc/rfc2119.html), [RFC 8174](https://www.rfc-editor.org/rfc/rfc8174.html)) when, and only when, they appear in all capitals, as shown here.

### 1.2. Normative vs informative text

- Text in sections labelled **Normative** or unmarked requirement prose is normative.
- Text under **Remarks**, **Folklore**, or **OPEN QUESTIONS** is informative unless it restates a normative requirement.
- Where this document conflicts with the Z-Machine Standards Document 1.1 on story-file layout, the Standards Document **SHALL** prevail on conflict, except for documented Quendor elevations (none in this story-file document at present). An implementer **MUST** record any conflict or Quendor elevation in the decision log / OPEN QUESTIONS rather than silently diverging.

### 1.3. Conformance profile

An implementation that claims **story-file loader conformance** as defined in §16 **MUST** satisfy all MUST / MUST NOT / REQUIRED / SHALL / SHALL NOT requirements in this document that apply to the versions and container formats it claims to support.

---

## 2. Terminology

| Term | Meaning |
|------|---------|
| **Story file** | A byte sequence representing a snapshot of Z-machine main memory, beginning with a Version byte at address `$00`. Also called a Z-code file. |
| **Loader** | Software that unwraps containers (if any), validates and maps a story file into an addressable memory image for a Z-machine VM. |
| **Interpreter** | A Z-machine VM plus I/O; this document constrains the loader portion and the story-file structures it must understand. |
| **Byte address** | An unsigned offset into the memory map, addressing a single byte. |
| **Word** | A 16-bit unsigned value stored most-significant byte first (big-endian). Signed interpretation uses two’s complement in the range −32768…32767. |
| **Word address** | An even byte address encoded as `byte_address / 2`. Used only in the abbreviations table. |
| **Packed address** | An encoded address of a routine or string in high memory; decoding depends on Version (§5.3, §12). |
| **Z-character** | A 5-bit unit of compressed text encoding (§8). |
| **ZSCII** | Zork Standard Code for Information Interchange: a 10-bit character code space (§8.8). |
| **Dynamic / static / high memory** | The three regions of the memory map (§5, §6). |
| **Blorb** | An IFF-based resource collection (`FORM` type `IFRS`) that **MAY** embed a story file and multimedia resources (§15). |
| **Quetzal** | An IFF-based common save-file format (`FORM` type `IFZS`). Related via the `IFhd` identifier; not a story-file format (§15.9). |
| **Infocom** | Historical commercial producer of Versions 1–6 story files. |
| **Inform** | Modern compiler producing primarily Versions 5 and 8 (also others). Grammar tables described in §14 are Inform / Infocom conventions, not core VM opcodes. |

Throughout this document, hexadecimal addresses use `$` prefix (e.g. `$0e`). All multi-byte integers in story files and Blorb files **MUST** be interpreted as big-endian unless stated otherwise.

---

## 3. Story file overall structure and size rules

### 3.1. Overall structure (normative)

1. A story file **MUST** be a contiguous sequence of bytes.
2. Byte address `$00` **MUST** contain the Z-machine Version number as an unsigned 8-bit integer.
3. A loader **MUST** support Versions **1 through 8** if it claims full Quendor story-file support. A loader **MAY** refuse Versions outside 1–8.
4. The first **64** bytes **MUST** be treated as the **header** (§7). Dynamic memory **MUST** contain at least these 64 bytes.
5. A story file is a snapshot of main memory only. Stack, PC, and I/O device state are **not** part of the story file.

### 3.2. Maximum story-file length (normative)

Per Standards Document §1.1.4, the maximum permitted length of a story file depends on Version:

| Versions | Maximum length (kilobytes) |
|----------|----------------------------|
| 1–3 | 128 |
| 4–5 | 256 |
| 6–8 | 512 |

A loader **MUST** accept any story file whose length does not exceed the maximum for its Version. A loader **SHOULD** reject files that claim a Version but exceed that Version’s maximum after applying the header length field (§7.4), unless an OPEN QUESTION applies (§17).

### 3.3. Header file-length field vs on-disk size (normative)

1. For Versions **3 and later**, the word at `$1a` stores file length divided by a Version-dependent constant (§7.4).
2. The reconstructed byte length *L* is the extent used for checksum (§7.5).
3. It is legal for the on-disk file to be longer than *L*. Extra bytes **SHOULD** be zero (padding to virtual-memory page boundaries), but many Infocom files contain non-zero padding. A loader **MUST NOT** include bytes beyond *L* in the checksum.
4. Early Version 3 files **MAY** lack meaningful length and checksum fields (Standards Document notation “3+”). A loader **MUST** still load such files; checksum verification **MAY** be skipped when fields are absent or zero in a manner consistent with historical practice (see OPEN QUESTIONS).

### 3.4. Byte order and word layout (normative)

1. Multi-byte quantities in the story file **MUST** be read most-significant byte first.
2. A word at byte address *A* occupies bytes *A* and *A+1*.

### 3.5. Forbidden content (project constraint)

Quendor tooling and research artefacts **MUST NOT** download or store Infocom commercial binaries. Implementers **MAY** test against freely redistributable story files (e.g. Infocom demos released for free, Inform-compiled games, IF Archive public domain / freely licensed works).

---

## 4. Memory map

### 4.1. Regions (normative)

The memory map is an array of bytes with byte addresses from `0` upward, divided into three regions (Standards Document §1.1):

| Region | Extent |
|--------|--------|
| **Dynamic** | From `$00000` inclusive to the byte before the address stored in the word at `$0e`. Dynamic memory **MUST** contain at least 64 bytes. |
| **Static** | Begins immediately after dynamic memory. Its end is not stored in the header. Static memory **MUST** end by the last byte of the story file or by byte address `$0ffff`, whichever is lower. |
| **High** | Begins at the high-memory mark (word at `$04`) and continues to the end of the story file. |

### 4.2. Overlap rules (normative)

1. The bottom of high memory **MAY** overlap the top of static memory.
2. High memory **MUST NOT** overlap dynamic memory.
3. The total of dynamic plus static memory **MUST NOT** exceed 64K (in fact, 64K minus 2 bytes) (Standards Document Remarks to §1).

### 4.3. Access rights (normative for VM; informative for loaders)

| Region | Read | Write | Notes |
|--------|------|-------|-------|
| Dynamic | Yes | Yes | Via `loadb`/`loadw`/`storeb`/`storew` and mutating opcodes. Games **MUST NOT** alter many header fields (§7.2). |
| Static | Yes | No | Writing is illegal for the game. |
| High (non-overlapping) | No direct access | No | Contains routines and strings; reached via call / `print_paddr`. |

**Remark (folklore / historical):** Inform typically places no overlap between static and high memory. Many Infocom games place static tables above the high-memory mark; some interleave static data among routines; a few (e.g. Seastalker release 15) place routines below the high-memory mark. A loader **MUST** load the entire story image; it **MUST NOT** assume Inform-style non-overlap.

---

## 5. Addresses

### 5.1. Byte addresses (normative)

A byte address specifies a byte in the range 0 up to the last byte of static memory for purposes of `loadb`/`loadw` constraints. Story-file structures (header pointers, property pointers, etc.) use byte addresses as documented per field.

### 5.2. Word addresses (normative)

A word address *W* denotes byte address `2W`. Word addresses **MUST** only be used in the abbreviations table (§8.5).

### 5.3. Packed addresses (normative)

Given packed address *P*, the corresponding byte address *B* is (Standards Document §1.2.3):

| Versions | Formula |
|----------|---------|
| 1, 2, 3 | `B = 2P` |
| 4, 5 | `B = 4P` |
| 6, 7 (routines) | `B = 4P + 8 × R_O` |
| 6, 7 (strings / `print_paddr`) | `B = 4P + 8 × S_O` |
| 8 | `B = 8P` |

Where `R_O` is the routines offset (header word `$28`) and `S_O` is the static strings offset (header word `$2a`), each stored divided by 8 in the header for Versions 6 and 7.

**Versions 7 and 8:** Throughout the Standards Document, Versions 7 and 8 are identical to Version 5 except for maximum length (§3.2) and packed-address formulae (this section). See also §13.

---

## 6. Dynamic vs static vs high memory — loader requirements

### 6.1. Loader mapping (normative)

1. A loader **MUST** map the entire story-file byte sequence into a contiguous memory image indexed by byte address from 0.
2. A loader **MUST** compute:
   - `dynamic_end = word($0e)` (first byte of static memory);
   - `high_mark = word($04)`.
3. A loader **MUST** verify `dynamic_end >= 64`.
4. A loader **SHOULD** verify `dynamic_end <= 0xFFFE` and that static extent rules of §4 are satisfiable given the file length.
5. A loader **MUST NOT** discard high memory when preparing the image; routines and strings reside there.

### 6.2. Writable image (normative)

After load, the VM **MUST** treat bytes in `[0, dynamic_end)` as mutable (subject to header write restrictions) and bytes at and above `dynamic_end` as immutable from the game’s perspective.

---

## 7. Header (field-by-field)

### 7.1. General rules (normative)

1. The header occupies bytes `$00`–`$3F` inclusive (64 bytes).
2. Fields marked **Dyn** in the Standards Document **MAY** be changed by the game during play.
3. Fields not marked Dyn **MUST NOT** be altered by the game. An interpreter **MAY** cache such fields.
4. Fields marked **Int** / **Rst** **MUST** be set correctly by the interpreter after load, after restore, and after restart, where the Standards Document requires it. This story-file document specifies which header values a **loader** must *read*; post-load interpreter writes are summarised where they affect identification / capability bits.

**Column legend (from Standards Document §11):**  
**V** = earliest Version to which the field applies.  
**Dyn** / **Int** / **Rst** as above.

### 7.2. Header table (normative)

| Hex | V | Dyn | Int | Rst | Contents |
|-----|---|-----|-----|-----|----------|
| `$00` | 1 | | | | **Version number** (1–8 in modern practice; Standards Document table text historically says 1–6 — see §13 and OPEN QUESTIONS). |
| `$01` | 3 | | | | **Flags 1** (Versions 1–3): see §7.2.1. |
| `$01` | 4+ | | * | * | **Flags 1** (Version 4+): see §7.2.2. |
| `$02` | 1 | | | | **Release number** (word). Conventional; used with serial and checksum for identity (§7.6, Quetzal `IFhd`). |
| `$04` | 1 | | | | **Base of high memory** (byte address). |
| `$06` | 1 | | | | **Initial PC** (byte address) for Versions ≠ 6. |
| `$06` | 6 | | | | **Packed address of initial “main” routine** (Version 6 only). |
| `$08` | 1 | | | | **Dictionary** location (byte address). |
| `$0A` | 1 | | | | **Object table** location (byte address). |
| `$0C` | 1 | | | | **Global variables** table (byte address). |
| `$0E` | 1 | | | | **Base of static memory** (byte address). |
| `$10` | 1 | * | * | * | **Flags 2** (word): see §7.2.3. |
| `$12` | 2 | | | | **Serial** (6 ASCII bytes). V2: serial code; V3+: typically compilation date `YYMMDD` (§7.6). |
| `$18` | 2 | | | | **Abbreviations table** (byte address). |
| `$1A` | 3+ | | | | **File length** (scaled word): see §7.4. |
| `$1C` | 3+ | | | | **Checksum** (word): see §7.5. |
| `$1E` | 4 | | * | * | **Interpreter number** (byte). |
| `$1F` | 4 | | * | * | **Interpreter version** (byte). |
| `$20` | 4 | | * | * | Screen height in lines (`255` = infinite). |
| `$21` | 4 | | * | * | Screen width in characters. |
| `$22` | 5 | | * | * | Screen width in units. |
| `$24` | 5 | | * | * | Screen height in units. |
| `$26` | 5 | | * | * | Font width in units (width of `'0'`). **Version 6:** font **height** in units. |
| `$27` | 5 | | * | * | Font height in units. **Version 6:** font **width** in units (width of `'0'`). |
| `$28` | 6 | | | | Routines offset / 8 (Versions 6–7). |
| `$2A` | 6 | | | | Static strings offset / 8 (Versions 6–7). |
| `$2C` | 5 | | * | * | Default background colour. |
| `$2D` | 5 | | * | * | Default foreground colour. |
| `$2E` | 5 | | | | Terminating characters table address (bytes), or as defined for the Version. |
| `$30` | 6 | | * | | Total width in pixels of text sent to output stream 3. |
| `$32` | 1 | | * | * | **Standard revision number**: if the interpreter obeys revision *n.m*, byte `$32` = *n*, `$33` = *m*; else leave 0. |
| `$34` | 5 | | | | Alphabet table address (bytes), or 0 for default (§8.6). |
| `$36` | 5 | | | | Header extension table address (bytes) (§7.3). |

#### 7.2.1. Flags 1 — Versions 1–3 (normative)

| Bit | Meaning |
|-----|---------|
| 1 | Status line type: 0 = score/turns, 1 = hours:mins |
| 2 | Story file split across two discs? (historical Atari) |
| 4 | Status line not available? (interpreter) |
| 5 | Screen-splitting available? (interpreter) |
| 6 | Variable-pitch font is the default? (interpreter) |

**Conventional (Appendix B):** Bit 3 is the “Tandy” bit (censorship / retailer variants). See OPEN QUESTIONS.

#### 7.2.2. Flags 1 — Version 4+ (normative)

| Bit | V | Meaning (interpreter capability after load) |
|-----|---|-----------------------------------------------|
| 0 | 5 | Colours available? |
| 1 | 6 | Picture displaying available? |
| 2 | 4 | Boldface available? |
| 3 | 4 | Italic available? |
| 4 | 4 | Fixed-space style available? |
| 5 | 6 | Sound effects available? |
| 7 | 4 | Timed keyboard input available? |

#### 7.2.3. Flags 2 (normative)

| Bit | V | Dyn | Meaning |
|-----|---|-----|---------|
| 0 | 1 | * | Transcripting on |
| 1 | 3 | * | Game forces fixed-pitch font |
| 2 | 6 | * | Interpreter requests screen redraw; game clears when complied |
| 3 | 5 | | Game wants pictures |
| 4 | 5 | | Game wants UNDO |
| 5 | 5 | | Game wants mouse |
| 6 | 5 | | Game wants colours |
| 7 | 5 | | Game wants sound effects |
| 8 | 6 | | Game wants menus |

For bits 3, 4, 5, 7, and 8: the interpreter **MUST** clear the bit again if it cannot provide the requested effect. If no Blorb (or other) resources are found, or the Blorb contains no graphics / sound, corresponding bits **SHOULD** be cleared (Standards Document Remarks to §11).

### 7.3. Header extension table (normative, Version 5+)

1. Address at `$36`. If zero, the table is absent.
2. The table is a sequence of words. Word 0 is the count of further words.
3. Reading a word beyond the table or when absent **MUST** yield 0.
4. Writing a word beyond the table or when absent **MUST** have no effect.

| Word | V | Contents |
|------|---|----------|
| 0 | 5 | Number of further words |
| 1 | 5 | Mouse X after click (Int) |
| 2 | 5 | Mouse Y after click (Int) |
| 3 | 5 | Unicode translation table address (optional) |
| 4 | 5 | Flags 3 (bit 0 Version 6: game wants transparency) |
| 5 | 5 | True default foreground colour (Int) |
| 6 | 5 | True default background colour (Int) |

Unused bits in Flags 3 **MUST** be cleared by the interpreter. If a feature cannot be provided, the interpreter **MUST** clear the relevant request bit.

### 7.4. Scaled file length (normative)

The word at `$1a` equals actual length in bytes divided by:

| Versions | Divisor |
|----------|---------|
| 1–3 | 2 |
| 4–5 | 4 |
| 6 and later | 8 |

A loader **MUST** compute `L = word($1a) × divisor` when the field is present and meaningful.

### 7.5. Checksum (normative)

1. The word at `$1c` holds the expected checksum for Versions 3+ when present.
2. Verification (opcode `verify`) sums every byte from `$0040` through byte `L−1` inclusive as a 16-bit unsigned sum modulo `$10000`, and compares to `$1c`.
3. A loader **MAY** perform the same check at load time. Early Version 3 games **MAY** lack checksum data.

### 7.6. Conventional identity fields (informative / RECOMMENDED)

| Field | Use |
|-------|-----|
| Release (`$02`) + Serial (`$12`, 6 bytes) + Checksum (`$1c`) | Story identity; mirrored in Quetzal / Blorb `IFhd`. |
| `$3C`–`$3F` | Inform 6 stores ASCII compiler version (e.g. `"6.11"`). |
| `$12` date before `930000` | Often Infocom or fake; not a hard rule. |

A loader **SHOULD** expose release, serial, and checksum to higher layers for bibliographic matching (Treaty of Babel / Blorb metadata).

### 7.7. Interpreter number (informative)

Infocom used: 1 DECSystem-20, 2 Apple IIe, 3 Macintosh, 4 Amiga, 5 Atari ST, 6 IBM PC, 7 C128, 8 C64, 9 Apple IIc, 10 Apple IIgs, 11 Tandy Color. Modern games **SHOULD NOT** branch on interpreter number; Standard interpreters provide better queries. Some Infocom V6 titles depend on it.

---

---

## Continued

Abbreviations/ZSCII/objects/dictionary (§§8–13) continue in [`02a-text-objects-and-dictionary.md`](02a-text-objects-and-dictionary.md). Grammar/Blorb/conformance continue in [`02b-grammar-blorb-and-conformance.md`](02b-grammar-blorb-and-conformance.md).
