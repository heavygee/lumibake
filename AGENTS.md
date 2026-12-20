# lumibake agents

## Issues-first workflow (mandatory)

**No ticket, no workee.** Do not implement features or bugfixes requested in chat until a tracking GitHub Issue exists.

| Request in chat | Agent action |
|-----------------|--------------|
| New feature | Create issue (`[feat]: …`) via `gh issue create`, then branch |
| Bug / regression | Create issue (`[bug]: …`), then branch |
| Question / explanation only | Answer; no issue required |
| Docs typo (one line) | Fix directly; issue optional |

Before writing implementation code:

1. Confirm repo has a GitHub remote and `gh` auth for the owning identity.
2. Open or find the issue; note the number.
3. Branch name should include the issue number when practical (`feat/123-short-name`).
4. PR body must include `Fixes #N`.

**Exceptions** (no issue required):

- Operator explicitly says "skip issue" or "no ticket".
- One-line typos, comment-only edits, or doc fixes with no behavior change.
- Active production incident when the operator declares hotfix mode.

## Happy git place (session end / between tasks)

Default resting state for this repo is **clean main only**. Before claiming idle, done, or handing off:

1. **Branch:** `main`, tracking `origin/main`, up to date (`git pull --ff-only`).
2. **Worktree:** no extra worktrees (`git worktree list` shows only this checkout).
3. **Working tree:** no uncommitted or untracked work you own for this session.
4. **PRs:** no open PRs left unmerged that this session created or was driving.
5. **Issues:** close GitHub issues this session actually finished.
6. **Local branches:** delete merged topic branches locally and on origin after merge.
7. **Ship:** after **feat / breaking** merges to `main`, a **GitHub Release** exists for that HEAD. Patch merges wait for an on-demand release dispatch.

Never bypass branch protection as routine. If a ruleset blocks a push or merge, stop and ask.

GPU burns run on a host with projectM 3.1.12, an NVIDIA driver, and NVENC. Do not treat a GitHub playlist test as a visual bake proof.
