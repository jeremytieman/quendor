# Quendor decisions

Numbered product / policy decisions that lock scope for implementers. These complement (and do not replace) the BCP 14 specs in [`../spec/`](../spec/) or the roadmap in [`../plan/`](../plan/).

| ID | Title | Status |
| --- | --- | --- |
| [`0001-v3-testing-pause.md`](0001-v3-testing-pause.md) | V3 testing-pause carve-out + MIT license | Accepted |
| [`0002-rng-mt19937.md`](0002-rng-mt19937.md) | RNG: mt19937, rejection sampling, counting mode | Accepted |
| [`0003-android-text-view.md`](0003-android-text-view.md) | Android transcript wraps in the text view | Accepted |
| [`0004-android-quetzal-files.md`](0004-android-quetzal-files.md) | Android Quetzal files stay in app-private storage | Accepted |
| [`0005-android-script-noop.md`](0005-android-script-noop.md) | Android text MVP does not write script or transcript files | Accepted |
| [`0006-v4-interpreter-header.md`](0006-v4-interpreter-header.md) | V4 interpreter number, screen size, and capability bits | Accepted |
| [`0007-v4-sound-noop.md`](0007-v4-sound-noop.md) | V4 `sound_effect` is accepted and ignored | Accepted |
| [`0008-v5-screen-units-and-colours.md`](0008-v5-screen-units-and-colours.md) | V5 screen units, default colours, and capability bits | Accepted |
| [`0009-v5-undo-and-revision.md`](0009-v5-undo-and-revision.md) | V5 undo slot, shift edge cases, and Standard 1.0 | Accepted |
| [`0010-blorb-sound-channels.md`](0010-blorb-sound-channels.md) | Blorb sound channels and `sound_effect` | Accepted |
| [`0011-linux-tui-audio-deferral.md`](0011-linux-tui-audio-deferral.md) | Linux TUI audio is deferred | Accepted |
| [`0012-android-companion-blorb.md`](0012-android-companion-blorb.md) | Android companion Blorb under SAF | Accepted |

## Template

Use [`TEMPLATE.md`](TEMPLATE.md) for new entries (Context / Decision / Consequences / Links). For Standard grey-area deviations, also follow the decision-log notes in `docs/spec/04`.
