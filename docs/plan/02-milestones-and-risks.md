# Quendor implementation plan (Part 2)

> Continuation of [`01-implementation-plan.md`](01-implementation-plan.md) / [`01b-conformance-and-tests.md`](01b-conformance-and-tests.md).

## 6. Repo layout, build, CI sketch

### 6.1 Proposed layout (evolve in later PRs)

```
quendor/
  docs/spec/          # normative (exists)
  docs/plan/          # this plan
  docs/decisions/     # decision-log entries (Standard deviations, Q-* resolutions)
  core/               # C++ quendor-core (ONLY Z-machine implementation; portable)
  hosts/linux-tui/    # thin TUI/CLI host_port adapter
  hosts/android/      # thin Android host_port adapter (Kotlin + NDK)
  hosts/graphics/     # later V6-capable host_port adapter (stub until P8)
  tools/              # Ruby: fetch, fixtures, harness
  fixtures/generated/ # Inform/ZILF outputs (no Infocom commercial)
  .github/workflows/  # build + test
```

There is **one** VM under `core/`. Hosts must not reimplement opcodes, objects, text, or save logic.

### 6.2 Build

- CMake (or Meson) for `core` + `linux-tui`; C++17 or C++20 — pick one in P0 and stick to it.
- Android: Gradle + CMake/NDK **linking the same** `quendor-core`.
- Sanitizers in Debug CI jobs (ASan/UBSan) for core.

### 6.3 CI (GitHub Actions)

| Job | What |
| --- | --- |
| `build-core-linux` | Configure + build + unit tests |
| `ruby-harness` | Bundle + run fixture/oracle scripts |
| `fetch-corpora` | Optional scheduled/allowlisted download into cache (never upload Infocom) |
| `android-assemble` | Assemble sideload APK linking shared core (no Play requirement) |

**Artifact policy:** Build outputs and public fixtures only. Fail CI if a path matches known Infocom commercial patterns or if fetch hits a denylist.

### 6.4 Workflow

Every change: branch → PR → human review on GitHub. Prefer small vertical slices (see §8). Overnight agents may open PRs; they must not merge without review.

---

## 7. Risk register + open questions for the user

### 7.1 Risks

| Risk | Mitigation |
| --- | --- |
| Clean-room contamination | Spec-only reading list; no terp source in contributor workflow; decision log for ambiguities |
| Accidental Infocom binaries | CI denylist; fetcher allowlist; docs hard rule |
| Blind Standard-purism breaking games | **Functionality-over-standards** (§1.4): clear Standard obeyed when it does not prevent play; otherwise log deviation + fixture |
| Treating unpublished IFTF notes as law | Adopt only when helpful and explicitly logged |
| Accidental per-platform VM forks | Architecture MUST: one `core/`; hosts are adapters only; review PRs that touch both |
| V6 underestimation | Explicit P7/P8; honest capability bits; TUI never claims full V6 |
| Android storage / GrapheneOS friction | SAF early; study Fabularium/Parchment patterns as **product** prior art only |
| Spec underspecification | Already tightened in PR #1 follow-ups; remaining Q-* tracked |
| Scope creep before V3 pause | Freeze pause checklist in a short follow-up decision doc |

### 7.2 Open questions for the user (product)

1. **V3 playable pause:** Which features are in/out? (Deferred by design — schedule a review after this plan merges.)
2. **V6 graphics host UX:** SDL2 desktop vs Android-first canvas vs both? (Host existence decided; stack TBD at P8 kickoff.)
3. **Sound on Linux TUI:** Required for “+sound” profile before P8, or defer all audio to Android + later?
4. **License for Quendor code** (MIT vs Apache-2.0 vs other) — pick before external contributors.
5. **Interpreter number / Beyond Zork quirks** (Q-HDR-2 / Q-SCR-6): generous compatibility vs strict Standard? (Apply §1.4 — functionality first.)
6. **Multi-undo** (Q-SAV-2): single Standards undo vs multiple levels for players?

Ask CoS (not ad-hoc in random PRs) when a phase is blocked on these.

---

## 8. Suggested PR / milestone sequence

| Milestone | Example PR themes | Notes |
| --- | --- | --- |
| M0 | This plan; decision-log file; CI skeleton; `.gitignore` for corpora cache | No VM yet |
| M1 | `core` skeleton + decode + stack + call | Headless tests |
| M2 | Objects + text print | |
| M3 | Linux TUI stub + streams + V3 status + read/parse | Toward pause |
| M4 | Quetzal + undo + restart | |
| **M-pause** | **User-defined V3 playable checklist** | Separate short decision PR |
| M5 | Android text MVP linking **same** core (dark default, accessible colours, SAF) | Parallelizable after M3 |
| M6 | V4–5 / timed / Unicode / styles | |
| M7 | V7–V8 addressing | |
| M8 | Blorb + sound | |
| M9 | V6 partial + capability honesty | |
| M10 | Graphics host + full V6 | Later phase |

Each milestone may be multiple PRs. Do not merge without review.

---

## 9. Language choice (explicit)

| Layer | Choice | Why |
| --- | --- | --- |
| Shared core | **C++** | Control, NDK-friendly, single library for both hosts |
| Tooling / tests | **Ruby** | Fast harnesses, fetch scripts, CI glue |
| Android UI | **Kotlin** | Platform idiomatic host only — not a second VM |
| Anything else | **Exception required** | Document in decision log before introducing |

No strong case is made here for Rust/Go/Swift in the core; C++ remains the default.

---

## 10. Document history

| Date (PT) | Change |
| --- | --- |
| 2026-09-06 | Initial implementation plan draft; V6 later graphics host; V3 pause deferred; functionality-over-standards; portable shared-core MUST. |

---

*End of implementation plan draft.*
