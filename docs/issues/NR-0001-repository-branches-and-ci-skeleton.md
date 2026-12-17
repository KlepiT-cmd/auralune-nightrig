# NR-0001 — Repository, branches and CI skeleton

- **Phase:** 0
- **Status:** done-pending-verification
- **Owner:** dev · tester verifies

## Context / scope
Set up main/develop, CI (ip-guard, core tests on Linux/macOS/Windows, plugin build + pluginval on macOS/Windows), PR/issue templates, branch protection.

## Acceptance criteria
- [ ] `main` and `develop` exist; `develop` is the PR target
- [ ] CI workflow runs on PRs to `develop` and `main`
- [ ] Required checks configured in branch protection (see CONTRIBUTING.md)
- [ ] PR template contains the §8 checklist
- [ ] `scripts/ip_guard.py` fails on a seeded brand name / unlicensed WAV (tester verifies)

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Notes
Branch protection must be configured by the owner on GitHub once the remote exists.

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
