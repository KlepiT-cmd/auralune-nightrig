# Test plan — Nightrig Keys FX (first version)

Automated: `ctest` (`keysfx`, `golden`, `params`, `state`, `realtime`), the wrapper tests and pluginval strictness 8.

Manual, on the owner's Windows machine (no Windows host or recorded keyboards are available to the agents):
1. DAW: put it after a piano instrument, click through the eight keyboards while playing. Expect no clicks.
2. Grand Piano: Strings from 0 to 10 with staccato chords; the ringing grows and fits the notes.
3. Tonewheel Organ: Rotary Speed Slow → Fast → Brake; the horn spins up and down gradually, in the picture too.
4. Automate Rotary Speed, save and reopen the project; everything returns.
5. 64-sample buffer at Normal quality: no dropouts.
6. Hybrid Rock Piano: play slow chords, then a fast run. The strings follow the chords; note where they pick a wrong note.
7. Factory sound "Ember Intro Pulse" with the song at 110 bpm: the pulses sit on the grid, also after a jump in the song,
   in a loop shorter than a slice, and with a tempo ramp. Expect no clicks when pressing Play while a chord sounds.
8. Judge by ear on real tracks: is each starting sound usable, too dark, too bright, too wet?
