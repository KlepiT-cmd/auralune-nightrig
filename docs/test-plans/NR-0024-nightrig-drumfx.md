# Test plan — Nightrig Drum FX (first version)

Automated: `ctest` (`drumfx`, `golden`, `params`, `state`, `realtime`), the wrapper tests and pluginval strictness 8.

Manual, on the owner's Windows machine (no Windows host or recorded drums are available to the agents):
1. DAW: put it on a drum bus, click through the eight drums while playing. Expect no clicks.
2. Kick track with bleed: Gate on, lower Threshold until every hit passes; the bleed between hits disappears.
3. Hybrid Rock Kit on a full kit: Layer "Listens to" Kick, then Snare. Note hits it misses or adds, and the kind of kit.
4. Layer Dry at 0: only the new drum remains and follows the loudness of the playing.
5. Snare with "Big Gated Snare": the reverb is cut cleanly; Gate Hold changes the length.
6. "Stutter Machine" and Delay Sync 1/8 with the song running: both sit on the grid, also after a jump in the song.
7. Automate Drive and Chop, save and reopen the project; everything returns.
8. 64-sample buffer at Normal quality: no dropouts.
9. Judge by ear on real tracks: is each starting sound usable, too hard, too dull, too wet?
