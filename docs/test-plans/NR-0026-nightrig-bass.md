# Test plan — Nightrig Bass (first version)

Automated: `ctest` (`bass`, `golden`, `params`, `state`, `realtime`), the wrapper tests and pluginval strictness 8.

Manual, on the owner's Windows machine (no Windows host or recorded bass is available to the agents):
1. DAW: put it on a bass track, click through the eight heads while playing. Expect no clicks and similar loudness.
2. Bass in the Hi-Z input, 64-sample buffer at Normal quality: no dropouts, the feel is direct.
3. DI Blend from 0 to 10: no hollow or phasey sound on the way.
4. Octaver and Synth: play every string, including a low B or drop tuning. Note where the pitch jumps or drops out.
5. Drive on "Wool Fuzz", Clean Lows 0 and then 150 Hz: the bottom comes back.
6. "Pumping Synth Bass" with the song running: the chop sits on the grid, also after a jump in the song.
7. Load an own cabinet impulse response, save and reopen the project; everything returns.
8. Bass recorded in front of an amplifier: compare the six "Miked Amp" sounds with the same track through a head and cabinet.
9. Synth bass and upright bass tracks: try "Upright Room" and "Dub Weight".
10. Judge by ear on real tracks: is each head usable, too dark, too bright, too distorted? Compare with recordings of the real ones.
