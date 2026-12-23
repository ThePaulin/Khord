# Orchestral balance with Individual players

Individual players now use the section planner's instrument priorities.
The score accounts for each mood's target instrument shares, learned
preferences, register and desks already used on the same attack. A player
must be free for the whole note, and playable octaves and recent motion
help choose the lane. Full mood assigns optional doubling after the
principal notes.

## Results

The [360 case scores](balance.csv) compare the new and original player
writers against the standard planner from `b3428a3`. The panel uses the
complete *Great Gate of Kyiv* and 19 works or excerpts from the pinned LOP
archive, including chorales, a fugue, Mahler symphony excerpts, Debussy's
*Nuages* and Grieg's *Morning Mood*. Every piece runs as Piano MIDI and as
inferred block chords under all eight moods, with an extra Full pass with
doubling enabled in each input mode. Countermelody is off throughout.

| Mean difference from standard planner | Original players | Balanced players |
| --- | ---: | ---: |
| Instrument share by attack count | 22.20% | 0.85% |
| Instrument share by note duration | 21.48% | 2.23% |
| Family share by note duration | 11.18% | 1.12% |
| Instrument duration share, piano only | 21.77% | 4.01% |
| Instrument duration share, chords only | 21.19% | 0.45% |
| Instrument duration share, Full with doubling | 18.86% | 3.71% |

Share difference is half the sum of absolute differences in normalized
shares. It gives the fraction of attacks or summed note duration that
would need to move between instruments or families. Each case has equal
weight. Instrument duration improved in 356 of 360 cases. The four
regressions were at most 2.63 percentage points.

In *The Great Gate of Kyiv* under Bright, trumpet attacks went from **49
to 355**, matching the section score. Cello attacks went from **594 to
180**, compared with 179 in the section score. The player writer preserved
all 2,486 piano attacks and releases, allowing octave shifts as before.
The exported player parts averaged 3.24 semitones from their preferred
register centers, compared with 2.77 for the original players and 4.99
in section mode. The 95th-percentile interval between nearby attacks in
a player lane rose from five to seven semitones.

Standard planner output matched exactly in every case. The two player
writers matched the same number of source piano intervals in each case
and reported the same capacity omissions in every case. The panel had
1,080 omissions across the dense piano cases and zero in block chords.
All player lanes passed instrument range and non-overlap checks. Thin
still intentionally reduces dense attacks. These measures quantify
MIDI distribution. Perceived balance depends on the instrument patches,
articulation and mix.

The score CSV reproduced byte for byte from the committed benchmark
scripts. All 21 committed Python benchmark tests and seven macOS Release
suites passed. GitHub Actions passed the four platform build and installer
checks. [Build and packaging results](https://github.com/ThePaulin/Khord/actions/runs/51404879877)

## Reproduce

Use the archive from the [pilot](../PILOT.md#reproduction) and Python with
Mido. The archive SHA-256 is
`79e70d651f179e7cc674db6b9113b17d290da3eb93a0e43f3dcecf74dbda3d75`.

```sh
d=build/player-balance
mkdir -p "$d"
git show b3428a3:Source/engine/MoodPlanner.cpp > "$d/baseline.cpp"
for variant in baseline candidate; do
    planner=Source/engine/MoodPlanner.cpp
    if [ "$variant" = baseline ]; then planner="$d/baseline.cpp"; fi
    c++ -O2 -std=c++17 -ffp-contract=off -ISource -ISource/engine \
        docs/benchmark/native_mood.cpp "$planner" \
        Source/engine/Orchestration.cpp Source/engine/SectionWriting.cpp -o "$d/$variant"
done
python3 -B docs/benchmark/player_balance.py /tmp/khord-lop.zip \
    "$d/baseline" "$d/candidate" "$d/scores.csv"
```
