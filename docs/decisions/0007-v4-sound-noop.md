# 0007 — V4 sound_effect is a no-op

| Field | Value |
| --- | --- |
| **Status** | Superseded by 0010 when a host can play; still the silent-host behaviour |
| **Date** | 2026-12-11 (PT) |
| **Related** | V4 stage layer 2; `docs/spec/03b` §12; plan phase P6 |

## Context

`sound_effect` is legal in Version 3 and required for later versions. Effects 1 and 2 are beeps; effects 3 and up come from Blorb or another resource file. Blorb playback is plan phase P6, and this V4 stage does not ship a sound device. Flags 1 bit 5 (sound effects available) is a Version 6 capability in `docs/spec/02` §7.2.2 and stays clear.

## Decision

`sound_effect` is accepted and ignored. It does not halt the story, does not change memory, and does not set a capability bit. A later phase can play beeps and Blorb samples without changing the opcode number.

## Consequences

Games that beep (or that start a sampled effect) stay silent. Stories that test the sound capability bit see it clear and should skip effects. V3 `sound_effect`, already a no-op, keeps that behaviour.

## Links

- `docs/spec/03b-io-screen-save-and-conformance.md` §12
- `docs/spec/02-spec-story-file-and-containers.md` §7.2.2
- `docs/plan/01-implementation-plan.md` phase P6
