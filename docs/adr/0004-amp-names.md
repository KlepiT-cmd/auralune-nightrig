# 0004 — Real amplifier names in Nightrig Amp

**Status:** accepted on the owner's request. The owner was told on 2026-12-22 how the names appear and that the repository is public, and can still ask for the generic names back.
**Date:** 2026-12-22 · **Decided by:** owner (request), dev (form)

## Context
CLAUDE.md §2.1 rules out third-party names in the product, and on 2026-12-17 the owner approved generic archetype
names. On 2026-12-22 the owner asked to see concrete Marshall, Fender, Vox, PRS and similar heads.
Nightrig is for personal use and is not distributed (§2.6), but the source repository has been public since 2026-12-19.

## Decision
- Each head shows its make and model as plain text, next to the approved archetype name.
- The names live in one file, `modules/amp/include/nightrig/amp/HeadNames.h`. `ip_guard.py` exempts that file only.
- Parameter values, state, presets and host automation use the archetype names, so changing the display never breaks a project.
- No logos, artwork, brand colours or faceplate layouts. Cabinets, speakers and microphones keep generic names.

## Consequences
The names are visible in a public repository: in the table, in `docs/dsp/nightrig-amp.md`, this ADR and the screenshot in `docs/images/`.
Blanking the table removes them from the plugin; the documents and git history need separate edits.
Revisit before any distribution.

## Amendment 2026-12-23 — bass heads
Nightrig Bass follows the same rules, with a second table: `modules/bass/include/nightrig/bass/BassNames.h`. `ip_guard.py` exempts these
two tables only. The names also appear in `docs/dsp/nightrig-bass.md` and its screenshot. Showing real bass amplifier names is the
team's reading of the owner's request for the guitar heads; the owner has not confirmed it for bass.
