# Open Questions and Test Corpora (Quendor)

| Field | Value |
| --- | --- |
| **Companion to** | `03-spec-virtual-z-machine.md` / `03a-opcodes-stack-and-objects.md` / `03b-io-screen-save-and-conformance.md` / `03c-save-quetzal-and-conformance.md` |
| **Purpose** | Human judgment items before/during planning; public test URLs only |
| **Constraint** | **No Infocom commercial story binaries** — do not download or redistribute |

---

## 1. Open questions needing human judgment

Each item is something Standards leave undefined, underspecified, or contested. Quendor planning **SHOULD** decide a policy (strict / generous / dual-mode) before locking interpreter behaviour.

### 1.1 Error handling philosophy

| ID | Question | Standards position | Decision needed |
| --- | --- | --- | --- |
| Q-ERR-1 | Illegal object number including **0**? | §15.3 undefined; App. A recommends detection | Default error level? Silent (legacy games), warn-once, or fatal? |
| Q-ERR-2 | Illegal attribute (>31 / >47)? | Sherlock historically uses 48 | Ignore high bits vs warn? |
| Q-ERR-3 | `get_prop` / `put_prop` on length >2? | Undefined | Halt vs truncate vs warn? |
| Q-ERR-4 | Jump/call outside story? | App. A lists as error | Always fatal? |
| Q-ERR-5 | Illegal opcode | §14.2 halt; EXT:29–255 ignore | Confirm Quendor follows this split |
| Q-ERR-6 | Infinite loops / UI freeze | App. A suggests yield | How often to yield to host OS? |

**Recommendation seed:** Implement Appendix A’s four levels; default to “report first of each type” for development builds and “never” or “first” for player builds.

### 1.2 Stack and variables

| ID | Question | Notes |
| --- | --- | --- |
| Q-STK-1 | Maximum evaluation+call stack size? | §6.3.3 minimum 1024 “usage” units is obsolete; modern terps use 32K–60K words |
| Q-STK-2 | Unified vs split call/eval stacks? | Either OK if Quetzal round-trips |
| Q-STK-3 | `store`/`load` when both sides touch var `$00`? | Community: operand order first→last; indirect stack is in-place — edge case when storing *to* stack in-place while *reading* stack as value (forum thread) |
| Q-STK-4 | V6 user-stack memory layout (growth direction)? | Not explicit in Standards §6.6. Resolve from Standards text, IFTF Z-Machine-Standard issues, and public fixtures; if still undefined, record a Quendor **MUST** in the decision log. Oracle binaries for behavioural comparison of public tests are fine; reading other interpreters’ source is **not**. |
| Q-STK-5 | `catch` cookie portability | Quetzal mandates frame count — Quendor **MUST** use that |

### 1.3 Decoding / opcodes

| ID | Question | Notes |
| --- | --- | --- |
| Q-DEC-1 | Variable-form **2OP** with >2 operands (`je`)? | Legal historically; GitHub iftechfoundation/Z-Machine-Standard#136 |
| Q-DEC-2 | Calling with more args than locals / than format allows? | §6.4.4.1 excess discarded; Infocom terp quirks in #135 |
| Q-DEC-3 | `verify` when header checksum is 0? | #134 |
| Q-DEC-4 | Claimed file length vs actual EOF padding | §15 `verify`: exclude padding; some files have non-zero pad |
| Q-DEC-5 | Adopt draft 1.2 `@gestalt`? | **Not** in Standards 1.1 — defer unless Quendor explicitly wants extension |

### 1.4 Screen / I/O

| ID | Question | Notes |
| --- | --- | --- |
| Q-SCR-1 | `split_window` while upper selected (V4/5)? | §8.7.2.1.1 author suggestion only |
| Q-SCR-2 | Cursor moved below split? | Illegal; recommendation = implicit split + diagnosable |
| Q-SCR-3 | Units in V5: 1×1 char vs pixels? | Beyond Zork expects either; some translations need 1×1 |
| Q-SCR-4 | Separate Glk-style status window? | Non-standard; breaks some quote boxes (Trinity, Inform menus) |
| Q-SCR-5 | V6 host: TUI vs GUI? | Full V6 **requires** pixel/graphics surface — product decision for Linux |
| Q-SCR-6 | V6 Infocom interpreter-number quirks? | Amiga colour coupling; MS-DOS #6 newline interrupt for Zork Zero 393.890714; Beyond Zork font behaviour |
| Q-SCR-7 | `buffer_mode` in V6? | Explicitly **undefined** in §15 |
| Q-SCR-8 | True-colour / transparency support level? | Sets Standard revision claim and Flags3 |
| Q-IO-1 | Transcript filename ask once per session? | Required practice for AMFV-style stream2 flapping |
| Q-IO-2 | Stream 4 contents for interpreter prompts? | Ambiguous; useful for test scripts |
| Q-IO-3 | Auxiliary file sandbox path policy? | Security on Android/Linux |

