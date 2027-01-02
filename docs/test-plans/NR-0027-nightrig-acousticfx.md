# Test plan — Nightrig Acoustic FX (first version)

Automated: `ctest` (`acousticfx`, `golden`, `params`, `state`, `realtime`), the wrapper tests and pluginval strictness 8.

Manual, on the owner's Windows machine (no Windows host is available to the agents):
1. DAW: put it on an instrument track, click through the sixteen instruments while playing. Expect no clicks.
2. Acoustic guitar with a microphone: "Studio Steel", then "Boomy Mic Cleanup": still boomy, or too thin? From a pickup: "Dry Pickup Rescue", Body Mix 0 to 10. Expect less "plastic" and more wood; note the best value.
3. Strummed chords with "Twelve String Strum": is it clean, or does it warble?
4. Solo violin or cello: Tame against bow noise, then String Section. Does one player sound like a section?
5. Trumpet or trombone: every mute; "Talking Plunger" opens with louder notes.
6. Cimbalom or harp: Resonant Strings in the key of the song, then in a wrong key.
7. Accordion with "Musette Accordion": speed of the beating, Detune 0 to 10.
8. Swell on picked guitar: note any missed or doubled notes.
9. Delay Sync with the song running; automate Mute Close and Drive; save and reopen the project.
10. 64-sample buffer at Normal quality: no dropouts.
11. Judge by ear on real tracks: is each starting sound usable, too bright, too wet, too loud?
