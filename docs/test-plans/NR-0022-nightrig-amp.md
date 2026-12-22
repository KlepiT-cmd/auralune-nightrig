# Test plan — Nightrig Amp (first version)

Automated: `ctest` (`circuit`, `amp`, `pedals`, `golden`, `params`, `state`, `realtime`) and pluginval strictness 8.

Manual, on the owner's Windows machine (no guitar or Windows host is available to the agents):
1. Standalone: unmute the input, play through each of the 8 heads. Expect no clicks when switching.
2. DAW: load, automate Gain, save and reopen the project; the head, knobs and a loaded user IR return.
3. Load a `.wav` cabinet IR; the sound changes and the file name appears.
4. 64-sample buffer: no dropouts at Normal quality.
5. Judge the voicing of each head by ear; note anything too bright, dark, quiet or loud.
6. Pedals: switch each one on and off while playing, try all eight drives; expect no clicks, and repeats and reverb that ring out.
