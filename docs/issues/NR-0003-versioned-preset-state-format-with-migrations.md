# NR-0003 — Versioned preset/state format with migrations

- **Phase:** 0
- **Status:** done-pending-verification
- **Owner:** dev · tester verifies

## Context / scope
NIGHTRIG-STATE text format, migration chain, golden state files, preset diff.

## Acceptance criteria
- [ ] Round trip exact for all parameters
- [ ] Unknown keys ignored, missing keys default, newer versions rejected
- [ ] Migration chain applied in order (test)
- [ ] Golden v1 state file loads in CI forever
- [ ] Stable parameter id list is append-only and tested

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
