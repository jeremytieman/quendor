# quendor research notes

Clean-room Z-Machine research for the **quendor** project (private GitHub: `jeremytieman/quendor`).

Shared core target: Linux TUI + Android apps. These notes cover prior art and authoritative specs for a clean-room implementation.

## Files

| File | Description |
|------|-------------|
| `01-research-brief.md` | Prior art / sources / conflicts / test corpora |
| `02-spec-story-file-and-containers.md` | Story file Part 1: §§1–7 |
| `02a-text-objects-and-dictionary.md` | Story file Part 1b: §§8–13 (text/objects/dictionary) |
| `02b-grammar-blorb-and-conformance.md` | Story file Part 2: §§14–18 (grammar/Blorb/conformance) |
| `03-spec-virtual-z-machine.md` | VM Part 1: §§0–4 |
| `03a-opcodes-stack-and-objects.md` | VM Part 1b: §§5–8 (opcodes/incorporation, props §7.4) |
| `03b-io-screen-save-and-conformance.md` | VM Part 2: §§9–12 (I/O, screen/fonts §10.7, read/parse §11, sound) |
| `03c-save-quetzal-and-conformance.md` | VM Part 3: §§13–20 (Quetzal Stks, §16.3, conformance) |
| `04-open-questions-and-test-corpora.md` | Open questions + public tests |
| `REVIEW-RESPONSE.md` | Coding PR #1 review → edits mapping |

> **Note:** Specs were size-split solely for GitHub MCP push limits (API ~32KB; reliable single-file tool embedding ~15–18KB). Normative text is continuous; section numbers are unchanged. Unsplit copies live under `/workspace/quendor-research/full/` (local only). Primary cut points remain story-file before §14 and VM before §9; extra mid-splits (02a / 03a / 03c) are push mechanics only.

## Clean-room constraints (project policy)

- Study public docs, interpreters, and non-Infocom samples freely.
- **Never** download or store Infocom commercial story-file binaries.
- Public non-Infocom z-code / Blorb samples and public test suites are fine (cite by URL).
- Infocom redistribution legality is treated as unresolved → do not distribute or store them.

## Quick links

- Research brief: [`01-research-brief.md`](01-research-brief.md)
- Story file §§1–7: [`02-spec-story-file-and-containers.md`](02-spec-story-file-and-containers.md)
- Story file §§8–13: [`02a-text-objects-and-dictionary.md`](02a-text-objects-and-dictionary.md)
- Story file §§14–18: [`02b-grammar-blorb-and-conformance.md`](02b-grammar-blorb-and-conformance.md)
- VM §§0–4: [`03-spec-virtual-z-machine.md`](03-spec-virtual-z-machine.md)
- VM §§5–8: [`03a-opcodes-stack-and-objects.md`](03a-opcodes-stack-and-objects.md)
- VM §§9–12: [`03b-io-screen-save-and-conformance.md`](03b-io-screen-save-and-conformance.md)
- VM §§13–20: [`03c-save-quetzal-and-conformance.md`](03c-save-quetzal-and-conformance.md)
- Open questions + tests: [`04-open-questions-and-test-corpora.md`](04-open-questions-and-test-corpora.md)
- Review response: [`REVIEW-RESPONSE.md`](REVIEW-RESPONSE.md)
- Z-Machine Standards Document 1.1: https://inform-fiction.org/zmachine/standards/z1point1/
- IF Archive z-machine specs: https://ifarchive.org/if-archive/infocom/interpreters/specification/
- Blorb 2.0.5: https://eblong.com/zarf/blorb/
