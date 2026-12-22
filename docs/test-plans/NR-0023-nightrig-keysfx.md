# Test plan — Nightrig Keys FX (first version)

Automated: `ctest` (`keysfx`, `golden`, `params`, `state`, `realtime`), the wrapper tests and pluginval strictness 8.

Manual, on the owner's Windows machine (no Windows host or recorded keyboards are available to the agents):
1. DAW: put it after a piano instrument, click through the seven keyboards while playing. Expect no clicks.
2. Grand Piano: Strings from 0 to 10 with staccato chords; the ringing grows and fits the notes.
3. Tonewheel Organ: Rotary Speed Slow → Fast → Brake; the horn spins up and down gradually, in the picture too.
4. Automate Rotary Speed, save and reopen the project; everything returns.
5. 64-sample buffer at Normal quality: no dropouts.
6. Judge by ear on real tracks: is each starting sound usable, too dark, too bright, too wet?
