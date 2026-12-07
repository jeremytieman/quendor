# Quendor tools

## Corpus fetch policy (P0)

- Public fixtures only. Allowlisted URLs from `docs/spec/04` / `docs/plan/01b`.
- Downloads land under `cache/corpora/` (gitignored). Never commit story binaries.
- Denylist rejects commercial Infocom-looking basenames.
- CI must not upload Infocom IP; build job fails if such paths are tracked.
- Human Infocom Treasury play-throughs stay on the user machine (decision 0001).

```bash
ruby tools/fetch_corpora.rb
ruby tools/fetch_corpora.rb --fetch
```

Expand ALLOWLIST in `fetch_corpora.rb` only when adding a documented public corpus.