### 1.5 Save / undo

| ID | Question | Notes |
| --- | --- | --- |
| Q-SAV-1 | Quetzal-only vs also read legacy saves? | Spec elevates Quetzal to MUST for Quendor |
| Q-SAV-2 | Multiple undo levels? | Standards describe single undo cache |
| Q-SAV-3 | Prompt default for EXT save name? | §15 Standard 1.1 `prompt` operand; if omitted, interpreter policy |
| Q-SAV-4 | Association strictness | Release+serial+checksum (normal) vs release-only (historical Pinfocom) |

### 1.6 Random / timing

| ID | Question | Notes |
| --- | --- | --- |
| Q-RND-1 | Predictable algorithm when `|seed|<1000`? | **Decided** in [`0002`](../decisions/0002-rng-mt19937.md): counting `1..S`. Engine is `std::mt19937`; sequences must repeat inside Quendor, not match other interpreters. |
| Q-RND-2 | Timed input host timer resolution | `time/10` seconds; jitter policy |
| Q-SND-1 | TLH slow-interpreter pacing hack? | §9 remarks — emulate for Lurking Horror sounds? |

### 1.7 Header / story quirks

| ID | Question | Notes |
| --- | --- | --- |
| Q-HDR-1 | Always 240 globals? | GitHub #138 — some files may differ |
| Q-HDR-2 | Interpreter number to report? | Beyond Zork / V6 story dependence; modern games discouraged from testing it |
| Q-HDR-3 | Maximum V6/V7 size | GitHub #133 |
| Q-HDR-4 | Writable special tables — cache invalidation? | #130 |

### 1.8 Conformance product scope

| ID | Question |
| --- | --- |
| Q-SCOPE-1 | Ship profiles: “text V1–5/8”, “+sound”, “full V6”? |
| Q-SCOPE-2 | Android: timed input + sound callbacks + file pickers minimum set? |
| Q-SCOPE-3 | Which Standard revision number to write (`1.0` vs `1.1`) at v1.0 of Quendor? |

---

## 2. Suggested public test corpora (URLs only)

**Hard rule:** Quendor **MUST NOT** download, store, or redistribute Infocom commercial story binaries (`.z3`/`.z4`/`.z5`/`.z6`/`.dat` anthologies, Lost Treasures extractions, etc.). Prefer public-domain / freely redistributable tests and modern Inform-compiled public games. Grey-area advertising samplers / Mini-Zork: **verify rights** before CI use; **omit when unsure**.

Aligned with research brief §7.

### 2.1 Interpreter compliance suites (IF Archive)

Index: <https://ifarchive.org/indexes/if-archive/infocom/interpreters/tools/>

| Corpus | URL | Notes |
| --- | --- | --- |
| **CZECH** 0.8 | <https://ifarchive.org/if-archive/infocom/interpreters/tools/czech_0_8.zip> | Comprehensive Z-machine Emulation CHecker (Amir Karger et al.); targets Spec 1.0 + some 1.1 draft fixes |
| **Praxix** | <https://ifarchive.org/if-archive/infocom/interpreters/tools/praxix.zip> | General unit tests (Plotkin / Willis); also used with draft 1.2 discussions |
| **TerpEtude** | <https://ifarchive.org/if-archive/infocom/interpreters/tools/etude.tar.Z> | Andrew Plotkin; I/O-focused; older Spec 0.99 era but still useful |
| **strictz** | <https://ifarchive.org/if-archive/infocom/interpreters/tools/strictz.z5> | Error-checking strictness (Torbjörn Andersson); source: `strictz.inf` beside it |
| **Unicode test** (David Kinder) | Package: <https://ifarchive.org/if-archive/infocom/interpreters/frotz/WindowsFrotz.zip> — members `Examples/Unicode.z5` and `Examples/Unicode.inf`. App C map: <https://www.inform-fiction.org/zmachine/standards/z1point1/appc.html> | Unicode I/O / `@check_unicode` / `@print_unicode` |
| **ifvms.js test suite** | <https://github.com/curiousdannii/ifvms.js> | Automable JS VM tests |

### 2.2 Specification documents (authoritative)

| Document | URL |
| --- | --- |
| Standards 1.1 (HTML) | <https://inform-fiction.org/zmachine/standards/z1point1/> |
| Standards family index | <https://inform-fiction.org/zmachine/standards/> |
| Quetzal 1.4 (HTML) | <https://inform-fiction.org/zmachine/standards/quetzal/> |
| Quetzal 1.4 (text on IF Archive) | <https://ifarchive.org/if-archive/infocom/interpreters/specification/savefile_14.txt> |
| Spec directory | <https://ifarchive.org/indexes/if-archive/infocom/interpreters/specification/> |
| Maintenance issues | <https://github.com/iftechfoundation/Z-Machine-Standard/issues> |
| Blorb demos / tooling | <https://eblong.com/zarf/blorb/> |

