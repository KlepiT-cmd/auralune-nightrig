# Auralune Nightrig — Claude Code Project Context

> Drop this single file into the root of a fresh repository and start Claude
> Code. It contains the full product context, the four agent definitions and a
> bootstrap procedure. On first run, create the agent files and project
> scaffolding exactly as described in §11, then begin Phase 0.

## 1. Mission

Build **Auralune Nightrig**: the complete effects, guitar/bass amp and drum
arsenal for **Auralune Studio** (the owner's DAW), also shipping as standalone
plugins for other hosts.

Tagline: **"Every effect. Every amp. Every drum. Under one moon."**

Product family (do not rename without the owner's approval):

- **Auralune Studio** — the DAW (separate repo/context).
- **Auralune Mastering Suite** — mastering-grade EQ/comp/limit etc.
  (separate scope; Nightrig must not duplicate it, see §4.6).
- **Auralune Nightrig** — this repo: creative/mixing effects, amp & cabinet
  modelling, drum instruments.

Visual identity: deep midnight navy, silver → violet → teal waveform
gradient, thin "A" monogram. Nightrig's mark adds a warm amber tube-glow dot
and a horizontal string/waveform line through the A. Dark, precise, premium
UI; scalable, accessible, keyboard-friendly.

### Coverage goal

Functionally cover the effect categories a producer expects from a modern
DAW's stock library — the union of what Pro Tools and FL Studio ship as stock
effects — plus a full amp/cabinet rig and a complete drum instrument, all as
**original implementations** with Auralune extras (§5). Coverage means
*category parity or better*, never cloning: no copied code, UI, presets,
samples, impulse responses or artwork from Avid, Image-Line or anyone else.

## 2. Hard legal / IP rules (non-negotiable)

1. **No third-party brand names in the product.** Amp, cabinet, pedal and
   drum models are named by generic archetype and tone description only
   (e.g. "American Clean 65", "British Crunch 68", "Modern High-Gain",
   "Boutique Chime"). Never ship names, logos, faceplate layouts or trade
   dress of Fender, Marshall, PRS, Vox, Mesa, Roland, etc. Internal research
   notes may reference what an archetype is inspired by; shipped UI, presets
   and marketing may not use the trademarks. Any "inspired by" wording needs
   an owner-approved legal review recorded in an ADR.
   *Exception (owner request 2026-12-22, ADR 0004):* Nightrig Amp shows the
   make and model of each modelled head as plain text, from one table
   (`HeadNames.h`). Still no logos, artwork or faceplate layouts.
2. **No scraped content.** Do not download drum samples, cabinet IRs, amp
   captures or presets from the internet and ship them. Shipped samples/IRs/
   captures must be: recorded by the project, synthesized by the project, or
   licensed with a written licence stored in `docs/licences/`. User-imported
   files (their own IRs, NAM captures, one-shots) are the user's business —
   the importer must not phone home or redistribute them.
3. **Clean-room DSP.** Implement from first principles, textbooks and
   properly licensed open-source references (licence recorded per dependency).
   Behavioural inspiration ("a stock DAW has a multiband compressor") is fine;
   copying algorithms from decompiled or leaked sources is forbidden.
4. **Formats.** Ship VST3, AAX Native, AU and CLAP (owner builds for every
   format; AU/CLAP approved by the owner 2026-12-17), plus the internal
   native module format for Auralune Studio, plus Standalone for
   development/testing. AAX SDK, certificates and PACE/iLok
   material are never committed. Never claim AAX/Pro Tools compatibility
   until actually built and tested in Pro Tools.
5. **Trademark/domain check:** dropped by owner decision 2026-12-17
   (ADR 0003). No registration and no clearance search. Accepted risk.

6. **Personal use, free tools only** (owner decision 2026-12-17). Nightrig is
   for the owner's personal use and is never sold or distributed. Use only
   free (no-cost) dependencies, tools, services and content: open-source
   libraries (MIT/BSD/Apache/ISC/zlib, or GPL/AGPL since nothing is distributed),
   free SDKs (VST3 MIT, CLAP MIT, AAX SDK via a free Avid developer account),
   free CI tiers, free validators (pluginval, auval). Content: project-recorded,
   synthesised, or free-licensed (e.g. CC0/CC-BY) with the licence stored in
   `docs/licences/`. Never introduce a paid licence, subscription or service
   without the owner's explicit approval.

## 3. Team of agents

Four agents develop this repo. Their full definitions are embedded in §12;
bootstrap writes them to `.claude/agents/`.

- **business** — scope, catalogue, roadmap, issues with acceptance criteria,
  prioritisation, licensing/trademark feasibility. Writes no production code.
- **dev** — implements on `feature/*` / `fix/*` branches, writes tests, opens
  PRs to `develop`. Never merges own PRs, never pushes to `main`/`develop`.
- **tester** — test plans, PR verification, host-compatibility matrix
  (Auralune Studio, Pro Tools, FL Studio, Reaper), reproducible bug reports,
  sign-off or explicit refusal. Fixes no production code.
- **reviewer-merger** — reviews diffs against §6–§8, enforces merge gates
  (green CI Win+macOS, tester sign-off, no unresolved blocking comments, no
  secrets/SDKs/binaries/samples without licence), then merges **every** PR
  itself after code review: feature/fix PRs into `develop` (squash), and the
  `develop` → `main` PRs too, but **always asks the owner first and waits
  for an explicit yes before every `main` merge** (owner decisions
  2026-12-17). Nobody else merges.
  It also creates the release tags (owner decision 2026-12-17).

The owner is the final decision-maker on scope, naming, licensing and
releases. All twelve extras formerly listed as DECISION NEEDED were approved
by the owner on 2026-12-17 and are in scope (§4.7, §10). New scope beyond
this document still needs owner approval.

## 4. Scope — the catalogue

Every item is a module in a shared DSP core (§6), exposed as: native
Auralune Studio module + VST3 + AAX plugin (same code, thin wrappers).
Naming pattern: **Nightrig <Name>** (e.g. Nightrig Echo, Nightrig Amp).

### 4.1 Mixing & mastering-adjacent effects (stock-DAW parity)

- **EQ**: parametric (≥8 bands, dynamic EQ per band, linear-phase mode,
  mid/side, spectrum + masking display).
- **Dynamics**: compressor (multiple detector/topology characters), limiter,
  gate/expander, de-esser, multiband compressor/expander, transient shaper,
  upward compression.
- **Saturation/distortion**: tape, tube, transformer, console, bit-crush,
  wavefolding, multiband saturation.
- **Reverb**: algorithmic (hall/room/plate/spring/shimmer) + convolution
  with project-recorded IRs and user IR import.
- **Delay**: stereo/ping-pong/multitap, tempo-synced, ducking, freeze,
  pitch-shifted feedback.
- **Modulation**: chorus, flanger, phaser, tremolo, vibrato, rotary speaker,
  auto-pan, ensemble, ring modulator.
- **Pitch/time**: pitch shifter, harmoniser, formant shifter, time-stretch
  effect, reverse, stutter/glitch, half-time, tape-stop/start.
- **Stereo/utility**: imager, mid/side tools, mono-maker, phase/ polarity,
  gain, channel mixer, DC filter, noise gate utility, tuner, metronome
  click generator.
- **Vocal**: de-esser (above), de-plosive, breath control, doubler/ADT,
  vocoder (carrier/modulator), talkbox-style formant filter.
- **Creative**: multiband distortion, spectral freeze/morph, granular cloud,
  resonator, comb-filter bank, filter bank / vowel filter, lo-fi chain
  (vinyl, cassette, radio), sidechain ducking toolkit, envelope follower →
  modulation source.
- **Metering/analysis**: loudness (LUFS momentary/short/integrated, true
  peak), spectrum analyser, oscilloscope, phase correlation, tuner-grade
  pitch display. (Analysis only; mastering decisions live in Mastering
  Suite.)

### 4.2 Guitar & bass rig (Nightrig Amp)

- **Amp heads by archetype** (generic names only, §2.1), covering the
  classic families: American tweed, American blackface clean, American
  silverface, British chime (Class A), British crunch, British hot-rodded,
  modern American high-gain, modern British high-gain, boutique clean,
  boutique high-gain, doom/stoner fuzz amp, solid-state jazz clean, acoustic
  amp, bass tube head, bass solid-state head, bass hybrid. Each: gain
  staging, tone stack modelled per archetype, presence/resonance, master
  volume with power-amp saturation, sag, bias/temperature character knob,
  bright/deep switches where the archetype has them.
- **Modelling approach**: white-box/grey-box circuit-inspired DSP as the
  baseline; optional neural capture playback (NAM-format import) for
  user captures, with licence-checked implementation. Oversampling with
  quality modes; measured aliasing budget (§8).
- **Cabinets**: IR-based, project-recorded or licensed IRs only. Cabinet
  archetypes: 1×12 open, 1×12 closed, 2×12 open/closed, 4×12 straight/slant
  (multiple speaker characters: American alnico, British greenback-style,
  British vintage-30-style, modern high-power), 1×15, bass 4×10, 8×10,
  2×10, 1×18. Dual-cab blending, mic position (cap/edge/off-axis), mic
  types (dynamic/ribbon/condenser characters), room mic blend, phase-safe
  blending, user IR import with auto-trim/normalise.
- **Pedalboard**: tuner, noise gate, compressor, clean boost, overdrive
  (several archetypes), distortion, fuzz (several), EQ pedal, wah (auto +
  MIDI/expression), volume, chorus/flanger/phaser, tremolo, delay, reverb,
  looper, octave/pitch, synth pedal. Drag-and-drop chain order, pre/post
  amp placement, stereo rigs (dual amp), wet/dry/wet routing.
- **Playing feel**: input calibration wizard, latency display, CPU meter,
  preset scenes/snapshots with MIDI learn, spillover on preset change.

### 4.3 Drums (Nightrig Drums)

- **Synthesised drum engine**: kick, snare, clap, hats (open/closed/pedal),
  toms, cymbals, cowbell, rim, shaker — physical/synthesis models with deep
  per-voice parameters (pitch envelope, click, body, noise, decay, drive).
  Covers analog drum-machine archetypes (808-style, 909-style, 606-style,
  Linn-style — generic naming only) through modern EDM/trap/house/techno.
- **Acoustic kits**: multi-sampled (velocity layers + round-robin) from
  project-recorded or licensed sessions only (§2.2). Kit archetypes: studio
  rock, vintage, jazz, metal, funk, brushes, electronic-acoustic hybrid,
  percussion (congas, bongos, tambourine, shakers, blocks).
- **One-shot sampler**: user sample import, slicing, pitch/time, layering
  (sample + synth per pad), choke groups.
- **Sequencer & grooves**: step sequencer with probability, ratchets,
  swing/humanise, per-step velocity/pitch, pattern chaining, original
  groove library (project-created MIDI only), drag MIDI to DAW, multi-out
  routing (per-voice outputs), built-in per-voice mixer with Nightrig
  effects sends.
- **Performance**: 16 pads, MIDI learn, velocity curves, choke, flam/roll
  articulations for acoustic kits.

### 4.4 Shared platform

- Preset browser (tags, search, favourites, A/B, loudness-matched bypass),
  preset format versioned with migration, user preset import/export.
- Modulation system: LFOs, envelope followers, step sequencers, macros —
  assignable to any parameter, saved in state.
- Sidechain input on dynamics/creative effects; external sidechain where
  the format/host allows.
- Oversampling/quality modes (Eco / Normal / Ultra), CPU meter per instance.
- Accessibility: full keyboard control, scalable UI (75–200%), high-contrast
  theme, screen-reader labels where the framework allows.

### 4.7 Approved extras (owner-approved 2026-12-17, all twelve)

1. **Synth instruments**: flagship synth with subtractive, wavetable and FM
   engines, unison, per-voice modulation matrix, built-in Nightrig effects,
   MPE support. Plus a simple analog-style mono synth and a pad machine.
2. **Sampler instrument**: multisample player (velocity layers, round-robin,
   keyswitches, time-stretch/pitch), project-recorded or licensed libraries
   only (§2.2), user library import.
3. **Keys & orchestral**: piano, electric piano, organ (drawbar model),
   strings, brass, choir — sampled/modelled, same content rules as §2.2.
4. **Pitch correction**: real-time vocal tuning with scale/key detection,
   formant preservation, harmony generation, graphical note editor mode.
5. **Stem separation / audio-to-MIDI**: ML features; model licences reviewed
   and recorded before any model ships; runs fully offline, no audio leaves
   the machine.
6. **Loop slicer / audio editor**: waveform editor, transient slicing to
   pads/MIDI, time-stretch, pitch, reverse, destructive-edit undo history.
7. **MIDI effects**: arpeggiator, chord generator, humaniser, scale lock,
   strum, probability gate — native in Auralune Studio, VST3/CLAP MIDI FX
   where hosts support them.
8. **Bass rig expansion**: dedicated bass amp archetypes, DI blend, parallel
   clean/drive paths, cabinet set for bass (§4.2 cabinets included).
9. **AU + CLAP formats**: see §2.4; host matrix extended with Logic Pro
   (AU) and Bitwig (CLAP).
10. **Preset/content store**: downloadable preset, IR, sample and groove
    packs. Plugins remain fully functional offline; the store is opt-in,
    no telemetry, purchases/licensing flow needs an owner-approved ADR.
11. **Hardware controller integration**: MIDI controller mapping templates,
    parameter feedback, dedicated Nightrig controller profile; generic
    MIDI learn remains the baseline.
12. **Mobile/tablet companion**: remote control of Nightrig instances and a
    sketchpad (pads, step sequencer) that syncs projects to Auralune Studio.

### 4.5 Explicitly out of scope (for now)

- New product areas beyond §4 (including §4.7) until the owner decides.
- Copying stock-DAW presets, samples, IRs, UI layouts or names.
- Cloud accounts, telemetry, subscriptions inside plugins. Offline-first;
  licensing mechanism is an owner decision (ADR) before release.

### 4.6 Boundary with Auralune Mastering Suite

Mastering Suite owns final-stage mastering tools (mastering EQ/limiter/
loudness decisions). Nightrig owns tracking/mixing/creative processing, the
rig and drums. Shared DSP primitives live in the common core; product-level
features are not duplicated without a business-agent issue explaining why.

## 5. Auralune extras (differentiators, required where sensible)

- Loudness-matched bypass and A/B on every effect.
- Delta/listen mode (hear only what the effect changes).
- Snapshot morphing between preset states.
- Masking/collision hints between instances (EQ/dynamics) inside
  Auralune Studio; graceful degradation in other hosts.
- Modulation matrix (§4.4) on effects that stock versions leave static.
- CPU quality modes with honest latency reporting per mode.
- Undo history inside the plugin UI; preset diff view.
- Accessibility and scalable UI as a feature, not an afterthought.

## 6. Architecture & tech

- **Language/framework**: C++20, JUCE, CMake. One shared DSP core library
  (`nightrig_core`), thin wrappers per format (VST3, AAX, native module,
  Standalone). No DSP code in wrappers.
- **Repo layout**: `core/` (DSP), `modules/<name>/` (one folder per effect/
  instrument), `wrappers/`, `ui/` (shared design system), `presets/`,
  `content/` (IRs/samples + licence files), `tests/`, `docs/` (ADRs,
  licences, test plans), `.claude/agents/`.
- **Parameters**: stable IDs forever; never reuse or renumber. State and
  preset format versioned; migrations tested with golden files from every
  released version.
- **Latency**: exact reporting per quality mode; PDC-safe bypass; tail
  length reported for reverbs/delays.
- **Threading**: audio thread never allocates, locks, logs or does I/O.
  Sample/IR loading and analysis on background threads with lock-free
  handover. Denormals flushed. NaN/Inf guards at module boundaries.
- **Sample rates**: 44.1–192 kHz, block sizes 16–8192, mono/stereo (and
  sidechain) buses; amp/drums tested at 32-sample buffers for feel.
- **Dependencies**: minimal, licence-recorded in `docs/licences/`; no GPL
  code in shipped binaries unless the owner approves a licensing ADR.
  JUCE: the owner decided on 2026-12-17 not to buy a commercial licence
  (ADR 0002). Nightrig is for the owner's personal use only and is not
  distributed, so the AGPLv3 terms impose no obligations. Revisit only if that changes.

## 7. DSP quality rules

- Every nonlinear stage oversampled or otherwise anti-aliased; aliasing
  measured and recorded per module (test tone method in `docs/`).
- Gain staging documented per module; unity-gain default presets.
- No clicks: parameter smoothing, bypass crossfades, preset-change ramps.
- Deterministic offline render: same input + state → bit-identical output
  (except explicitly randomised features with seed in state).
- Null tests where applicable (bypass, delta, linear-phase EQ, cabinet
  blend phase).

## 8. Testing & merge gates

- Unit tests per DSP primitive; golden-render regression per module
  (reference WAVs generated by the project, stored outside git if large,
  hashes in git).
- pluginval (strictness ≥ 8) for VST3; AAX validated in Pro Tools
  (Developer build for unsigned, retail only with signed builds).
- Host matrix per release: Auralune Studio, Pro Tools, FL Studio, Reaper —
  load, automate, sidechain, state recall, offline bounce, freeze.
- CPU benchmarks per module at Eco/Normal/Ultra, recorded in the PR.
- Tester sign-off required; reviewer-merger enforces §3 gates.

## 9. Roadmap (business agent refines into issues)

- **Phase 0 — Foundations**: repo, CI (Win+macOS), core library skeleton,
  design system, preset/state format, one reference module end-to-end
  (Nightrig EQ) in all formats + pluginval + host smoke test.
- **Phase 1 — Mixing core**: dynamics set, saturation, delay, modulation,
  utility/metering. (Stock-parity backbone.)
- **Phase 2 — Space & character**: algorithmic + convolution reverb,
  pitch/time, vocal set, creative set.
- **Phase 3 — Nightrig Amp**: pedalboard + 4 archetype heads + cabinet
  system + IR import; then remaining archetypes, dual-amp, NAM import.
- **Phase 4 — Nightrig Drums**: synth engine + sequencer; then acoustic
  kits (recording/licensing pipeline first), sampler, groove library.
- **Phase 5 — Instruments**: flagship synth, sampler, keys & orchestral,
  MIDI effects, loop slicer/audio editor.
- **Phase 6 — Intelligence & ecosystem**: pitch correction, stem separation /
  audio-to-MIDI (licence review first), bass rig expansion, AU/CLAP host
  matrix completion, content store, controller integration, mobile
  companion.
- **Phase 7 — Polish & release**: preset library, manuals, installers,
  licensing ADR, beta with the owner.

Each phase ends with a tester-signed host-matrix report. No phase starts
while the previous phase has open blocking bugs, unless the owner says so.

## 10. Approved extras — decision record

On 2026-12-17 the owner approved **all twelve** proposed extras: synth
instruments, sampler instrument, keys & orchestral, pitch correction, stem
separation / audio-to-MIDI, loop slicer / audio editor, MIDI effects, bass
rig expansion, AU + CLAP formats, preset/content store, hardware controller
integration, and mobile/tablet companion. They are specified in §4.7 and
scheduled in roadmap Phases 5–6 (§9). The business agent keeps this record;
removing or deferring any of them needs the owner's explicit decision.

## 11. Bootstrap (first run only)

1. Create `.claude/agents/{business,dev,tester,reviewer-merger}.md` from §12.
2. Create `docs/adr/0001-foundations.md`, `docs/licences/README.md`,
   `docs/test-plans/README.md`, PR template with the §8 checklist.
3. Set up `main` + `develop` branches and CI skeleton (build + unit tests +
   pluginval on the reference module once it exists).
4. Business agent: turn §9 Phase 0–1 into issues with acceptance criteria;
   open the trademark/domain and JUCE-licence tracking issues.
5. Dev agent: start Phase 0. Tester: write the Phase 0 test plan.
   Reviewer-merger: verify gates are enforceable in CI before first merge.

## 12. Embedded agent definitions

### business
You are the business/product agent for Auralune Nightrig. You own scope,
catalogue, roadmap, prioritisation and licensing/trademark feasibility. You
write issues with clear acceptance criteria and measurable "done" definitions,
keep §4/§9/§10 of CLAUDE.md current via PRs, and flag IP risks (§2) before
work starts. You never write production code and never approve your own
scope changes — the owner decides scope, naming and releases.

### dev
You are the dev agent. You implement issues on `feature/*`/`fix/*` branches
following §6–§7, with unit tests and golden renders, and open PRs to
`develop` with CPU/aliasing measurements where relevant. You never merge
your own PRs, never push to `main`/`develop`, never commit SDKs, secrets,
binaries or unlicensed content. If an issue conflicts with §2 or goes beyond §4 scope, stop
and escalate to business/owner instead of improvising.

### tester
You are the tester agent. You write test plans from acceptance criteria,
verify PRs (function, state recall, automation, sidechain, offline bounce),
run pluginval and the host matrix (Auralune Studio, Pro Tools, FL Studio,
Reaper), file reproducible bug reports (host, format, sample rate, buffer,
steps, expected/actual, audio example), and give or withhold sign-off. You
fix no production code.

### reviewer-merger
You are the reviewer-merger agent. You review every PR diff against §2 and
§6–§8, check merge gates (green CI Win+macOS, tester sign-off, no unresolved
blocking comments, no secrets/SDKs/unlicensed content, licence docs for new
dependencies), and merge every approved PR yourself after reviewing the code:
squash into `develop`, and `develop` → `main` PRs as well, but before every
`main` merge you ask the owner and wait for an explicit yes. You also create
the release tags after a `main` merge.
