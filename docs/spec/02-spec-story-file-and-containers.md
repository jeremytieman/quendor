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
- Where this document conflicts with the Z-Machine Standards Document 1.1 on story-file layout, an implementer **SHOULD** prefer the Standards Document and record the conflict as an OPEN QUESTION.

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

## 8. Abbreviations, alphabets, Z-character encoding, ZSCII

### 8.1. Encoded text words (normative)

Text in memory consists of a sequence of 2-byte words. Each word holds three 5-bit Z-characters plus one end bit:

```
-- first byte --   -- second byte --
7 6 5 4 3 2 1 0   7 6 5 4 3 2 1 0
| |-- Z1 --|-- Z2 --|-- Z3 --|
end bit (bit 7 of first byte) set only on the last word
```

### 8.2. Alphabets (normative)

Three alphabets exist: **A0** (lower), **A1** (upper), **A2** (punctuation). Printing begins with A0 current.

#### 8.2.1. Versions 1–2 shifts

| Z-char | Effect |
|--------|--------|
| 2, 3 | Shift for next character only (cycle A0→A1→A2→A0 for 2; reverse for 3 — see Standards Document §3.2.2) |
| 4, 5 | Shift lock (permanent alphabet change) |

#### 8.2.2. Versions 3+ shifts

| Z-char | Effect |
|--------|--------|
| 4 | Next character in A1 |
| 5 | Next character in A2 |

No shift locks. An indefinite sequence of shift characters is legal but prints nothing.

**Folklore:** Some Infocom interpreters treated two consecutive 4 or 5 Z-characters as shift locks. Story files **SHOULD NOT** use multiple consecutive 4/5 except as padding. See OPEN QUESTIONS.

### 8.3. Abbreviations (normative)

| Version | Abbreviation Z-chars |
|---------|----------------------|
| 2 | Z-char 1 only (32 abbreviations) |
| 3+ | Z-chars 1, 2, 3 (96 abbreviations) |

If *z* ∈ {1,2,3} and *x* is the next Z-character, the interpreter **MUST** print the string at word address entry `32(z−1)+x` in the abbreviations table (byte address from header `$18`).

Abbreviation strings **MUST NOT** themselves use abbreviations and **MUST NOT** end with an incomplete multi-Z-character construction.

### 8.4. Ten-bit ZSCII escape (normative)

Z-character 6 from A2 means the next two Z-characters form a 10-bit ZSCII code (high 5 bits then low 5 bits).

### 8.5. Default alphabet table (normative)

**Z-character 0** always prints space (ZSCII 32).

**Version 1:** Z-character 1 prints newline (ZSCII 13). A2 differs (includes `<`, no dedicated newline in A2).

**Versions 2–4 default A0/A1/A2** (Z-chars 6–31):

```
A0: abcdefghijklmnopqrstuvwxyz
A1: ABCDEFGHIJKLMNOPQRSTUVWXYZ
A2: <escape> ^ 0 1 2 3 4 5 6 7 8 9 . , ! ? _ # ' " / \ - : ( )
```

Where A2 char 6 is the escape (§8.4), char 7 (`^` in the Standards Document diagram) is newline.

**Version 1 A2:** ` 0123456789.,!?_#'"/\<-:()` (leading space slot is escape).

### 8.6. Custom alphabet table (normative, Version 5+)

If word `$34` is non-zero, it is the byte address of a 78-byte table: three blocks of 26 ZSCII values for Z-characters 6–31 of A0, A1, A2. Z-characters 6 and 7 of A2 **MUST** still be treated as escape and newline.

### 8.7. Padding and incompleteness (normative)

1. Strings **MAY** be padded with Z-character 5 (conventional) or 4.
2. A string **MAY** end with an incomplete multi-Z-character construction; the partial construction **MUST** be ignored (important for dictionary truncation).

### 8.8. Dictionary encoding constraints (normative)

When encoding typed text for dictionary match:

1. Convert to lower case (A1 unused unless custom alphabet requires otherwise).
2. Abbreviations **MUST NOT** be used.
3. Pad with Z-character **5**.
4. Length **MUST** be 6 Z-characters (V1–3) or 9 (V4+); incomplete multi-char constructions **MUST** be left incomplete if they do not fit.
5. Versions 1–2: use shift-lock 4/5 instead of single-shift 2/3 when the next two characters share an alphabet.