### 2.3 Version / packaging matrix checklist (non-Infocom)

| Corpus | Why | URL / location |
| --- | --- | --- |
| **Advent / Colossal Cave** `.z3` / `.z5` / `.z6` / `.z8` | Multi-version matrix without Infocom IP | <https://ifarchive.org/indexes/if-archive/games/zcode/> (`advent.z3`, `Advent.z5`, `advent.z6`, `advent.z8`, …) |
| **IF Archive `games/zcode`** | Large freely redistributable Inform/etc. set | <https://ifarchive.org/indexes/if-archive/games/zcode/> |
| **Mysterious Adventures** z6 + Blorb | V6 + Blorb graphics without Infocom | Scott Adams zcode area (`mysterious_z6_blorb.zip` and related) — <https://www.ifarchive.org/if-archive/scott-adams/games/zcode/> |
| **Blorb demos** (e.g. sensory.blb) | Container / resource load soak | <https://eblong.com/zarf/blorb/> |
| **Cloak of Darkness** (Inform) | Optional minimal cross-system soak | IFWiki / Roger Firth lineage; Inform sources widely mirrored |
| **Scott Adams Inform `.z5` sets** | Optional many small V5 files | <https://www.ifarchive.org/if-archive/scott-adams/games/zcode/> |
| Inform source companions | Rebuild fixtures | <https://ifarchive.org/indexes/if-archive/games/source/inform/> |

Prefer titles with explicit freeware/public-domain redistribution terms. Use for soak tests of save/restore, Unicode, timed input, Blorb — **not** as substitutes for CZECH/Praxix.

### 2.4 Compiler-generated fixtures (RECOMMENDED long-term)

Generate deterministic fixtures under quendor’s license with Inform 6 (`-v3` … `-v8`) and optionally ZILF. Recipe checklist:

1. Install Inform 6; compile minimal harnesses with `-v3`, `-v4`, `-v5`, `-v7`, `-v8` (and `-v6` if graphics host available).
2. Cover: dictionary/`tokenise`, properties length 1/2, status line (V3), timed `read`, Quetzal round-trip (`catch` frame-count cookies; non-V6 dummy oldest frame).
3. Store only sources + generated `.z*` under project license; **no** Infocom commercial binaries.

### 2.5 Explicitly out of scope for quendor storage

- Commercial Infocom anthologies / `.dat` dumps / “Lost Treasures” extractions.
- Collector-only V1/V2 fossils not clearly licensed for redistribution.
- Beta Infocom curios of unclear rights — Standard may mention them; **do not store**.
- Grey-area samplers: verify current rights; omit when unsure.

### 2.6 Optional extension / proposal references (non-authoritative)

| Item | URL | Use |
| --- | --- | --- |
| Draft Z-Machine Standard 1.2 (gestalt) | <http://curiousdannii.github.io/if/zspec12.html> | Future-proofing discussion only |
| Ambiguity forum thread | <https://intfiction.org/t/z-machine-standard-unclear-aspects-ambiguities/64128> | Clarifies community questions |
| Standards update discussion | <https://intfiction.org/t/updating-the-z-machine-standard-documents/64519> | Process / IFTF GitHub move |

### 2.7 Quetzal validation

Historical Quetzal tooling and sample saves were distributed with the Quetzal package (see Quetzal §9). Prefer generating saves from Quendor/CZECH runs and validating IFF structure (`FORM`/`IFZS`, required chunks) rather than relying on Infocom game saves. Self-tests **SHOULD** include: `catch` cookies round-trip as frame counts; non-V6 saves include the dummy oldest frame (Quetzal 1.4 §4 / §6.2).

---

## 3. Suggested decision log template

When a question above is resolved, record:

```
ID: Q-...
Decision: ...
Rationale: ...
Tests: (CZECH case / Praxix / custom)
Date: ...
```

---

## 4. Authoritative Standards version for Quendor drafts

Until IFTF publishes a superseding release, Quendor treats as authoritative:

- **Z-Machine Standards Document 1.1** (9th revision May 2006; errors corrected February 2014)  
  <https://inform-fiction.org/zmachine/standards/z1point1/>
- **Quetzal 1.4** (13 November 1997)  
  <https://inform-fiction.org/zmachine/standards/quetzal/>

GitHub `iftechfoundation/Z-Machine-Standard` issues inform open questions but are **not** automatically normative.

---

## Document history

| Date (PT) | Change |
| --- | --- |
| 2026-08-31 | Initial open questions + public corpora. |
| 2026-09-06 | PR #1 review: Q-STK-4 clean-room wording; expand §2 corpus per research brief §7. |
| 2026-09-06 | PR #1 nits: pin Unicode test to WindowsFrotz.zip `Examples/Unicode.z5`; fix `03b`→`02a` cross-links. |

---

*End of open questions and test corpora.*
