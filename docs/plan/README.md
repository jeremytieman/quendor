# Quendor implementation plan

Planning docs for a clean-room Z-Machine interpreter (Linux TUI + Android GrapheneOS; shared C++ core).

| File | Contents |
|------|----------|
| [`01-implementation-plan.md`](01-implementation-plan.md) | Goals, clean-room, architecture, V1–8 + Blorb roadmap |
| [`01b-conformance-and-tests.md`](01b-conformance-and-tests.md) | Functionality-over-standards, conformance, test corpora |
| [`02-milestones-and-risks.md`](02-milestones-and-risks.md) | Repo/CI layout, risks, PR milestones, languages |

**Normative specs:** [`../spec/`](../spec/) (Standards 1.1 / Quetzal 1.4 / Blorb 2.0.5 via Quendor BCP 14 docs).

**Decisions:** [`../decisions/`](../decisions/) — V3 testing pause: [`0001-v3-testing-pause.md`](../decisions/0001-v3-testing-pause.md).

**Status:** Plan accepted on `master`. First playable testing pause carve-out documented in decision 0001. Android text MVP follows that pause: [`../decisions/0003-android-text-view.md`](../decisions/0003-android-text-view.md), [`../decisions/0004-android-quetzal-files.md`](../decisions/0004-android-quetzal-files.md).

**Decisions locked**

- Languages: C++ shared core; Ruby OK for tooling/tests; **MIT** license.
- **One portable Z-machine core** for Linux + Android; only display/thin host I/O is OS-dependent (no duplicate VM).
- Linux: TUI/CLI first and lasting for text-capable games.
- V6: later **graphics-capable host** phase (not day-one Linux GUI for everything).
- First playable testing pause: **V3** — carve-out in [`../decisions/0001-v3-testing-pause.md`](../decisions/0001-v3-testing-pause.md) (Linux one game + Quetzal mid-save → Android second game).
- Clean-room from `docs/spec/`; no Infocom/commercial story binaries in repo/CI.
- **Functionality over standards** when Standard is vague/silent or would break games; log deviations; elevations not waived.