### 8.9. ZSCII summary (normative)

ZSCII codes are 10-bit values 0–1023; practically 8-bit. Story files **MUST** only use defined codes.

| Codes | Role |
|-------|------|
| 0 | Null (output; no effect) |
| 8 | Delete (input) |
| 9 | Tab (V6 output) |
| 11 | Sentence space (V6 output) |
| 13 | Newline (input/output) |
| 27 | Escape (input) |
| 32–126 | Standard ASCII (I/O) |
| 129–132 | Cursor keys (input) |
| 133–144 | Function keys (input) |
| 145–154 | Keypad (input) |
| 155–251 | Extra characters (I/O; Unicode table) |
| 252–254 | Menu / mouse clicks (input; V6 menu) |
| 255 | Wildcard in terminating-characters table only |

#### 8.9.1. Unicode translation table (Version 5+)

1. Under V1–4, the **default** Unicode table (Standards Document Table 1) **MUST** be used for extra characters.
2. Under V5+, if header-extension word 3 is present and non-zero, it is the byte address of: 1 byte *N*, then *N* words of Unicode BMP code points for ZSCII 155 … 155+N−1.
3. Interpreters **MUST** be able to print defined Unicode characters under `$0100`. For `$0100`–`$FFFF` without a glyph, print `?`.

Default mappings (ZSCII 155–223) are as in Standards Document Table 1 (äöüÄÖÜß, quotes, accents, ligatures, £, ¡, ¿, etc.). Implementers **MUST** consult that table for the exact code points; this document does not restate every row as a separate requirement beyond “use the default table when no custom table is present.”

---

## 9. Objects, attributes, properties, default properties

### 9.1. Location (normative)

The object table byte address is the word at `$0a`. It resides in dynamic memory.

### 9.2. Property defaults table (normative)

| Versions | Entries |
|----------|---------|
| 1–3 | 31 words |
| 4+ | 63 words |

When property *n* is absent on an object, reading it **MUST** yield the *n*-th default word (1-based property numbers).

### 9.3. Object tree entries (normative)

Objects are numbered from **1** upward. Object **0** means “nothing” (no entry).

#### 9.3.1. Versions 1–3 — 9-byte entries, ≤255 objects

```
attributes (32 bits / 4 bytes)  parent  sibling  child  properties
                                 1 byte  1 byte  1 byte  2 bytes
```

Attribute *k* is stored topmost-bit-first: attribute 0 = bit 7 of the first attribute byte; attribute 31 = bit 0 of the fourth.

#### 9.3.2. Versions 4+ — 14-byte entries, ≤65535 objects

```
attributes (48 bits / 6 bytes)  parent  sibling  child  properties
                                 word    word    word    word
```

### 9.4. Property tables (normative)

Each object’s properties pointer is a byte address of a property table in dynamic memory. Games **MAY** retarget this pointer to another valid property table.

**Header of a property table:**

```
text-length (1 byte)   short name (text-length × 2 bytes of encoded text)
```

`text-length` is the number of 2-byte words in the short name (limit 765 Z-characters). Properties then follow in **descending** property-number order (REQUIRED).

#### 9.4.1. Versions 1–3 property blocks

```
size_byte    data (1–8 bytes)
```

`size_byte = 32 × (data_bytes − 1) + property_number`. List terminated by size byte **0**. A size byte that is a multiple of 32 is otherwise illegal.

#### 9.4.2. Versions 4+ property blocks

Property number = bottom 6 bits of the first size byte.

- If bit 7 of the first size byte is **set**: two size bytes. Second byte bits 0–5 = length in bytes; bit 7 always set. Length **0** in the second byte **MUST** be interpreted as **64**. Bits 6 of both bytes are historically undetermined (Infocom vs Inform differ).
- If bit 7 is **clear**: one size byte. Bit 6 clear ⇒ length 1; bit 6 set ⇒ length 2.

### 9.5. Object count (informative)

The largest valid object number is **not** stored in the header. Tools conventionally assume object entries end where the first property table begins. Loaders that only map memory need not compute a count; parsers / dumpers **MAY** use this heuristic (OPEN QUESTIONS).

