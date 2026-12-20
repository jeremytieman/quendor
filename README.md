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

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/hosts/linux-tui/quendor --run path/to/story.z3
```

Requires CMake 3.16+ and a C++17 compiler. Optional: `-DQUENDOR_ENABLE_SANITIZERS=ON`.

CI workflow template: [`ci/workflows/ci.yml`](ci/workflows/ci.yml) (copy into `.github/workflows/` — see [`ci/README.md`](ci/README.md)). The `build-android` job produces the sideload APK.

Corpus fetch (public allowlist only): `ruby tools/fetch_corpora.rb`.

## Android

The sideload build is Android 0.7.0. It plays Versions 1–5, opens a `.zblorb`, and can load a companion `.blb`. Blorb sound plays on Android. The Linux TUI stays silent; see decision 0011.

The text MVP is sideloaded. It is not published on Google Play. Builds from this repository are signed with a stable release key, so a new APK installs over the previous one and keeps saved games and the in-progress session.

The launcher icon is a glowing `>` and cursor in a dark stone doorway (a retro terminal). The source drawings are `hosts/android/app/icon-src/ic_launcher_background.svg`, `ic_launcher_foreground.svg`, and `ic_launcher_monochrome.svg`. The adaptive icon uses the VectorDrawables of the same names under `hosts/android/app/src/main/res/drawable/`, including the gradients. Legacy `ic_launcher.png` (rounded square, corner radius 20% of the side) and `ic_launcher_round.png` (circle) at mdpi through xxxhdpi are the center 72×72 of the 108×108 background-plus-foreground drawing. To swap the icon, replace the three SVGs, update those three VectorDrawables to match, and rerender the PNGs with `python3 hosts/android/app/icon-src/render_legacy_pngs.py` (needs `cairosvg` and `pillow`). minSdk is 26, so API 26 and later use the adaptive icon; the PNGs cover anything that still reads a density bitmap.

1. Open the GitHub Actions run for the commit you want. The job is **build-android**.
2. Download the artifact named **quendor-android-debug**.
3. Unzip it. The file inside is `app-debug.apk`.
4. Install it.
   - From a computer: `adb install -r app-debug.apk`.
   - On the phone: copy the APK across and open it. Allow that app to install unknown apps if Android asks.
5. Open Quendor and tap **Open**. Pick your own story file or a `.zblorb`. If the story has a companion `.blb` in the same folder, Quendor tries to open it. If Android does not allow that, the app asks you to pick the resource file or to play without it. The app does not include any games. In-game save and restore ask for a name and keep Quetzal files in the app's private storage.

An earlier CI build was signed with a debug key that changed between runners. Android refuses to update that install with the stable key. Uninstall it first (`adb uninstall org.quendor.app`), then install. That uninstall deletes every saved game and the in-progress session. After you are on the stable key, later builds update in place.

### Signing

`build-android` passes these repository secrets to Gradle:

- `ANDROID_KEYSTORE_B64` — base64 of the keystore file
- `ANDROID_KEYSTORE_PASSWORD`
- `ANDROID_KEY_ALIAS`
- `ANDROID_KEY_PASSWORD`

When all four are set, the log says `Quendor signing: release keystore` and `apksigner` must show signer certificate SHA-256 `D3:2B:7F:09:16:A3:4B:06:89:98:2C:51:4C:5D:F1:0C:F7:77:41:2C:26:F6:1E:35:E4:F0:DE:72:07:31:CA:9C`. The keystore is PKCS#12. The artifact is **quendor-android-release-signed** and the file inside is `quendor-release.apk`. A push or `workflow_dispatch` in this repository fails if any secret is missing. A pull request opened from this repository has the secrets too, so it signs with the same key. A pull request from a fork cannot read them and falls back to the debug keystore. That artifact is **quendor-android-debug-UNSTABLE-KEY**. Never install an unstable-key build over a play-through: Android will refuse the update or, after an uninstall, the saves and the session are gone. A local build uses the debug keystore unless the four variables are set in the environment. No keystore is committed.

### Limits of this build

Versions 1–3 use a scrolling transcript, a status line, and line input. Version 4 drops the status line: the game draws the upper window in a fixed-pitch grid, and the lower window stays a scrolling transcript with bold, italic, reverse, and monospace. Version 4 can ask for a single key and for timed input. Android plays Blorb sound. There is still no graphics. The lower window wraps on the screen width; a game that sets the fixed-pitch flag is shown in a monospace font. See [decision 0003](docs/decisions/0003-android-text-view.md) and [decision 0004](docs/decisions/0004-android-quetzal-files.md).

## Hard rules

- **No Infocom (or other commercial) story files** in this repository — not in git history, not in CI artifacts, not as fixtures.
- Public non-Infocom z-code and Blorb samples are fine for tests.
- Research may study prior art to produce specifications; implementation is from those specs (clean-room).
- One cross-platform Z-machine core; OS-specific code is host display/I/O only.

## Status

**Android 0.7.0:** the shared core links into `hosts/android` (Kotlin, minSdk 26, no Play Services). Open a story, a `.zblorb`, or a story plus a companion `.blb`. Versions 1–5 play, and Android plays Blorb sound. Save and restore go through Quetzal. Linux TUI plays the same versions and stays silent.

## License

MIT. See [`LICENSE`](LICENSE), [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md), and [`CODE_OF_MERIT.md`](CODE_OF_MERIT.md).
