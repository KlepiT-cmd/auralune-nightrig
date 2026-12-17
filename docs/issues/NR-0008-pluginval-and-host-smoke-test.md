# NR-0008 — pluginval and host smoke test

- **Phase:** 0
- **Status:** in-progress
- **Owner:** dev · tester verifies

## Context / scope
pluginval strictness ≥ 8 in CI, host smoke test for the Phase 0 report.

## Acceptance criteria
- [ ] pluginval strictness 8 passes on macOS and Windows CI
- [ ] Phase 0 host-matrix report signed by tester (docs/test-plans/phase-0-test-plan.md)

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Notes
Verified locally on Linux VST3 (strictness 8: SUCCESS).

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