### 9.6. Tree well-foundedness (normative for games)

The game **MUST** keep the object tree well-founded; the interpreter is not required to check. Well-founded means: (a) an object with a sibling has a parent; (b) an object is parent of exactly the sibling list of its child; (c) levels are consistent (parentless level 0; children of level *n* have level *n+1*).

---

## 10. Dictionary

### 10.1. Location (normative)

Dictionary byte address = word at `$08`. The dictionary resides in **static** memory.

### 10.2. Header (normative)

```
n (1 byte)   n separator ZSCII codes   entry_length (1 byte)   number_of_entries (1 word)
```

1. Separators are word-separators (typically `.` `,` `"`). Space (32) **MUST NOT** be a separator.
2. Separators **MUST** be ZSCII codes defined for both input and output.
3. `entry_length` **MUST** be at least 4 (V1–3) or at least 6 (V4+).

### 10.3. Entries (normative)

| Versions | Encoded text size | Z-characters |
|----------|-------------------|--------------|
| 1–3 | 4 bytes | 6 (padded with 5s) |
| 4+ | 6 bytes | 9 |

Remaining `entry_length − encoded_size` bytes are opaque data for the game parser (commonly 3 bytes under Inform ⇒ entry lengths 7 or 9).

### 10.4. Ordering (normative)

Entries **MUST** follow the header immediately, sorted in numerical order of the encoded text treated as a big-endian 32- or 48-bit integer. Duplicate encoded texts are forbidden.

### 10.5. Lexical analysis (normative summary)

1. Split on spaces (ignored as tokens) and separators (each separator is its own word).
2. Encode each word in dictionary form (§8.8) and search the dictionary (binary search is appropriate).
3. Write a parse table as required by the `read` / `tokenise` opcodes (see VM opcode spec).

**Folklore:** Some Infocom interpreters converted `?` to space before analysis; that is **not** Standard behaviour.

---

## 11. Global variables

### 11.1. Location and layout (normative)

1. Global variables table byte address = word at `$0c`.
2. There are **240** global variables, numbered 16–255 in the Z-machine variable namespace (globals 0–239 in the table).
3. Each global is one word (2 bytes), contiguous, big-endian.
4. The table resides in dynamic memory and is part of the initial story snapshot.

### 11.2. Loader requirements (normative)

A loader **MUST** ensure the globals table lies within dynamic memory for a well-formed file. A loader **SHOULD** reject (or warn on) files where `$0c` points outside `[0, dynamic_end)`.

---

## 12. Routines and packed addresses

### 12.1. Routine alignment (normative)

A routine **MUST** begin at a byte address representable as a packed address for the Version (e.g. divisible by 4 in Version 5).

### 12.2. Routine header (normative)

1. First byte: number of local variables *v*, `0 ≤ v ≤ 15`.
2. Versions **1–4**: *v* words of initial local values follow.
3. Versions **5+**: locals are initialized to 0; no initial value words in the header.
4. Execution begins at the next byte. There is no end marker.

### 12.3. Initial execution (normative)

| Version | Header `$06` | Start behaviour |
|---------|--------------|-----------------|
| ≠ 6 | Byte address of first instruction | Environment with no locals; return illegal |
| 6 | Packed address of `main` | Call `main`; return from `main` illegal |

### 12.4. Routines in dynamic memory (informative)

It is permissible for a routine to reside in dynamic memory (e.g. runtime-compiled code). Loaders **MUST NOT** assume all routines are above the high-memory mark.

---

## 13. Version differences matrix

