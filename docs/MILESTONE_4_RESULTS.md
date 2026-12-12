# Milestone 4 results

Khord supports block chords, two strum directions, two arpeggio directions,
interval and gate, velocity scaling and bounded timing and velocity
randomization. Sample-based scheduling crosses blocks. Release, replacement
and panic cancel the old schedule and release exactly the notes already emitted.
Under unusually dense blocks, live note edges retain capacity and excess
scheduled steps wait for the next block.

Four suggestions rank scale-derived and eligible borrowed candidates using
harmonic function and voice movement. They emit MIDI only on interaction.
The bounded history captures selected chord voicings and scaled trigger
velocity. With timing enabled it also captures the relative onsets and hold
lengths. Individual voicings or the full list can be replayed through the same
ownership path. Timings are limited to 30 seconds per interval or hold, and
replay of entries without timing uses fixed 380 ms steps.

On Apple Silicon, all five Debug CTest suites passed. Cases include variable
block lengths, cancellation on a release coincident with an arp step,
deterministic humanization, reversed note order, history limits and timing,
exact-voicing replay, and suggestion playback on explicit input.

## Mood suggestions

The mood tests exercise every scale and harmony mode, alternate chord
ranking, scale membership, Diatonic chord depth, parallel borrowing, secondary
dominants, and Home resolution. The JUCE processor suite verifies that changing
Mood is silent, clicking and releasing a departure or Home produces matching
MIDI, and Home is available when the editor is reopened. It also verifies mood
persistence and migration. All five local Debug CTest suites passed on Apple
Silicon. Mood suggestions still need a manual Cubase session.

The film-scoring mood tests cover all 12 tonics, eight scales, and three
harmony modes. They check the characteristic chord choices, tonic pedals,
Home resolution, and matching Divisi note-offs. The editor tests also
verify that each mood can be selected silently and saved and restored.
The four engine suites passed locally with UBSan. All five release CTest
suites passed on Apple Silicon and under Rosetta.
The first Linux x86-64 installer run exposed a timing dependency in the
editor resize test. The test now polls for the saved size with a deadline.
