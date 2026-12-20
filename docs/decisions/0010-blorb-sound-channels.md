# 0010 — Blorb sound channels and `sound_effect`

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-20 (PT) |
| **Related** | Plan phase P6; `docs/spec/03b` §12; Blorb 2.0.5; decision 0007 |

## Context

Decision 0007 left `sound_effect` as a silent no-op until Blorb playback existed. Z-Machine Standard 1.1 §9.4.2 and Blorb 2.0.5 both split sampled sound from music: a sample interrupts only a sample, and music interrupts only music. That amends the older one-sound rule. Version 3 looping comes from the Blorb `Loop` chunk. Version 5 and later take repeats from the opcode.

The Lurking Horror pacing remark (wait for the current sample to finish one cycle if it started since the last keyboard input) is open question Q-SND-1. This stage does not insert that pause.

## Decision

1. `sound_effect` prepares, starts, stops, and unloads sounds. Numbers 1 and 2 are bleeps. Numbers 3 and up come from the loaded Blorb.
2. `FORM`/`AIFF` is a sample. `OGGV`, `MP3 `, `MOD `, and `SONG` are music. The two channels play together.
3. A natural end on Version 5+ calls the finish routine. Stop, unload, or replacement does not.
4. Version 3 ignores the repeats byte and honours `Loop`. A missing entry plays once. `Loop` is ignored on Version 5+.
5. Flags 2 bit 7 stays set only when the story asked for sound, a Blorb with at least one sound is loaded, and the host reports that it can play. Otherwise the bit is cleared. Flags 1 bit 5 stays clear: that capability is Version 6.
6. The Amiga pacing pause is not implemented.

## Consequences

A host that cannot play still accepts the opcode and stays silent. Decision 0007 remains the behaviour of a host whose `sound_available` is false. A playing host must call `Vm::sound_finished` when a channel ends on its own.

## Links

- `docs/spec/03b-io-screen-save-and-conformance.md` §12
- `docs/spec/02b-grammar-blorb-and-conformance.md` §15
- Blorb 2.0.5, Z-machine compatibility: sample and music channels
- `docs/decisions/0007-v4-sound-noop.md`
- `docs/spec/04-open-questions-and-test-corpora.md` Q-SND-1
