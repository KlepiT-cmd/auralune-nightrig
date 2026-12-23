# Test plan — Nightrig Vocal FX (first version)

Automated: `ctest` (`vocalfx`, `golden`, `params`, `state`, `realtime`), the wrapper tests and pluginval strictness 8.

Manual, on the owner's Windows machine (no Windows host or recorded singing is available to the agents):
1. DAW: put it on a vocal track, click through the eight voices while playing. Expect no clicks.
2. Set Song key and Scale, Tune Amount 10, Speed 10: every held note sits on the scale; Speed 3 sounds natural.
   Note words where the pitch jumps an octave or a consonant is smeared.
3. Switch Tune on and off while the song runs: the vocal stays in time after the host has taken over the new latency.
4. Harmony "Third + Fifth" with the right key: no wrong notes; "Octave Below" on a high and a low voice.
5. De-Ess, De-Pop and Breath on a dry recording: "s" stays clear, no lisp; word endings are not cut.
6. Robot types on fast words: are they understandable? Try Smear 1 to 5.
7. Delay Sync 1/4 with Duck 8: the echo appears in the pauses, on the grid.
8. "Stutter Hook" with the song running: on the grid, also after a jump in the song.
9. Live microphone, Tune off, 64-sample buffer: no dropouts, no disturbing delay.
10. Load a factory sound: key and scale of the song stay. Save and reopen the project; everything returns.
11. Judge by ear on real tracks: is each starting sound usable, too sharp, too squashed, too wet?
