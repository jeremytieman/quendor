# 0001 — V3 testing-pause carve-out

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-09-06 (PT) |
| **Related** | `docs/plan/` phases P0–P3; M-pause |

## Context

The implementation plan covers full Z-machine V1–8 + Blorb, with a first **playable testing pause at V3**. The plan deferred which features count as “V3 done.” This decision locks that carve-out, the host cadence for later versions, and the project license.

Architecture reminders (unchanged):

- Single **cross-platform C++** `quendor-core`; Linux TUI + Android (+ later V6 graphics) are **thin hosts** (display / input / files only).
- **No duplicate VM** per platform.
- Clean-room from `docs/spec/`; **functionality-over-standards** + decision log; Quendor elevations (Quetzal, font 2 → 0, Blorb channels, honest `$32`/`$33`) are not waived.
- **No Infocom/commercial story binaries** in repo, CI, or fixtures.

## Decision

### License

Quendor source and project docs are licensed under the **MIT License** (see repo-root [`LICENSE`](../../LICENSE)). Hobby project; attribution/credit required if reused.

### V3 testing-pause pattern

1. **Linux TUI first.** Implement through plan **P0–P3** + a playable Linux TUI. User plays through **one** V3 game end-to-end. **Quetzal mid-game save and restore is required** before Linux V3 is called done.
2. **Then Android.** After user green-lights Linux V3, ship Android text MVP (same core). User plays through a **second** V3 game and tests on Pixel 10 / Pixel Tablet (GrapheneOS, sideloaded).
3. **Later versions.** Once both hosts work for V3, use the **same host cadence** (Linux playable → user OK → Android playable → user OK) for later story versions that have **released Infocom** titles.
4. **Skip only after verify.** Versions with **no** Infocom releases may be skipped in the Infocom play-through cadence **only after** the user verifies their library. **Do not assume V4 has zero Infocom titles** — public catalog lists V4 Infocom games (e.g. *A Mind Forever Voyaging*, *Trinity*, *Bureaucracy*, *Nord and Bert*). Flag as **verify-before-skip**.

### In scope to reach Linux V3 green light

Aligns with plan **P0–P3**:

| Phase | Scope |
| --- | --- |
| **P0** | Build/CI skeleton, decision-log stub, corpus fetch policy, **MIT `LICENSE`** |
| **P1** | Portable `quendor-core`: loader, decode, stack/call, objects/props, Z-text (**include V1/V2 shift-lock** in core even while testing V3) |
| **P2** | Streams; V3 status / `show_status`; `sread` / parse / `tokenise`; dictionary |
| **P3** | Quetzal save/restore; restart; verify; basic errors; Quetzal self-tests (`catch` = frame count; non-V6 dummy oldest frame) |
| **Host** | Linux TUI playable |
| **Fixtures** | Public non-Infocom V3 z-code only in CI/dev |

### Out of scope until after the respective pauses

- V4–V8 feature work beyond what shared core already gained “for free”
- Blorb / sound
- V6 graphics host
- Timed input / Unicode beyond what V3 needs
- Duplicate VM per platform

### Test games

- **Human end-tests:** User’s Infocom Treasury (or other personal) V3 files — **never commit** them.
- **CI / day-to-day:** Public non-Infocom V3 z-code (see `docs/spec/04`).
- User **picks** which two V3 titles are the Linux and Android play-throughs; record them in a follow-up note or this file’s history when chosen.

## Consequences

- Coding starts implementation at P0→P3 + Linux TUI toward the Linux V3 pause; Android text MVP is gated on user green-light of Linux.
- Plan M-pause is satisfied by this document; open questions in `docs/plan/02` item 1 (V3 carve-out) and item 4 (license) are closed.
- Long-term specs remain full V1–8 + Blorb; this only sequences testing pauses.

## Links

- Plan: [`../plan/01-implementation-plan.md`](../plan/01-implementation-plan.md) §3
- Specs: [`../spec/`](../spec/)
- License: [`../../LICENSE`](../../LICENSE)

## Outcome

| Field | Value |
| --- | --- |
| **Date** | 2026-12-07 (PT) |

The owner gave the Linux V3 gate on this date: the green light to begin the Android text MVP. He finished *Enchanter* on the Linux host. His only remaining issue was word wrap, fixed in `651325d` (the same patch is `3390887` on `master`). He confirmed: “Word wrap works great.”
