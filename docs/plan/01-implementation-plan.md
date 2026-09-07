# Quendor implementation plan

| Field | Value |
| --- | --- |
| **Status** | Accepted on `master`; V3 pause carve-out in [`../decisions/0001-v3-testing-pause.md`](../decisions/0001-v3-testing-pause.md) |
| **Normative inputs** | `docs/spec/` (Standards 1.1, Quetzal 1.4, Blorb 2.0.5 elevations) |
| **Targets** | Linux TUI/CLI; Android (Pixel 10 + Pixel Tablet, GrapheneOS, sideloaded) |
| **Languages** | **C++** shared core; **Ruby** tooling/tests (other languages need a written exception) |
| **License** | **MIT** (see repo-root `LICENSE`; decision 0001) |

Continuations: [`01b-conformance-and-tests.md`](01b-conformance-and-tests.md), [`02-milestones-and-risks.md`](02-milestones-and-risks.md).

---

## 1. Goals / non-goals / clean-room rules

### 1.1 Goals

1. Clean-room Z-machine from Quendor BCP 14 specs in `docs/spec/` (not from other interpreters’ source).
2. Full story **Versions 1–8** + **Blorb** in phases (Infocom 1–6; Inform 7–8; Quixe/Glulx out of scope).
3. **One** portable shared core reused by Linux **TUI/CLI** and Android (light/dark; **dark default**; avoid red–green-only distinctions); hosts are display/I/O only.
4. **Quetzal 1.4** for saves (Quendor MUST elevation).
5. Branch + PR workflow on **GitHub**; Forgejo mirror later, not near-term.

### 1.2 Non-goals

- Other VMs; Infocom commercial binaries in repo/CI; day-one Linux GUI for all games; copying terp source; **duplicate VM per platform**.
- Narrowing long-term specs to V3 — the testing pause only sequences delivery (see decision 0001).

### 1.3 Clean-room rules (MUST)

| Rule | Practice |
| --- | --- |
| Spec authority | Implement from `docs/spec/` + cited public Standards/Quetzal/Blorb |
| Conflict | Prefer Standards when clear and playable; if that breaks real games, **functionality wins** (§1.4) and must be decision-logged; Quendor elevations (`docs/spec/03` §0.1.1) still apply |
| No source lifting | Do not read other interpreters’ source to discover behaviour; do not paste their code |
| Oracles OK | Public test programs may be run as behavioural oracles |
| No Infocom IP in tree | Never store commercial Infocom `.z*`/`.dat` in repo, CI caches, or fixtures |
| Ambiguities | Decision-log ID + public fixtures (`docs/spec/04`) |

### 1.4 Functionality-over-standards (MUST — product policy)

**Functionality over standards.** Code **MUST** follow the Standard when the Standard is clear **and** following it does not prevent games from working. When the Standard is vague, silent, or would break real-game behaviour, functionality **MUST** win. Record intentional deviations in the decision log (cite game/fixture + rationale). Do not treat unpublished IFTF notes as automatically normative; use them only when they help functionality and we explicitly adopt them.

**Non-negotiable Quendor elevations** (`docs/spec/03` §0.1.1) — **not** waived by “functionality wins”:

| Elevation | Requirement |
| --- | --- |
| Quetzal | **MUST** read/write Quetzal 1.4 |
| `catch` / `Stks` | Cookie **MUST** be frame count; non-V6 saves **MUST** include Quetzal’s dummy oldest frame |
| Font 2 | Picture font **MUST** be unavailable; `set_font` selecting it **MUST** store **0** |
| Blorb sound | When Blorb-backed, sample vs music channel split **MUST** amend Z-Spec §9.4.2 |
| Header revision | Honest `$32`/`$33` — claim 1.1 only for behaviours actually present |

§1.4 applies to Standard **grey areas** and playability clashes with a clear Standard reading; it does **not** override the table above.

---

## 2. Architecture

### 2.1 Shared core (MUST) + thin hosts

**Product rule:** The Z-machine implementation **MUST** be a single **completely cross-platform** library reused by Linux and Android. **Only** display (and thin host I/O: screen drawing, input, file/pickers, timers, audio device hooks as needed) is OS-dependent. **No duplicate VM** per platform.

