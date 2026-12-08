# 0005 — Android text MVP does not write script or transcript files

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-07 (PT) |
| **Related** | Android text MVP; `docs/spec/03b` §9.1 streams 2 and 4 |

## Context

Output stream 2 is a transcript of screen text. Output stream 4 is a script of commands the player actually entered. The Linux host sends stream 2 to stderr. The Android host's `transcript_char` and `record_input_char` do nothing: the scrolling view is the only copy of the story text, and there is no command-script file.

The Standard describes both files. A phone MVP that opened another document for every game that toggles scripting would fight the storage sandbox, and this pause does not need those files to play a V3 game.

## Decision

1. The Android text host ignores stream 2 and stream 4. The core still calls the hooks. No Android-specific branch lives in the core.
2. Text the player sees is the capped scrolling view, plus the Quetzal saves in decision 0004.
3. The Linux host is unchanged.

## Consequences

A game that turns scripting on still plays. It does not get a transcript file or a command file from this host. Restoring a Quetzal save does not depend on either file.

## Links

- `docs/spec/03b-io-screen-save-and-conformance.md` §9.1
- `docs/decisions/0003-android-text-view.md`