| Feature | V1 | V2 | V3 | V4 | V5 | V6 | V7 | V8 |
|---------|----|----|----|----|----|----|----|----|
| Max size (KB) | 128 | 128 | 128 | 256 | 256 | 512 | 512 | 512 |
| Packed addr scale | 2 | 2 | 2 | 4 | 4 | 4+off | 4+off | 8 |
| Routines/strings offsets `$28`/`$2a` | — | — | — | — | — | yes | yes | — |
| Status / Flags1 early form | yes | yes | yes | — | — | — | — | — |
| Flags1 late form | — | — | — | yes | yes | yes | yes | yes |
| Abbreviations | — | 32 | 96 | 96 | 96 | 96 | 96 | 96 |
| Shift lock Z-chars | yes | yes | no | no | no | no | no | no |
| Object entry size | 9 | 9 | 9 | 14 | 14 | 14 | 14 | 14 |
| Max attributes | 32 | 32 | 32 | 48 | 48 | 48 | 48 | 48 |
| Default properties | 31 | 31 | 31 | 63 | 63 | 63 | 63 | 63 |
| Dict text bytes | 4 | 4 | 4 | 6 | 6 | 6 | 6 | 6 |
| Local init words in routine | yes | yes | yes | yes | no | no | no | no |
| Custom alphabet `$34` | — | — | — | — | yes | yes | yes | yes |
| Header extension `$36` | — | — | — | — | yes | yes | yes | yes |
| Length/checksum `$1a`/`$1c` | — | — | 3+ | yes | yes | yes | yes | yes |
| Initial main routine | — | — | — | — | — | yes | — | — |
| Pictures / sound (capability) | — | — | limited | — | flags | full | like V5 | like V5 |
| Typical producers | Infocom | Infocom | Infocom | Infocom | Infocom/Inform | Infocom | Inform | Inform |

**Normative note:** Versions 7 and 8 **MUST** be treated as Version 5 for instruction set and table formats, except max length and packed addresses (Standards Document Remarks to §1).

**Folklore:** Versions 7–8 were devised for large Inform games; they are not Infocom Versions. The Standards Document header table text “Version number (1 to 6)” is historically incomplete.

---

## 14. Grammar / verb tables (as defined per version)

### 14.1. Status relative to the Z-machine Standard (normative framing)

The Z-Machine Standards Document **does not** define a single grammar-table binary format as part of the virtual machine. The dictionary (§10) and `tokenise`/`read` behaviour are standard. Grammar / actions / preactions / adjectives tables are **story-program conventions** used by Infocom ZIL games and by Inform-compiled games, typically placed in static memory (often beginning at the static-memory base `$0e`).

A Quendor **story-file loader** **MUST** load these bytes as opaque static memory. A Quendor **parser subsystem** that claims Inform/Infocom grammar support **MUST** document which grammar version it implements. The following descriptions are **RECOMMENDED** references for Inform; Infocom layouts vary by game lineage.

### 14.2. Inform grammar table location (informative)

Under Inform, the static-memory base often points at the grammar index. The grammar table is a word array of addresses of per-verb grammar tables. Each verb table begins with a byte count of grammar lines, followed by the lines.

### 14.3. Inform Grammar Version 1 (GV1) — summary (informative)

- Fixed 8-byte lines: parameter count, up to six token bytes, action number.
- Limits: six tokens per line; ≤256 actions.
- Separate **actions**, **preactions** (parsing routines), and **adjectives** (prepositions) tables follow in static memory before the dictionary (classic map in Standards Document §1 example).
- Adjective table entries (4 bytes): dictionary address + `00` + adjective number; stored with lowest adjective number first.

### 14.4. Inform Grammar Version 2 (GV2) — summary (informative)

- Variable-length lines: action word (low 10 bits = action; bit 10 = reverse), then 3-byte tokens `(type, data_hi, data_lo)`, terminated by `0x0F`.
- Standard library default for modern Inform Z-code.

### 14.5. Inform Grammar Version 3 (GV3) — summary (informative)

- Like GV2 but token count encoded in the action word; no `0x0F` terminator; compact token data. Used by PunyInform / Inform 6.43+.

### 14.6. Loader conformance for grammar (normative)

1. Loaders **MUST NOT** require grammar tables to validate a story file.
2. Tools that dump grammar **SHOULD** detect Inform vs Infocom by heuristics (compiler stamp at `$3C`, serial date, etc.) and **MUST** flag uncertainty rather than invent structure.

---

## 15. Blorb and related container formats

### 15.1. Purpose (normative)

Blorb wraps resources (images, sounds, data, optional executable story) in an IFF `FORM` of type **`IFRS`**. A loader that claims Blorb support **MUST** be able to extract the Z-code executable and **MAY** ignore other resources.

### 15.2. IFF framing (normative)

```
4 bytes  'FORM'
4 bytes  FORM length (= file length − 8)
4 bytes  'IFRS'
…        chunks
```

