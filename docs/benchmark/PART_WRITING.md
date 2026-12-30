# Instrument parts and mood

Start with Airy in **Planner · Piano MIDI** and **Individual players**. Keep
the assigned players and source timing, then choose the octaves of a
tracked melody together across its instrument handoffs. This gives the
flute the upper register intended by Airy and gives the instruments that
take over the line a compatible register.

## Airy register experiment

The native planner ranks instruments using learned preferences, mood shares
and register. The [section writer](../../Source/engine/MoodPlanner.cpp#L187)
lifts eligible Airy flute notes by an octave. The
[player writer](../../Source/engine/MoodPlanner.cpp#L262) uses the same
instrument score and chooses its sounding octave separately. It considers
recent motion within a player's lane. When the line changes instruments,
that score has no record of the preceding pitch on the source line.

The probe used three original piano fixtures with a held pedal, a moving
bass, or separated calls, plus one block-chord fixture. Each ran at three
transpositions under all eight moods, for 96 cases per variant. The
settings used 384 ticks per quarter and excluded doubling and the optional
answer. The nine Airy piano cases supplied 288 known melody attacks. A
melody link counts when the gap from the previous release is less than a
quarter note. A large leap spans at least 12 semitones.

| Airy piano writing | Mean flute pitch (MIDI) | Melody instrument changes / 270 links | Large melody leaps / 270 links | Melody above support / 288 attacks |
| --- | ---: | ---: | ---: | ---: |
| Current sections | 89.43 | 146 | 123 | 267 |
| Current individual players | 78.19 | 124 | 5 | 265 |
| Flute octave preference on each attack | 89.02 | 134 | 100 | 261 |
| Flute octave lift across each player's connected run | 90.19 | 124 | 96 | 258 |
| Melody octave choice across player handoffs | 88.39 | 124 | 1 | 288 |

The first variant nudged each eligible flute pitch toward the section
writer's upper octave during player scoring. It also changed some instrument
assignments. The second moved an entire flute run up an octave when at least
half its notes qualified and every note fit. All 96 large leaps for that
variant occurred at instrument changes.

The last variant kept every assigned player and used the existing
[piano line tracker](voice_lines.py) to identify melody attacks. A short
dynamic program compared playable octaves within each melody phrase.
It favored the original sounding pitch, with an octave lift as the target
for eligible flute notes. It charged three times as much per semitone of
deviation from the source melodic interval. It kept the same 233 flute
attacks as the current player writer. The tracker selected all 288 known
melody attacks and no accompaniment on these fixtures. Repeating the run
with the known melody labels gave the same result. The denser fixtures
below measure where this result breaks down.

The experimental octave pass covered Airy Piano MIDI. In Airy Block chords,
the mean flute pitch was 81.47 in sections and 78.14 in individual players.
The two flute-only variants raised the player mean to 83.76 and 87.68.
Block-chord writing needs a separate evaluation around the sounding top
voice, common tones, bass and spacing as the voicing changes.

The probe checked range, one sounding note per player, note duration,
velocity, pitch-class coverage relative to the baseline, and omission counts.
The other seven moods produced identical player events in these runs.
The local probe and its scratch native variants are in
`build/planner-part-study`. The workspace passed 30 Python benchmark
tests and six freshly built engine suites. The prototype ran outside
the plug-in.

## Dense piano and crossed voices

The [validation probe](airy_octave_eval.py) writes and rereads original
type-1 piano MIDI with fixtures for dense accompaniment, simultaneous
crossing, staggered crossing, and melody exchange between two voices.
The four transpositions of each fixture peak at ten sounding notes.
Across the 16 cases, a competing voice goes above the marked melody on
252 of 768 melody attacks. The probe also reruns the octave search using
the fixture's marked melody to measure how much of the result depends on
tracking. The octave costs and native player assignments are the same in
both passes.

| Fixture | True melody attacks found by tracker | Handoff leaps of at least 12 semitones, native → inferred → marked | Mean flute MIDI pitch, native → inferred → marked |
| --- | ---: | ---: | ---: |
| Dense accompaniment | 48/192 | 19 → 17 → 1 | 77.12 → 76.95 → 76.49 |
| Simultaneous crossing | 132/192 | 41 → 12 → 0 | 77.25 → 76.38 → 76.29 |
| Staggered crossing | 44/192 | 13 → 13 → 2 | 76.86 → 77.59 → 79.85 |
| Melody exchange | 60/192 | 41 → 31 → 2 | 77.35 → 76.39 → 76.39 |
| **All 16 cases** | **284/768** | **114 → 73 → 5** | **77.13 → 76.88 → 77.45** |

There were 461 instrument handoffs on the marked melody. A handoff changed
the source interval on 214 links in native output, 164 with inference and
32 with the marked melody. The tracker selected 548 attacks, including
264 accompaniment attacks. This accounts for part of the gap between the
inferred and marked passes. Even with the correct melody, the average
flute register gained only 0.32 semitones. The total number of flute attacks
at MIDI 80 or above went from 364 to 354 with inference and 414 with the
marked melody, out of 1,238 in each pass. Correct tracking improves
continuity in this test. Achieving an upper flute register consistently
also needs a mood objective beyond the flute notes already assigned to the
melody.

All 3,264 source attacks in the primary cases retained their exact start,
end, pitch class and velocity. The probe also ran four cases that reached
17 simultaneous source notes. The native 14-player writer omitted 168
of 984 attacks, including 72 melody notes. The octave pass preserved all
816 placed attacks in those cases and restarted the marked phrase search
after each omitted melody attack. All outputs kept their assigned players,
passed range and overlap checks, and preserved note events through a MIDI
round trip. The results reproduced byte for byte. The 30 benchmark tests
and six engine suites passed. These are event measurements on synthetic
material. Perceived Airy character still needs a listening comparison.

```sh
d=build/planner-airy-validation
mkdir -p "$d"
c++ -O2 -std=c++17 -ffp-contract=off -ISource -ISource/engine \
    docs/benchmark/native_mood.cpp Source/engine/MoodPlanner.cpp \
    Source/engine/Orchestration.cpp Source/engine/SectionWriting.cpp -o "$d/native"
python3 -B docs/benchmark/airy_octave_eval.py "$d/native" "$d/results"
```

## What to try next

1. **Improve melody identity before extending the octave pass.** The
   tracker bases roles on sounding pitch rank and uses a pitch-ordered
   match at simultaneous attacks. Evaluate crossing-aware tracking on
   labelled lines and use a conservative fallback when the identity is
   ambiguous. With the marked melody, test an explicit Airy upper-register
   preference across the phrase and check flute pitches and melody contour
   separately. The capacity cases also justify testing melody priority
   before all player slots fill.
2. **Give instruments roles over phrases.** The current model labels the
   highest new onset as lead even if the actual lead is still held. Use a
   tracked role alongside the present attack features. In Pastoral winds,
   test letting one reed finish a short call and passing the answer at a
   rest. In Processional brass, test opening with a clear trumpet line and
   bringing in lower brass on arrivals. In Dark, test using cello or bassoon
   for sustained low material and horn for longer support. Keep mood shares
   as phrase-scale targets with room for a solo or a response. The
   [earlier line study](PLANNER.md#tracking-sections-along-piano-lines)
   found that phrase context ranked likely handoffs better but reduced
   end-to-end handoff F1. Evaluate the decision to pass a line and the
   receiving instrument separately.
3. **Add instrument preferences as soft costs.** Keep playable range and
   player availability as constraints. Test comfortable register by role,
   repeated large leaps in fast passages, and recovery opportunities for
   winds and brass at existing rests. Keep duration edits and articulation
   mapping out of the first pass. A long MIDI note's feasibility depends
   on tempo, dynamics, player and patch.
4. **Judge playability and mood together.** Compare on held-out material
   with the same source and patches. Ask listeners independently about
   instrument writing and mood. Use range, preserved attacks and
   releases, motion across handoffs, and sounding density as diagnostics.
   The current [mood profile](MOOD.md#what-counts-as-a-match) captures
   instrumentation, register and density, with limited evidence about
   when the lead changes hands. Test additional voicing or layering in a
   separate block-chord pass once the phrase test is established.
