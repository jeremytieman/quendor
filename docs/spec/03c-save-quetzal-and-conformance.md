# Virtual Z-Machine — Clean-Room Technical Specification (Quendor) (Part 3)

> **Continuation of** [`03b-io-screen-save-and-conformance.md`](03b-io-screen-save-and-conformance.md).  
> This part covers save/restore/Quetzal (§13 including Stks §13.2), randomness (§14), termination (§15), error handling (§16 including §16.3), version matrix (§17), conformance (§18), open questions (§19), references (§20), and document history.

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

**Stks:** Quetzal 1.4 **§4** (`Stks` frame layout) is incorporated by reference as **MUST**. Frames are stored oldest-first. Compact field summary:

- Per frame: return PC (3 bytes), flags byte (call type / argc / discard), variable-number / store info as specified in Quetzal §4, evaluation-stack words for that frame, then local variables.
- Non-V6 saves **MUST** include the **dummy oldest frame** required by Quetzal §4.
- `catch` cookie **MUST** be the **frame count** (Quetzal §6.2); Quendor **MUST NOT** invent a different cookie scheme.

**Self-tests / conformance notes (MUST cover):** (1) `catch` cookies round-trip as frame counts across save/restore; (2) non-V6 saves include the dummy oldest frame. Prefer CZECH/Praxix/public fixtures; do not read other interpreters’ source to discover layout.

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

See §18 and companion `04-open-questions-and-test-corpora.md`. When Standards mark behaviour undefined, Quendor **MUST** document the chosen Quendor policy together with a decision-log ID (template in `04`), and **MUST** validate that policy with CZECH, Praxix, and/or other public fixtures. Behavioural observation of **public test programs** (and oracle binaries of public tests) is permitted; **reading other interpreters’ source code is not** (clean-room posture §0.2).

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

## Document history

| Date (PT) | Change |
| --- | --- |
| 2026-08-31 | Initial clean-room VM draft from Standards 1.1 + Quetzal 1.4. |
| 2026-09-06 | PR #1 review: §5 incorporation; property I/O; status line; full §11 read/parse; fonts; Blorb sound; Quetzal Stks; clean-room ambiguity policy. |

---

*End of Quendor Virtual Z-Machine specification draft.*