Each chunk:

```
4 bytes  chunk type ID
4 bytes  chunk data length m
m bytes  chunk data
[optional 1 zero pad byte if m is odd — not included in m]
```

Numbers are big-endian. Unknown chunks **MUST** be skipped. Character constants are four ASCII bytes.

### 15.3. Resource index `RIdx` (normative)

1. The first chunk in the FORM **MUST** be `RIdx`.
2. Exactly one resource index chunk **MUST** exist.

```
'RIdx' | length (4 + num×12) | num | index entries…
```

Each index entry (12 bytes):

| Field | Size | Meaning |
|-------|------|---------|
| usage | 4 | `'Pict'`, `'Snd '`, `'Data'`, or `'Exec'` |
| number | 4 | Resource number (for `Exec`, **MUST** be 0) |
| start | 4 | Byte offset of the resource chunk from the start of the IFRS FORM |

### 15.4. Executable resource (normative for Z-code Blorbs)

1. At most one `Exec` usage is typical; if present, number **MUST** be 0.
2. For Z-code, chunk type **MUST** be **`ZCOD`**. Chunk contents **MUST** be a raw story file as defined in this document (beginning with Version byte).
3. A resource file with an `Exec` chunk is sufficient to start play. A resource file without `Exec` **MUST** be paired with a separate story file.
4. Inconsistent arguments (Blorb with Exec **and** a separate conflicting story, or neither) **SHOULD** be reported as an error.

**Optional future:** Multiple `Exec` chunks — chunk 0 preferred; see Blorb spec. Treat as OPEN QUESTION for Quendor until needed.

### 15.5. Optional chunks of interest to Z-code loaders

| Chunk | Role | Loader requirement |
|-------|------|--------------------|
| `IFhd` | Game identifier (Quetzal §5 layout) | If present with external story, **SHOULD** verify match; Initial PC field unused (set to 0) for resources |
| `RelN` | 16-bit release number for `@picture_data 0` | If absent, assume 0 |
| `Reso` | Image scaling (V6 Z-code) | Optional; ignore if not implementing V6 graphics |
| `APal` | Adaptive palette (legacy Infocom V6) | Optional / discouraged except conversions |
| `Loop` | V3 sound looping | Meaningful only for V3; ignore for V5+ |
| `Fspc` | Frontispiece Pict number | Optional |
| `IFmd` | Babel XML metadata | Optional |
| `RDes` | Resource descriptions (UTF-8) | Optional |
| `Plte` | Colour palette hint | Optional |
| `AUTH`, `(c) `, `ANNO` | ASCII annotations | Ignore or display |
| `SNam` | Deprecated UTF-16 story name | **SHOULD NOT** appear in modern files |

Z-machine-specific chunks (`RelN`, `Reso`, `APal`, `Loop`) **MUST NOT** appear in the `RIdx` index.

### 15.6. Picture and sound chunk types (informative for loaders)

**Pictures:** `PNG `, `JPEG`, `Rect` (placeholder; optional).  
**Sounds:** nested `FORM`/`AIFF`, `MP3 `, `OGGV`, `MOD `, deprecated `SONG`.  
**Data:** `TEXT`, `BINA`.

A textual Z-code-only loader **MAY** ignore all non-`ZCOD` resources.

### 15.7. File suffixes and MIME (RECOMMENDED)

| Suffix | Meaning |
|--------|---------|
| `.blorb` / `.blb` | Generic Blorb |
| `.zblorb` / `.zlb` | Blorb containing Z-code |
| `.gblorb` / `.glb` | Blorb containing Glulx |

MIME: `application/x-blorb` with optional `profile="zcode"`.

Bare story files commonly use `.z1`…`.z8` or `.zcode` / `.dat` (historical). A loader **SHOULD** accept content sniffing: Blorb if starts with `FORM….IFRS`; else raw story if Version byte ∈ 1…8.

### 15.8. Content-sniffing algorithm (normative for Quendor loaders)

A Quendor loader **MUST** implement approximately:

