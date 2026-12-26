# NR-0006 — Native Auralune Studio module ABI

- **Phase:** 0
- **Status:** done-pending-verification
- **Owner:** dev · tester verifies

## Context / scope
Stable C ABI shared library for Auralune Studio.

## Acceptance criteria
- [ ] `nightrig_native.h` documents threading rules
- [ ] ABI test covers enumerate/create/process/state/spectrum
- [x] ABI 2: song position, offline mode, update interval, automatable flag and user cabinet IR (`tests/test_native.cpp`)
- [ ] Auralune Studio team confirms loading (cross-repo)

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
