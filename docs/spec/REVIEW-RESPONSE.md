# PR #1 review response (Coding notes → edits)

**Date:** 2026-09-06 (PT)  
**Branch target:** `docs/research-specs`  
**Local paths:** `/workspace/quendor-research/02-spec-story-file-and-containers.md`, `03-spec-virtual-z-machine.md`, `04-open-questions-and-test-corpora.md`  
**Constraints kept:** BCP 14; full V1–8 + Blorb; no Infocom commercial binaries; clean-room (no “read Frotz/Bocfel source”).

| Coding issue | What changed |
| --- | --- |
| **A.** Doc 02 conflict SHOULD | `02` **§1.2**: Standards Document **SHALL** prevail on conflict (except documented Quendor elevations); MUST record conflicts in decision log / OPEN QUESTIONS — removed SHOULD that invited silent divergence. |
| **B.** Doc 02 §10.5 circular deferral | `02` **§10.5**: Lexical split/encode/search stays here; parse-table writes deferred with concrete pointer: parse buffer writes for `read`/`tokenise` **MUST** follow `03` **§11.1**. Removed vague “see VM opcode spec”. |
| **C.** Doc 03 opcode catalog incorporation | `03` **§5.0**: Standards 1.1 **§§14–15** and Quetzal 1.4 normative by incorporation; §5 tables = indexes + Quendor deltas. New **§0.1.1** Quendor deltas/elevations list (Quetzal MUST; Blorb sound channel split; font 2 unavailable; catch = frame count). |
| **D.** `get_prop` / `put_prop` packing | `03` **§7.4** (new) + §5.2/§5.5 row pointers: length 1 → low byte; length 2 → big-endian word; absent → default (`get_prop`); other lengths → **Q-ERR-3**. |
| **E.** `show_status` / status line | `03` **§10.2.1** (new) + §5.4 row: V1–3 meaningful; later versions MUST nop; Flags1 bit 4/1; globals 0/1/2; MUST redisplay before `read`/`sread`; right-aligned score/time per Standards §8.2. |
| **F.** `read` / parse / `tokenise` / `encode_text` | `03` **§11.1** fully rewritten: V1–4 and V5+ text buffers; parse 4-byte records; split/encode/search MUST algorithms; `tokenise` flag/dict; `encode_text`; cross-link from `02` §10.5 only. |
| **G.** Fonts / `set_font` | `03` **§10.7** (new) + EXT:4 row: fonts 1/3/4; font 2 MUST unavailable → store 0; store previous ID when available. |
| **H.** Blorb sound amendment | `03` **§12** + §0.1.1: Blorb 2.0.5 separate sample/music channels MUST amend Z-Spec §9.4.2 for Blorb-backed resources. |
| **I.** Quetzal `Stks` | `03` **§13.2**: Quetzal 1.4 §4 incorporated as MUST; catch = frame count; non-V6 dummy oldest frame; self-test notes required. |
| **J.** Undefined behaviour nit | `03` **§16.3**: Document Quendor policy + decision-log ID; validate with CZECH/Praxix/public fixtures; no “match majority modern interpreter consensus”; clean-room (no reading terp source). |
| **K.** Q-STK-4 clean-room | `04` **§1.2 Q-STK-4**: Resolve from Standards/IFTF issues/public fixtures; else Quendor MUST in decision log; oracle binaries OK; reading terp source not. |
| **L.** Expand corpus | `04` **§2**: Advent z3/z5/z6/z8 matrix; Unicode/App C; Blorb demos; Mysterious Adventures; ifvms.js; Cloak/Scott Adams optional; Inform 6 `-v3`…`-v8` recipe; hard no-Infocom rule + grey-area omit-when-unsure. |

## Files touched

| File | Approx. lines after edit |
| --- | --- |
| `02-spec-story-file-and-containers.md` | ~895 |
| `03-spec-virtual-z-machine.md` | ~923 |
| `04-open-questions-and-test-corpora.md` | ~210 |
| `REVIEW-RESPONSE.md` | this file |

## Not changed

- `01-research-brief.md`, root `README.md` (no cross-link updates required).


## GitHub push status (2026-09-06 PT)

| Path | Status |
| --- | --- |
| `docs/spec/REVIEW-RESPONSE.md` | Pushed to `docs/research-specs` |
| `docs/spec/04-open-questions-and-test-corpora.md` | Pushed (K, L) |
| `docs/spec/02-spec-story-file-and-containers.md` | **Local complete**; branch has temporary placeholder — restore from `/workspace/quendor-research/02-…` before merge |
| `docs/spec/03-spec-virtual-z-machine.md` | **Local complete**; not yet pushed (C–J) |

MCP `push_files` / `create_or_update_file` succeeded for small files (~3–12KB) but ~45–50KB story/VM specs hit size friction. Prefer `gh api` PUT with `base64 -w0` from local paths (see PR #1 comment).
