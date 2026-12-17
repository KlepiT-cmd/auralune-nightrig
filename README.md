<p align="center"><img src="ui/assets/icons/auralune-nightrig-icon-256.png" width="128" alt="Auralune Nightrig"></p>

# Auralune Nightrig

**Every effect. Every amp. Every drum. Under one moon.**

Nightrig is the effects, guitar/bass rig and drum arsenal for **Auralune Studio**,
also shipped as VST3 / AU / AAX / CLAP plugins and a Standalone app.
The full product context lives in [`CLAUDE.md`](CLAUDE.md).

| Status | Phase 0 — Foundations (in progress) |
|---|---|
| Reference module | **Nightrig EQ** — 8 bands, dynamic EQ, linear phase, mid/side, sidechain |
| Formats | Native Auralune module (C ABI), VST3, Standalone, AU (macOS), CLAP, AAX (owner build) |
| Tests | 33 unit/regression tests incl. real-time allocation guard and golden renders |

## Repository layout

```
core/            nightrig_core — shared DSP + platform (no JUCE dependency)
modules/<name>/  one folder per effect/instrument (eq/, registry/)
wrappers/native  Auralune Studio native module (stable C ABI)
wrappers/juce    VST3/AU/AAX/CLAP/Standalone (thin JUCE wrapper + editors)
ui/              design system: tokens, theme, look-and-feel, icons
presets/         factory presets (NIGHTRIG-STATE text format)
content/         project-recorded/licensed IRs & samples (+ licence files)
tools/           nightrig-render (offline render), nightrig-bench (CPU)
tests/           unit tests, golden files
docs/            ADRs, licences, test plans, issues, roadmap, catalogue, DSP notes
.claude/agents/  business, dev, tester, reviewer-merger agent definitions
```

## Build

Core, tests, native module and tools (no external dependencies):

```bash
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

Plugins (fetches JUCE 8 and clap-juce-extensions, or point at local copies):

```bash
cmake --preset plugins            # -DNIGHTRIG_JUCE_PATH=... -DNIGHTRIG_AAX_SDK_PATH=... (AAX: owner machine only)
cmake --build --preset plugins
scripts/run-pluginval.sh build-plugins   # strictness 8
```

Offline render / CPU benchmark:

```bash
build/dev/tools/render/nightrig-render --params
build/dev/tools/render/nightrig-render --in mix.wav --out out.wav --state presets/eq/vocal-presence.nrpreset --hash
build/dev/tools/bench/nightrig-bench
```

## Working agreement

- Branches: `main` (releases, owner approval only) ← `develop` ← `feature/*`, `fix/*`.
- Every PR uses the template in `.github/pull_request_template.md` and needs:
  green CI (Windows + macOS + Linux core), tester sign-off, reviewer-merger approval.
- Hard IP rules (`CLAUDE.md` §2): no third-party brand names, no scraped content,
  clean-room DSP, licences recorded in `docs/licences/`.

See [`docs/roadmap.md`](docs/roadmap.md), [`docs/catalogue/catalogue.md`](docs/catalogue/catalogue.md)
and [`docs/issues/`](docs/issues/).
