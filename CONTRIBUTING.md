# Contributing

Features and bugs need a GitHub Issue before implementation work.

## Setup

Install the packages in the README, then:

```bash
bash /home/heavygee/coding/lumibake/scripts/build.sh -DNVENC_INCLUDE_DIR=/tmp/nv-codec-headers-13.0/include
```

## Tests

```bash
cmake -S . -B build -DLUMIBAKE_BUILD_BAKER=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

## Commits

Use Conventional Commits: `feat`, `fix`, `docs`, `chore`, `ci`, `test`, `refactor`. Breaking changes use `feat!:` or a `BREAKING CHANGE:` footer.

## Pull requests

Default path is a branch and pull request. Solo direct pushes to `main` are allowed only with a wrap-up pass: tests green, tree clean, and `main` matching origin.

Do not commit secrets, media burns, or `.env` files.