1. If length ≥ 12 and bytes `0..3 == 'FORM'` and `8..11 == 'IFRS'`: parse as Blorb; locate `RIdx`; find `Exec`/`ZCOD`; extract story bytes.
2. Else if length ≥ 64 and byte 0 ∈ {1…8}: treat as raw story file.
3. Else: fail with a clear error.

When extracting `ZCOD`, the loader **MUST** use the chunk’s declared length *m* (not including IFF header or pad).

### 15.9. Quetzal relationship (informative; brief)

1. Quetzal (`FORM` `IFZS`) is the **save** format, not a story container.
2. Quetzal `IFhd` (13 data bytes): release word, 6-byte serial, checksum word, 3-byte PC — matches Blorb’s game-identifier content for Z-code.
3. Saves reference a story via identity fields; they do not embed the full story.
4. Deep save/restore semantics **MUST** be specified in the Quendor VM / Quetzal document, not here.

### 15.10. Related naming

| Name | Role |
|------|------|
| `.zblorb` | Z-code + resources |
| Treaty of Babel / `IFmd` | Bibliographic XML inside Blorb |
| Directory resource layout | Optional authoring convenience (PIC*n*, SND*n*, STORY, …) — platform-specific; not required |

---

## 16. Conformance requirements for loaders

### 16.1. Mandatory behaviours

A conforming Quendor story-file loader **MUST**:

1. Accept raw story files for Versions 1–8 within size limits (§3).
2. Accept Blorb/`ZCOD` extraction when Blorb support is claimed (§15).
3. Parse the 64-byte header and compute dynamic end, high mark, and (when present) length *L* and checksum (§7).
4. Map the full memory image including static and high memory (§4–§6).
5. Decode packed addresses per Version (§5.3).
6. Locate dictionary, object table, globals, and abbreviations via header pointers without assuming Inform memory order beyond what the header states.
7. Treat grammar tables as opaque unless a separate grammar profile is enabled (§14).
8. Refuse Infocom commercial binary acquisition as a project policy (§3.5).

### 16.2. Recommended behaviours

A conforming loader **SHOULD**:

1. Verify checksum when `$1a`/`$1c` are present and non-degenerate.
2. Match Blorb `IFhd` against an external story when both are supplied.
3. Clear capability bits in Flags 2 when resources are unavailable.
4. Expose release/serial/checksum/version to clients.
5. Warn on Version 7/8 when packed-offset fields are unexpectedly non-zero (they apply to V6/V7 routines/strings offsets; V8 uses scale 8 with offsets unused).

### 16.3. Optional behaviours

A loader **MAY**:

1. Decode abbreviations, objects, and dictionary for debugging dumps.
2. Parse Inform GV1/GV2/GV3 grammar.
3. Load frontispiece / metadata / resource descriptions from Blorb.
4. Support non-Blorb resource directories for development.

### 16.4. Prohibited behaviours

A loader **MUST NOT**:

1. Require reading another interpreter’s source to function.
2. Assume static and high memory never overlap.
3. Include post-*L* padding in checksums.
4. Treat Quetzal saves as story files.

---

## 17. OPEN QUESTIONS

Ambiguities flagged for Quendor resolution. Implementers **MUST NOT** silently invent behaviour here; prefer Standards Document text and record chosen errata.

1. **Header Version field wording:** Standards Document §11 table says “Version number (1 to 6)” but Versions 7–8 are defined in §1. Quendor treats 1–8 as valid. Confirm against IFTF Z-Machine-Standard issue tracker.

2. **Early V3 missing length/checksum:** Exact detection heuristic (all-zero `$1a`/`$1c` vs absent meaning) is underspecified. When to skip `verify` at load?

3. **Consecutive shift 4/5:** Infocom interpreter shift-lock folklore vs Standard. For decoding only, Standard behaviour (no lock in V3+) is REQUIRED; encoding **SHOULD** avoid consecutive shifts except padding.

4. **Object count heuristic:** “First property table starts after last object entry” fails if property tables are interspersed oddly. Safe approach for loaders: do not compute count unless needed.

5. **Property size bit 6 (V4+):** Undetermined bits differ between Infocom and Inform. Length decoding rules in §9.4.2 are sufficient; do not interpret bit 6.

6. **Font width/height byte swap at `$26`/`$27`:** Documented Version 5 vs 6 swap — confirm all V7/V8 (Inform) follow V5 ordering (yes per “identical to V5 except …”).

