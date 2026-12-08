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
