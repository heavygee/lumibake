# Repository settings

Owner identity: GitHub user `heavygee`. Probe date: 2026-12-20.

## Visibility plan

Build the public OSS baseline while the repo is still private, then flip
visibility. After the flip, re-run the Tier H probes below.

## Intended public settings

| Control | Target |
| --- | --- |
| Secret scanning | On |
| Secret push protection | On |
| Private vulnerability reporting | On |
| CodeQL default setup | C/C++ + Actions + Python |
| Dependabot alerts and security updates | On |
| Dependabot version updates | `.github/dependabot.yml` (`github-actions`, cooldown 7 days) |
| Branch protection on `main` | Require aggregate check `ci` |
| Allow auto-merge | On, after `ci` is required |
| GitHub Pages | GitHub Actions source |
| Social preview | `.github/social-preview.png` uploaded in Settings |
| Delete branch on merge | On |

## Plan notes

- Branch protection on a private free repo is unavailable. Protect `main` immediately after the public flip.
- This CLI has no pip or npm production lockfile. F-lite `pip-audit` is recorded as not applicable.
- Release train: conventional `feat` / breaking on `main` publishes a GitHub Release. Patch releases are `workflow_dispatch`.
- Dependabot PRs auto-merge on green `ci` via `.github/workflows/dependabot-auto-merge.yml`.
- Sponsor button: waiting on the operator funding handle. Do not invent a `FUNDING.yml`.
- Custom marketing domain: not requested.

## Ship train

`feat` / breaking merges to `main` must produce a GitHub Release covering that HEAD. Patch merges wait for `gh workflow run release.yml -f version=x.y.z`.
