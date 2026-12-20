# 0011 — Linux TUI audio is deferred

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-20 (PT) |
| **Related** | Plan phase P6; `docs/plan/02` §7.2 question 3; decision 0010 |

## Context

P6 asks for sound on the Android host and, if practical, on the Linux TUI. The TUI runs in CI with no audio device, and a terminal player would add a host library or an external process for AIFF, Ogg, and MP3. The core already exposes `HostPort::sound_command` and `sound_available`.

## Decision

The Linux TUI leaves `sound_available` false and uses the default silent `sound_command`. `sound_effect` still runs and does not halt. Flags 2 bit 7 is cleared, so a story that checks the sound request sees that this host cannot play. Playback can be added later behind the same hook without changing the opcode.

## Consequences

Lurking Horror and Sherlock stay silent in the TUI. Android is the host that plays Blorb sound in this stack.

## Links

- `docs/plan/01-implementation-plan.md` phase P6
- `docs/plan/02-milestones-and-risks.md` §7.2
- `docs/decisions/0010-blorb-sound-channels.md`
