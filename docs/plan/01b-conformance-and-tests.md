# Quendor implementation plan (Conformance & tests)

> Continuation of [`01-implementation-plan.md`](01-implementation-plan.md).

## 4. Conformance stance

### 4.0 Functionality-over-standards (repeat for implementers)

**Functionality over standards** (§1.4) is part of Quendor’s conformance stance, not an escape hatch: follow the Standard when it is clear and games still work; when it is vague, silent, or would break real-game behaviour, functionality wins and the deviation is decision-logged (game/fixture + rationale). Unpublished IFTF notes are not normative until explicitly adopted. Conformance claims (`$32`/`$33`) must stay honest: do not claim Standards 1.1 behaviours that are unimplemented. Deviations that preserve playability are first-class, logged, and tested against the cited public fixture — not justified by reading other terps’ source.

**Elevations are not waived** by §1.4 — see the non-negotiable table in `01-implementation-plan.md` §1.4 (Quetzal; `catch`/dummy frame; font 2 → 0; Blorb channel split; honest `$32`/`$33`).

### 4.1 Authority

| Source | Role |
| --- | --- |
| Z-Machine Standards Document **1.1** | Primary behavioural bible |
| Quetzal **1.4** | MUST for Quendor saves |
| Blorb **2.0.5** | Packaging; sound channel split when Blorb-backed |
| Quendor `docs/spec/` | Implementer contract + elevations (§0.1.1) |
| IFTF GitHub issues / unpublished notes | **Not** automatically normative; adopt only when they help functionality **and** are explicitly decision-logged (§1.4) |

Header `$32`/`$33`: write `1.1` only when corresponding 1.1 behaviours are actually present.

### 4.2 Open questions that still need product/policy decisions

From `docs/spec/04` — must be decided before locking related behaviour (not all block P0):

| ID | Topic | Blocks |
| --- | --- | --- |
| Q-ERR-* | Error verbosity defaults (dev vs player) | P3 polish |
| Q-STK-1/2/4 | Stack size; unified vs split; V6 user-stack growth | P1 / P7 |
| Q-SCR-* / Q-IO-* | Split/cursor quirks; transcript prompts; Android file sandbox | P2 / Android |
| Q-SAV-* | Undo depth; EXT prompt defaults; association strictness | P3 |
| Q-RND-1 | Predictable RNG for tests | Decided — [`0002`](../decisions/0002-rng-mt19937.md) |
| Q-SCOPE-* | Ship profiles (text / +sound / full V6); Standard revision at v1.0 | Release |
| Q-SCR-5 | V6 host details (partially answered: later graphics host exists; UX stack TBD) | P8 |

Record each resolution in the decision-log template in `docs/spec/04`.

---

## 5. Test strategy

### 5.1 Principles

- Prefer **compiler-generated** Inform 6 / ZILF fixtures under Quendor license (long-term gold).
- Fetch public corpora by **URL at CI time** or via a documented Ruby fetcher into a **gitignored** cache — never commit Infocom commercial binaries.
- Oracles: run public checkers; compare outcomes — do not open terp source to “see how they did it.”
- P3 harness **MUST** cover Quetzal self-tests: `catch` = frame count round-trip; non-V6 dummy oldest frame.

### 5.2 Suites (from `docs/spec/04`)

| Corpus | URL | Use |
| --- | --- | --- |
| CZECH 0.8 | https://ifarchive.org/if-archive/infocom/interpreters/tools/czech_0_8.zip | Broad compliance |
| Praxix | https://ifarchive.org/if-archive/infocom/interpreters/tools/praxix.zip | Unit / V5+ |
| TerpEtude | https://ifarchive.org/if-archive/infocom/interpreters/tools/etude.tar.Z | I/O |
| strictz | https://ifarchive.org/if-archive/infocom/interpreters/tools/strictz.z5 | Strictness |
| **Unicode** (David Kinder) | Package https://ifarchive.org/if-archive/infocom/interpreters/frotz/WindowsFrotz.zip — members `Examples/Unicode.z5` and `Examples/Unicode.inf` (App C map: https://www.inform-fiction.org/zmachine/standards/z1point1/appc.html) | Unicode I/O / `@check_unicode` / `@print_unicode` — CI allowlist **MUST** match `docs/spec/04` |
| Advent matrix `.z3/.z5/.z6/.z8` | https://ifarchive.org/indexes/if-archive/games/zcode/ | Version soak |
| Blorb demos | https://eblong.com/zarf/blorb/ | Container / resources |
| Mysterious Adventures z6+Blorb | https://www.ifarchive.org/if-archive/scott-adams/games/zcode/ | V6+Blorb public |
| ifvms.js tests | https://github.com/curiousdannii/ifvms.js | Optional cross-check ideas for fixtures (not source copying) |

Inform-generated Unicode fixtures remain a good **additional** recipe, not a substitute for the pinned WindowsFrotz Examples above.

### 5.3 Ruby role

- Fetch + integrity check (checksums) of allowlisted URLs (including WindowsFrotz Unicode members).
- Drive headless core (CLI) for golden stdout / Quetzal round-trips (`catch` frame-count; non-V6 dummy frame).
- Generate Inform 6 `-v3`…`-v8` harnesses in CI or offline and commit **sources** + generated `.z*` only when license-clear.

---

*Continued in [`02-milestones-and-risks.md`](02-milestones-and-risks.md).*
