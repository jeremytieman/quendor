# Quendor implementation plan

Planning docs for a clean-room Z-Machine interpreter (Linux TUI + Android GrapheneOS; shared C++ core).

| File | Contents |
|------|----------|
| [`01-implementation-plan.md`](01-implementation-plan.md) | Goals, clean-room, architecture, V1–8 + Blorb roadmap |
| [`01b-conformance-and-tests.md`](01b-conformance-and-tests.md) | Functionality-over-standards, conformance, test corpora |
| [`02-milestones-and-risks.md`](02-milestones-and-risks.md) | Repo/CI layout, risks, PR milestones, languages |

**Normative specs:** [`../spec/`](../spec/) (Standards 1.1 / Quetzal 1.4 / Blorb 2.0.5 via Quendor BCP 14 docs).

**Status:** Draft for review. No interpreter code in this PR.

**Decisions locked for this draft**

- Languages: C++ shared core; Ruby OK for tooling/tests.
- **One portable Z-machine core** for Linux + Android; only display/thin host I/O is OS-dependent (no duplicate VM).
- Linux: TUI/CLI first and lasting for text-capable games.
- V6: later **graphics-capable host** phase (not day-one Linux GUI for everything).
- First playable testing pause: **V3** — feature carve-out deferred until after this plan is reviewed.
- Clean-room from `docs/spec/`; no Infocom/commercial story binaries in repo/CI.
- **Functionality over standards** when Standard is vague/silent or would break games; log deviations.