7. **Grammar table detection:** No reliable header field selects GV1/GV2/GV3. OPEN for a Quendor optional grammar profile.

8. **Blorb multiple `Exec` chunks:** Spec allows future use; Quendor currently **SHOULD** use number 0 / first `ZCOD` only.

9. **ADRIFT Blorb FORM length bug:** Some ADRIFT generators write wrong top-level FORM length. Quendor Z-code loaders **MAY** ignore FORM length and scan via `RIdx` offsets when IFRS magic matches.

10. **Tandy bit and Flags2 bit 4:** Conventional / folklore; not required for loading.

11. **Seastalker routines below high mark:** Loaders already map full file; VM must allow calls to packed addresses resolving below high mark. Confirm test corpus.

12. **Standard 1.2 drafts (`@gestalt`, etc.):** Not adopted; Quendor story-file loaders **MUST NOT** require 1.2. Header `$32` remaining 0 or `1.1` is fine.

13. **Checksum when on-disk length < *L*:** Error — reject or clamp? Standards imply header length describes the logical file; Quendor **SHOULD** reject truncated files.

14. **Infocom “split across two discs” (Flags1 bit 2):** Historical; modern loaders **MAY** ignore.

15. **Default Unicode table completeness:** Implementers must copy Standards Document Table 1 exactly; any transcription error in secondary docs is an OPEN risk — prefer primary HTML table.

---

## 18. References (URLs)

### 18.1. Primary — Z-machine

- Z-Machine Standards Document 1.1 (web edition, errors corrected February 2014):  
  https://www.inform-fiction.org/zmachine/standards/z1point1/index.html  
- Memory map: https://www.inform-fiction.org/zmachine/standards/z1point1/sect01.html  
- Text / ZSCII: https://www.inform-fiction.org/zmachine/standards/z1point1/sect03.html  
- Routines: https://www.inform-fiction.org/zmachine/standards/z1point1/sect05.html  
- Header: https://www.inform-fiction.org/zmachine/standards/z1point1/sect11.html  
- Objects: https://www.inform-fiction.org/zmachine/standards/z1point1/sect12.html  
- Dictionary: https://www.inform-fiction.org/zmachine/standards/z1point1/sect13.html  
- Overview: https://www.inform-fiction.org/zmachine/standards/z1point1/overview.html  
- Appendix B (conventional header): https://www.inform-fiction.org/zmachine/standards/z1point1/appb.html  
- Appendix D (history / V7–V8 note): https://www.inform-fiction.org/zmachine/standards/z1point1/appd.html  
- Standards index: https://www.inform-fiction.org/zmachine/standards/  
- IFTF maintenance / issues: https://github.com/iftechfoundation/Z-Machine-Standard  

### 18.2. Primary — Blorb and Quetzal

- Blorb Formal Specification (HTML): https://eblong.com/zarf/blorb/blorb.html  
- Blorb Markdown (2.0.5): https://eblong.com/zarf/blorb/Blorb-Spec.md  
- Blorb / IF specs repo: https://github.com/iftechfoundation/ifarchive-if-specs  
- Quetzal 1.4: https://ifarchive.org/if-archive/infocom/interpreters/specification/savefile_14.txt  

### 18.3. Primary — BCP 14

- RFC 2119: https://www.rfc-editor.org/rfc/rfc2119.html  
- RFC 8174: https://www.rfc-editor.org/rfc/rfc8174.html  
- BCP 14: https://www.rfc-editor.org/info/bcp14  

### 18.4. Related (informative)

- Treaty of Babel: https://babel.ifarchive.org/  
- IF Archive Z-machine directory: https://www.ifarchive.org/indexes/if-archive/infocom/  
- Inform 6 Programmer’s Guide (grammar versions; not a substitute for the Standard): https://jxself.org/inform-guide/  
- Z-Machine Standard 1.2 draft (non-normative for Quendor): http://curiousdannii.github.io/if/zspec12.html  

---

## Document history

| Date (PT) | Change |
|-----------|--------|
| 2026-08-31 | Initial clean-room Quendor draft from Standards Document 1.1, Blorb 2.0.5, Quetzal 1.4. |

---

*End of specification.*
