# Repository settings

Owner identity: GitHub user `heavygee`. Probe date: 2026-12-20.
Visibility: public. Homepage: https://heavygee.github.io/lumibake/

## Live probe

| Control | State |
| --- | --- |
| Secret scanning | Enabled |
| Secret push protection | Enabled |
| Private vulnerability reporting | Enabled |
| CodeQL default setup | Configured: `actions`, `c-cpp`, `python` |
| Code Quality | Unavailable on this plan (`404`) |
| Dependabot alerts | Enabled |
| Dependabot security updates | Enabled |
| Dependabot version updates | `.github/dependabot.yml` (`github-actions`, cooldown 7 days) |
| Branch protection on `main` | Required check `ci`; pull request required; approving reviews `0`; admins may bypass |
| Allow auto-merge | On |
| GitHub Pages | GitHub Actions; https://heavygee.github.io/lumibake/ |
| Social preview file | `.github/social-preview.png` committed; upload once in Settings → General → Social preview |
| Delete branch on merge | On |
| Sponsor button | Waiting on the operator funding handle. No `FUNDING.yml` until that handle is named. |

## Notes

- This CLI has no pip or npm production lockfile. F-lite `pip-audit` is not applicable.
- Release train: conventional `feat` / breaking on `main` publishes a GitHub Release. Patch releases are `workflow_dispatch`.
- Dependabot PRs auto-merge on green `ci`. Native auto-merge is also enabled now that `ci` is required.
- Contact paths stay on GitHub. This project does not publish an email address.
- Custom marketing domain: not requested.
- Required merge gate is the aggregate check `ci`.

## Ship train

`feat` / breaking merges to `main` must produce a GitHub Release covering that HEAD. Patch merges wait for `gh workflow run release.yml -f version=x.y.z`.
