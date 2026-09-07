# quendor

Clean-room Z-Machine interpreter targeting:

- Linux TUI (CachyOS and other distros)
- Android (Pixel 10 and Pixel Tablet on GrapheneOS; sideloaded)

Shared **portable** core, thin platform hosts. Specs use BCP 14 language. Licensed under **MIT** ([`LICENSE`](LICENSE)).

## Specs

[`docs/spec/`](docs/spec/).

## Implementation plan

[`docs/plan/`](docs/plan/).

## Decisions

[`docs/decisions/`](docs/decisions/) — including the [V3 testing-pause carve-out](docs/decisions/0001-v3-testing-pause.md).

## Hard rules

- **No Infocom (or other commercial) story files** in this repository — not in git history, not in CI artifacts, not as fixtures.
- Public non-Infocom z-code and Blorb samples are fine for tests.
- Research may study prior art to produce specifications; implementation is from those specs (clean-room).
- One cross-platform Z-machine core; OS-specific code is host display/I/O only.

## Status

Specs and implementation plan on `master`. V3 pause decision under review. No interpreter code yet.
