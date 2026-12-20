# Contributing

Features and bugs need a GitHub Issue before implementation work.

## Setup

Install the packages in the README, then from the repo root:

```bash
git clone --branch n13.0.19.0 --depth 1 https://github.com/FFmpeg/nv-codec-headers.git /tmp/nv-codec-headers-13.0
bash scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include
```

## Tests

```bash
cmake -S . -B build -DLUMIBAKE_BUILD_BAKER=OFF
cmake --build build
ctest --test-dir build --output-on-failure
bash scripts/owasp-gate.sh --self-test
bash scripts/owasp-gate.sh
```

GPU bake is a host burn. CI runs the playlist unit tests, not a visual proof.

## Commits

Use Conventional Commits: `feat`, `fix`, `docs`, `chore`, `ci`, `test`, `refactor`. Breaking changes use `feat!:` or a `BREAKING CHANGE:` footer.

## Pull requests

Default path is a branch and pull request. Solo direct pushes to `main` are allowed only with a wrap-up pass: tests green, tree clean, and `main` matching origin.

Dependabot pull requests auto-merge when aggregate `ci` is green. Human pull requests stay manual unless labeled `automerge`.

Never bypass branch protection as routine. If a ruleset blocks a merge, stop and ask the maintainer.

Do not commit secrets, media burns, or `.env` files.
