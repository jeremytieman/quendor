# Quendor Specification: Z-Machine Story Files and Related Containers (Part 1b)

> **Continuation of** [`02-spec-story-file-and-containers.md`](02-spec-story-file-and-containers.md).  
> This part covers Abbreviations/ZSCII (§8), objects (§9), dictionary (§10), globals (§11), routines (§12), and version matrix (§13). Continues in [`02b-grammar-blorb-and-conformance.md`](02b-grammar-blorb-and-conformance.md).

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

Lexical split, dictionary encoding, and dictionary search are defined **here**. Parse-buffer **writes** produced by `read` / `sread` / `aread` / `tokenise` are normatively defined in `03b-io-screen-save-and-conformance.md` §11.1 (not restated in this document beyond the one-line cross-reference below).

1. Split on spaces (ignored as tokens) and separators (each separator is its own word), using the dictionary header separators (§10.2). Space (ZSCII 32) is never a separator.
2. Encode each word in dictionary form (§8.8) — lower case, no abbreviations, pad with Z-character 5, length 6 (V1–3) or 9 (V4+) Z-characters — and search the dictionary (binary search is appropriate given §10.4 ordering).
3. Parse buffer writes for `read`/`tokenise` **MUST** follow `03b-io-screen-save-and-conformance.md` §11.1.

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

---

## Continued

Grammar/verb tables, Blorb/containers, loader conformance, OPEN QUESTIONS, and references continue in [`02b-grammar-blorb-and-conformance.md`](02b-grammar-blorb-and-conformance.md).
