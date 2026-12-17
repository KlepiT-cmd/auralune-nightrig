# Contributing to Auralune Nightrig

Development is done by four agents (`.claude/agents/`) under the owner's direction.

| Role | Does | Never |
|---|---|---|
| business | scope, catalogue, roadmap, issues, licensing/trademark | production code, own scope approval |
| dev | implements issues on `feature/*`, `fix/*`, tests, PRs to `develop` | merges own PRs, pushes to `main`/`develop` |
| tester | test plans, PR verification, pluginval, host matrix, sign-off | fixes production code |
| reviewer-merger | reviews the code of every PR vs §2/§6–§8, enforces gates, **merges every PR** (`develop` and `main`) | merges without code review |

## Flow
1. business writes an issue (`docs/issues/` template) with acceptance criteria.
2. tester writes/updates the test plan for it (`docs/test-plans/`).
3. dev branches `feature/<id>-<slug>` from `develop`, implements, opens a PR.
4. CI: ip-guard, core tests on Linux/macOS/Windows, plugin build + pluginval on macOS/Windows.
5. tester verifies and posts `SIGN-OFF @ <sha>` or `SIGN-OFF REFUSED`.
6. reviewer-merger reviews and squash-merges into `develop`.
7. Release: reviewer-merger reviews the `develop` → `main` PR, **asks the owner and waits for a yes**, merges, and creates the release tag.

## Branch protection (to configure on GitHub)
- `main`, `develop`: require PR, require status checks `ip-guard`, `core (ubuntu/macos/windows)`,
  `plugins (macos/windows)`; require 1 approval; dismiss stale approvals; no force-push; linear history (squash).
- Only the reviewer-merger merges PRs (both branches).
