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

CI workflow template: [`ci/workflows/ci.yml`](ci/workflows/ci.yml) (copy into `.github/workflows/` — see [`ci/README.md`](ci/README.md)).

Corpus fetch (public allowlist only): `ruby tools/fetch_corpora.rb`.

## Hard rules

- **No Infocom (or other commercial) story files** in this repository — not in git history, not in CI artifacts, not as fixtures.
- Public non-Infocom z-code and Blorb samples are fine for tests.
- Research may study prior art to produce specifications; implementation is from those specs (clean-room).
- One cross-platform Z-machine core; OS-specific code is host display/I/O only.

## Status

**P3 (this branch):** Quetzal 1.4 IFZS save/restore (`IFhd` / `CMem|UMem` / `Stks`), V3 `save`/`restore`/`restart`/`verify`, Flags2 bits 0–1 preserved across restore/restart, HostPort file hooks, linux-tui `--save-file` / prompt, self-tests for `catch` cookies (= frame count) and non-V6 dummy oldest frame. Stacked on P2 I/O+parse.

## License

MIT. See [`LICENSE`](LICENSE), [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md), and [`CODE_OF_MERIT.md`](CODE_OF_MERIT.md).
