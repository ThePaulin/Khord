# Individual players on The Great Gate of Kyiv

[See the newer 20-piece orchestral balance comparison](BALANCE.md).
The measurements and MIDI files below are from the original player writer.

**Individual players eliminated same-track polyphony and kept all 2,486 piano attacks and releases at the same ticks, with octave shifts allowed.** The standard planner kept all attacks and 2,482 complete intervals. The average note moved 44.6% closer to its instrument's preferred Bright register.

## Setup

The input is the complete Mutopia piano MIDI of Modest Mussorgsky's
*The Great Gate of Kyiv*. It had the highest peak count among 16 distinct
named movements in the local archive. The selection used only the source
notes. Its peak was 11 simultaneous notes and it had four or more notes
sounding for 88.5% of its active timeline. The timebase was 384 ticks per
quarter. MIDI sustain controllers are excluded by Khord's MIDI importer.

Both runs used **Planner · Piano MIDI → Bright**, with **Instrument
doubling** and **Countermelody** off. The toggle was the only settings change.
The native renderer used Khord's MIDI reader, the planner and the normal
full-score MIDI writer from revision `a966795`. Measurements came from
reopening both exported MIDI files.

| Measure | Standard planner | Individual players |
| --- | ---: | ---: |
| Instrument tracks | 7 | 14 |
| Tracks with two or more notes sounding at once | 7 of 7 | **0 of 14** |
| Wind and brass tracks with polyphony | 3 of 3 | **0 of 6** |
| Peak notes on any track | 3 | **1** |
| Share of sounding track time with polyphony | 13.0% | **0.0%** |
| Attacks on notes involved in an overlap | 620 | **0** |
| Out-of-range notes | 0 | 0 |
| Mean distance from preferred register | 4.99 semitones | **2.77 semitones** |
| Attacks preserved at the same tick and pitch class | 2,486 of 2,486 | 2,486 of 2,486 |
| Attacks and releases both preserved | 2,482 of 2,486 | **2,486 of 2,486** |

Two flutes sounded together for 59.9 quarter-note beats across **Flute 1**
and **Flute 2**. Two trumpets sounded together for 3.9 beats across
**Trumpet 1** and **Trumpet 2**. Violin I divisi sounded together for 51.0
beats. Each named part had its own MIDI channel. Across 2,139 successive
notes within a player part with gaps of at most one beat, the median
interval was one semitone and 95% were five semitones or less.

The orchestration also changed. Trumpet attacks went from 355 to 49 and
cello attacks went from 179 to 594. The preferred register result is a
score-wide measure against the same Bright register targets, so instrument
redistribution contributes to it. This is a one-piece test of playable
player parts and register placement. It does not measure breath, bowing,
or listening preference.

## Measurement and files

A note sounds from its onset up to its release. Adjacent notes that meet
at a single tick are legal. The overlap percentage divides ticks with
multiple notes by total ticks with any note, summed over tracks. Source
matching consumes each note at most once. Attack matching uses onset and
pitch class. Full interval matching also requires the release tick.
Playable limits come from Khord's instrument table. Preferred centers
come from the Bright palette and are MIDI pitches 80 (flute), 73 (oboe),
72 (trumpet), 76 (Violin I), 68 (Violin II), 62 (viola) and 55 (cello).
The render repeated byte-for-byte. Both exports preserve the source tempo,
meter and key events.

- [Piano input](great-gate-piano.mid)
- [Standard planner MIDI](section-tracks.mid)
- [Individual players MIDI](individual-players.mid)
- [Per-track measurements](by-track.csv)
- [Full metrics](results.json)

From the repository root, with a built macOS Ninja Release configuration
and Python with Mido available, copy the benchmark inputs into a scratch
build directory. Replace the CMake build directory with your own.

```sh
out=build/individual-player-benchmark
mkdir -p "$out"
cp docs/benchmark/individual-players/{great-gate-piano.mid,build-render.py,render.cpp,measure.py} "$out/"
python3 "$out/build-render.py" build/planner-macos
"$out/render" "$out/great-gate-piano.mid" "$out" > "$out/part-metadata.csv"
python3 "$out/measure.py"
```

The source is from the Mutopia Project's Pavel Lamm edition of *Pictures
at an Exhibition*, maintained by Knute Snortum (Mutopia-2016/12/31-475).
The exported arrangements change instrumentation, register and part
assignment and are shared here under CC BY-SA 4.0. [Source edition](https://sca.uwaterloo.ca/Mutopia/cgibin/piece-info.cgi?id=475) · [License](https://creativecommons.org/licenses/by-sa/4.0/)
