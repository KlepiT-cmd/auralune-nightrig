## Summary
<!-- What does this PR change and why? Link the issue: Closes #NNN / docs/issues/NNNN-*.md -->

## Type
- [ ] feature  - [ ] fix  - [ ] docs/scope (business)  - [ ] tests/tooling

## CLAUDE.md §8 checklist
- [ ] Unit tests added/updated for every new DSP primitive
- [ ] Golden render added/updated (fingerprint/hash in git, large WAVs outside git)
- [ ] `ctest` green locally; CI green on **Windows + macOS** (+ Linux core)
- [ ] pluginval strictness ≥ 8 passes for VST3 (if a plugin changed)
- [ ] CPU per quality mode recorded below (`nightrig-bench`)
- [ ] Aliasing measured for every nonlinear stage (`docs/dsp/aliasing-method.md`) — or N/A (linear module)
- [ ] Latency reported exactly per mode; bypass is PDC-safe; tail length reported

## §6–§7 engineering rules
- [ ] No DSP in wrappers
- [ ] Audio thread: no allocation / locks / logging / I/O (`realtime` test covers new code paths)
- [ ] Parameter IDs unchanged (additions appended to `tests/golden/*_param_ids.txt` only)
- [ ] State version bumped + migration + golden state file, if the state format changed
- [ ] Parameter smoothing / bypass crossfade / preset ramps — no clicks
- [ ] Deterministic offline render (randomness only with a seed stored in state)
- [ ] Unity-gain default; gain staging documented

## §2 IP / licensing
- [ ] No third-party brand names in shipped UI, presets, docs or code strings (`scripts/ip_guard.py` passes)
- [ ] No scraped samples/IRs/captures/presets; any new content has a licence file
- [ ] New dependencies recorded in `docs/licences/README.md` (no GPL in shipped binaries without an owner ADR)
- [ ] No SDKs, certificates, PACE/iLok material, secrets or binaries committed

## Measurements
| Mode | Quality | CPU % (48 kHz stereo, block 256) | Latency (samples) |
|---|---|---|---|
| | Eco | | |
| | Normal | | |
| | Ultra | | |

## Tester sign-off
<!-- tester agent: "SIGN-OFF @ <commit>" or "SIGN-OFF REFUSED: <reasons>" with host-matrix results -->

## Merge
Only the reviewer-merger merges this PR, after reviewing the code and once all gates pass
(squash into `develop`; `develop` → `main` also by reviewer-merger, but only after the owner says yes). The reviewer-merger also creates the release tag.
