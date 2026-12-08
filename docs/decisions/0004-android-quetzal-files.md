# 0004 — Android Quetzal files stay in app-private storage

| Field | Value |
| --- | --- |
| **Status** | Accepted |
| **Date** | 2026-12-07 (PT) |
| **Related** | Q-IO-3; Android text MVP; Quetzal 1.4; `docs/spec/03c` |

## Context

A V3 `save` or `restore` has no filename operand. The interpreter asks the player. On Android the story file itself comes from the Storage Access Framework, because it is the player's own file. Doing the same for every mid-game save means a blocking document-creation intent on the machine thread, and that intent is easy to lose across rotation.

Q-IO-3 asks where auxiliary files live. V5 external files are still out of scope for this pause. V3 Quetzal is not.

## Decision

1. Story files are opened with `ACTION_OPEN_DOCUMENT`. They are not copied into the repository or into CI.
2. `save` writes a Quetzal 1.4 file under the app's private `saves/` directory. The player types a file name. The name is a single path segment; the host adds `.ifzs` when the player did not.
3. `restore` lists those files, newest first. Cancel fails the opcode with no diagnostic. A file that is not a matching Quetzal save is still handed to the core, which rejects it and leaves the machine as it was.
4. The hidden score probe stays in the core. It runs before the host is asked for a line, and a `save` inside the probe does not open the dialog.

## Consequences

Saves do not appear in the system file picker. They survive sideloading of a new APK only when Android keeps the app's data; a signature change forces an uninstall, which deletes them. Linux saves stay ordinary paths. V5 auxiliary-file operands are unchanged and still unimplemented.

## Links

- `docs/spec/04-open-questions-and-test-corpora.md` Q-IO-3
- `docs/spec/03c-save-quetzal-and-conformance.md`
- `docs/decisions/0001-v3-testing-pause.md`
