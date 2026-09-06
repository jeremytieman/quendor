# Quendor Specification: Z-Machine Story Files and Related Containers (Part 2)

> **Continuation of** [`02-spec-story-file-and-containers.md`](02-spec-story-file-and-containers.md) / [`02a-text-objects-and-dictionary.md`](02a-text-objects-and-dictionary.md).  
> This Part 2 covers Grammar/verb tables (§14), Blorb and related containers (§15), loader conformance (§16), OPEN QUESTIONS (§17), references (§18), and document history. Section numbers 14–18 are unchanged from the unsplit document.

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

13. **Checksum when on-disk length &lt; *L*:** Error — reject or clamp? Standards imply header length describes the logical file; Quendor **SHOULD** reject truncated files.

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
| 2026-09-06 | PR #1 review response: §1.2 Standards SHALL prevail; §10.5 lexical/parse split with concrete §11.1 pointer. |

---

*End of specification.*
