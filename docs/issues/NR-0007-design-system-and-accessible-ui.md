# NR-0007 — Design system and accessible UI

- **Phase:** 0
- **Status:** in-progress
- **Owner:** dev · tester verifies

## Context / scope
Tokens (ui/tokens.json), JUCE look-and-feel, brand icon, Nightrig EQ editor.

## Acceptance criteria
- [ ] Full keyboard operation (Tab focus order, arrow keys on knobs, B = bypass, D = delta, Cmd/Ctrl+Z undo)
- [ ] Scalable 75–200 %
- [ ] High-contrast theme with ≥ 7:1 text contrast
- [ ] Screen-reader titles on all controls
- [ ] Undo history and A/B in the plugin UI

## IP / licence notes
Follow CLAUDE.md §2: generic archetype names only, no scraped content, licences recorded.

## Notes
Preset browser with tags/search is NR-0018.

## Definition of done
Merged to `develop` via PR with green CI (Windows + macOS), tester SIGN-OFF, reviewer-merger approval, measurements in the PR.
