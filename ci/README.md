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
