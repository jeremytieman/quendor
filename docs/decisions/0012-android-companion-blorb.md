# 0012 — Android companion Blorb under SAF

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-20 (PT) |
| **Related** | Plan phase P6; Android Storage Access Framework |

## Context

Jeremy's library keeps a raw story beside a `.blb`, for example `BeyondZo.z5` and `BeyondZo.blb`. The Android picker grants read access to the document the player chose. It does not always grant the sibling file in the same folder.

## Decision

1. Open accepts a raw story or a `.zblorb`. A sniffed `FORM....IFRS` file is loaded as a container.
2. After a raw story is chosen, Quendor tries the sibling names `.blb`, `.blorb`, `.zblorb`, and `.zlb` by rewriting the document id. If the provider allows that read, the companion loads with the story.
3. If the sibling cannot be opened, the story still starts and the player is asked to pick the companion or skip it. Skipping leaves the story playable without resources.
4. A process-death session stores the Blorb bytes with the story, so a resume does not need the original URIs again.

## Consequences

A folder grant is not required for the common case where the provider allows a sibling document id. When it does not, one extra pick is enough. The launcher icon is unchanged. The Android version is 0.7.0 (`versionCode` 7).

## Links

- `docs/spec/02b-grammar-blorb-and-conformance.md` §15.7
- `docs/decisions/0004-android-quetzal-files.md`
