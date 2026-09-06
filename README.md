# quendor

Clean-room Z-Machine interpreter targeting:

- Linux TUI (CachyOS and other distros)
- Android (Pixel 10 and Pixel Tablet on GrapheneOS; sideloaded)

Shared **portable** core, thin platform hosts. Specs use BCP 14 language.

## Specs

Research drafts: [`docs/spec/`](docs/spec/).

- [Research brief](docs/spec/01-research-brief.md)
- [Story file and containers (BCP 14)](docs/spec/02-spec-story-file-and-containers.md)
- [Virtual Z-machine (BCP 14)](docs/spec/03-spec-virtual-z-machine.md)
- [Open questions and public test corpora](docs/spec/04-open-questions-and-test-corpora.md)

## Implementation plan

Draft plan (review): [`docs/plan/`](docs/plan/).

## Hard rules

- **No Infocom (or other commercial) story files** in this repository — not in git history, not in CI artifacts, not as fixtures.
- Public non-Infocom z-code and Blorb samples are fine for tests.
- Research may study prior art to produce specifications; implementation is from those specs (clean-room).
- One cross-platform Z-machine core; OS-specific code is host display/I/O only.

## Status

Specs on `master`. Implementation plan under review on branch `docs/implementation-plan` (`docs/plan/`). No interpreter code yet.
