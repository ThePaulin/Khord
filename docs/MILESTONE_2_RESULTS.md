# Milestone 2 results

The pure C++ chord engine and its acceptance tests are implemented. The original
routing probe stays available for the pending Windows Cubase test. The project
owner approved continuing with the editor while Cubase verification is pending.

- Free and Guided use the selected formula. Guided exposes in-key hints.
  Diatonic rejects out-of-scale triggers and stacks scale thirds according to
  the selected chord's depth. Its sixth chords add the scale sixth to the
  triad. The available scales are the seven major modes and harmonic minor.
- Extensions retain all chord tones through the selected extension. The exact
  intervals for each quality are asserted in HarmonyTests.cpp.
- Inversion preserves the selected lowest harmony tone, including with bass
  enabled. Spread lifts alternating upper voices. The voicer fits the result
  by octaves into MIDI range. Smooth voice leading minimizes ordered pitch
  movement within these octave, inversion and spacing constraints, then
  prefers the requested register. Equal-cost pitches are visited low to high.
- Keyswitches consume assigned notes. Latches set the baseline for their
  target and the most recent held momentary switch takes precedence. Reset
  discards held switches. Unassigned notes keep the full chromatic range.
- A repeated trigger replaces its channel/note identity. Release restores the
  exact voicing of the previous held trigger. Sustain holds the last chord,
  and lowering sustain releases it on the next block if no trigger is held.
  Auto bass adds the root independently and shares an already present pitch.
  CC64 is consumed without changing the separate chord sustain control.

On Apple Silicon with AppleClang 17, CTest passed all three engine suites in
Debug and UBSan. The macOS routing-probe build also passed all four engine and
processor suites. Tests cover all pitches and inversions, formula and mode
behavior, keyswitch overlap, sample offsets, note ownership at full held
capacity, output channel and bounded input overflow. The engine stress test
forbids C++ heap allocation while processing. Cubase remains pending.
