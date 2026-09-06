# PR #1 review response (Coding notes → edits)

**Date:** 2026-09-06 (PT)  
**Branch target:** `docs/research-specs`  
**Local paths:** `/workspace/quendor-research/02*.md`, `03*.md`, `04-open-questions-and-test-corpora.md`  
**Constraints kept:** BCP 14; full V1–8 + Blorb; no Infocom commercial binaries; clean-room (no “read Frotz/Bocfel source”).

| Coding issue | What changed |
| --- | --- |
| **A.** Doc 02 conflict SHOULD | `02` **§1.2**: Standards Document **SHALL** prevail on conflict (except documented Quendor elevations); MUST record conflicts in decision log / OPEN QUESTIONS — removed SHOULD that invited silent divergence. |
| **B.** Doc 02 §10.5 circular deferral | `02a` **§10.5**: Lexical split/encode/search stays here; parse-table writes deferred with concrete pointer: parse buffer writes for `read`/`tokenise` **MUST** follow `03b` **§11.1**. Removed vague “see VM opcode spec”. |
| **C.** Doc 03 opcode catalog incorporation | `03a` **§5.0**: Standards 1.1 **§§14–15** and Quetzal 1.4 normative by incorporation; §5 tables = indexes + Quendor deltas. New **§0.1.1** Quendor deltas/elevations list (in `03`) (Quetzal MUST; Blorb sound channel split; font 2 unavailable; catch = frame count). |
| **D.** `get_prop` / `put_prop` packing | `03a` **§7.4** (new) + §5.2/§5.5 row pointers: length 1 → low byte; length 2 → big-endian word; absent → default (`get_prop`); other lengths → **Q-ERR-3**. |
| **E.** `show_status` / status line | `03b` **§10.2.1** (new) + §5.4 row: V1–3 meaningful; later versions MUST nop; Flags1 bit 4/1; globals 0/1/2; MUST redisplay before `read`/`sread`; right-aligned score/time per Standards §8.2. |
| **F.** `read` / parse / `tokenise` / `encode_text` | `03b` **§11.1** fully rewritten: V1–4 and V5+ text buffers; parse 4-byte records; split/encode/search MUST algorithms; `tokenise` flag/dict; `encode_text`; cross-link from `02a` §10.5 only. |
| **G.** Fonts / `set_font` | `03b` **§10.7** (new) + EXT:4 row: fonts 1/3/4; font 2 MUST unavailable → store 0; store previous ID when available. |
| **H.** Blorb sound amendment | `03b` **§12** + §0.1.1: Blorb 2.0.5 separate sample/music channels MUST amend Z-Spec §9.4.2 for Blorb-backed resources. |
| **I.** Quetzal `Stks` | `03c` **§13.2**: Quetzal 1.4 §4 incorporated as MUST; catch = frame count; non-V6 dummy oldest frame; self-test notes required. |
| **J.** Undefined behaviour nit | `03c` **§16.3**: Document Quendor policy + decision-log ID; validate with CZECH/Praxix/public fixtures; no “match majority modern interpreter consensus”; clean-room (no reading terp source). |
| **K.** Q-STK-4 clean-room | `04` **§1.2 Q-STK-4**: Resolve from Standards/IFTF issues/public fixtures; else Quendor MUST in decision log; oracle binaries OK; reading terp source not. |
| **L.** Expand corpus | `04` **§2**: Advent z3/z5/z6/z8 matrix; Unicode/App C; Blorb demos; Mysterious Adventures; ifvms.js; Cloak/Scott Adams optional; Inform 6 `-v3`…`-v8` recipe; hard no-Infocom rule + grey-area omit-when-unsure. |

## MCP size split (push mechanics only)

GitHub MCP `push_files` rejects ~46–49KB single-file payloads (≈32KB worked for `01`). Agent→tool embedding is more reliable under ~15–18KB. Normative text is **unchanged**; documents were split at natural headings solely to land on the branch:

| Path | Content |
| --- | --- |
| `docs/spec/02-spec-story-file-and-containers.md` | Story file §§1–7 |
| `docs/spec/02a-text-objects-and-dictionary.md` | Story file §§8–13 (incl. §10.5 → `03b` §11.1) |
| `docs/spec/02b-grammar-blorb-and-conformance.md` | Story file §§14–18 |
| `docs/spec/03-spec-virtual-z-machine.md` | VM §§0–4 (incl. §0.1.1 deltas) |
| `docs/spec/03a-opcodes-stack-and-objects.md` | VM §§5–8 (incorporation §5.0, props §7.4) |
| `docs/spec/03b-io-screen-save-and-conformance.md` | VM §§9–12 (fonts §10.7, read/parse §11, sound §12) |
| `docs/spec/03c-save-quetzal-and-conformance.md` | VM §§13–20 (Quetzal Stks §13.2, §16.3) |

Primary cut points remain story-file before §14 and VM before §9; `02a` / `03a` / `03c` are extra mid-splits for push reliability only. Unsplit full files kept locally under `/workspace/quendor-research/full/` (not pushed). All **12** Coding issues (A–L) remain addressed in content.

## Files touched

| File | Notes |
| --- | --- |
| `02` / `02a` / `02b` | A, B; §10.5 → `03b` §11.1 |
| `03` / `03a` / `03b` / `03c` | C–J across parts |
| `04-open-questions-and-test-corpora.md` | K, L; companion mentions VM parts |
| `README.md` | Lists split paths |
| `REVIEW-RESPONSE.md` | this file |

## Not changed

- `01-research-brief.md` (already on branch).

## GitHub push status (2026-09-06 PT)

Restoring/updating all split paths on `docs/research-specs` via sequential one-file `push_files` commits. Placeholder `02` replaced; remaining split paths landing.
