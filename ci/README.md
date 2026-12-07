# CI templates

GitHub App tokens used by automation often **cannot write** `.github/workflows/*`.

Canonical workflow for P0 lives here. To enable Actions, copy once:

```bash
mkdir -p .github/workflows
cp ci/workflows/ci.yml .github/workflows/ci.yml
git add .github/workflows/ci.yml
git commit -m "Enable CI workflow from ci/workflows template"
```

Or paste the same file via the GitHub UI / a human-authenticated push.

The workflow's `build-android` job assembles the debug APK (JDK 21, compile SDK 35, build-tools 35.0.0, NDK 28.2.13676358, CMake 3.22.1) and uploads it as `quendor-android-debug`. `build-core-linux` is unchanged.