| Piece | Role |
| --- | --- |
| **`quendor-core` (C++)** | Portable VM: loader, decode, execute, objects, text, streams/screen *model*, input *logic*, sound *logic*, Quetzal/undo, Blorb. Zero dependency on ncurses, Android Views, or a graphics API. |
| **Linux TUI host** | Implements `host_port` for terminal display/input/files |
| **Android host** | Implements `host_port` for Kotlin UI + SAF/NDK glue |
| **Later V6 graphics host** | Implements `host_port` pixels/pictures/mouse; does not fork the VM |
| **Ruby tooling** | Fixtures, corpus fetch, harnesses, CI — not a second VM |

### 2.2 Core modules

`loader` · `decode` · `vm` · `objects` · `text` · `io_model` · `screen_model` · `input` · `sound` · `save` · **`host_port`** (abstract: print, input, files/pickers, timer, audio, optional pixels).

All game-visible behaviour lives in `quendor-core`. Hosts are adapters only.

### 2.3 Host notes

**Linux TUI/CLI:** Primary for V1–5/V7–V8 text; terminal status/split/colour (not RG-only). No Linux GUI required for day-one text play.

**Android:** Native core + Kotlin; GrapheneOS sideload; SAF for story/saves; dark default; accessible palettes.

**Later graphics-capable host (V6) — decision locked:** Later phase for full V6 pixels/pictures/mouse as claimed. **Not** day-one Linux GUI for everything. TUI/CLI remains for all text-capable games. Exact stack (SDL vs Android canvas vs both) TBD at P8 kickoff.

---

## 3. Version / Blorb roadmap (phased)

Phases are cumulative.

| Phase | Scope | Host focus |
| --- | --- | --- |
| **P0** | Repo/build/CI skeleton; decision-log stub; corpus fetch policy; MIT LICENSE | — |
| **P1** | Loader, decode, stack/call, objects/props, Z-text print (**include V1/V2 shift-lock** alphabets vs V3+ single shifts) | headless / TUI stub |
| **P2** | Streams; V1–3 status line / `show_status`; `sread`/parse/`tokenise`; dictionary; V1–V3 text encoding (shift-lock where required) | Linux TUI |
| **P3** | Quetzal save/restore; restart; verify; App. A error levels; **Ruby harness self-tests:** `catch` cookies round-trip as frame counts; non-V6 dummy oldest frame (Quetzal 1.4 §4 / §6.2) | TUI |
| **⏸ V3 playable pause** | **Decided:** [`../decisions/0001-v3-testing-pause.md`](../decisions/0001-v3-testing-pause.md) — Linux one V3 game + Quetzal mid-save → user OK → Android second V3 game | TUI then Android text MVP |
| **P4** | V4–5 timed input, styles/colours, EXT save/undo, Unicode as claimed; **`set_font` / fonts 1·3·4 and font 2 → store 0** (Beyond Zork; Quendor MUST) | TUI + Android |
| **P5** | V7–V8 packed addressing (+ V5 semantics) | same |
| **P6** | Blorb (ZCOD + optional sound); Blorb channel amendment | TUI/Android audio |
| **P7** | V6 non-pixel core where separable; honest capability bits | TUI may refuse full V6 |
| **P8** | **Graphics-capable host** + full V6 screen/pictures/mouse | graphics host + Android canvas |

**Ordering:** Trustworthy VM + V3 text I/O + Quetzal before widening versions; Blorb before multimedia claims; graphics host last so text products are not blocked.

**V3 pause (decided):** See [`../decisions/0001-v3-testing-pause.md`](../decisions/0001-v3-testing-pause.md). Linux TUI through P0–P3 is in scope for the first green light (Quetzal mid-game save/restore required). Android text MVP follows after user OK. Later versions use the same host cadence when Infocom titles exist; skip only after user verifies their library (**do not assume V4 has zero Infocom**). Long-term specs remain full V1–8 + Blorb.

---

*Continued in [`01b-conformance-and-tests.md`](01b-conformance-and-tests.md).*
