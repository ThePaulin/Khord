# Planner prompt fit

The primary offline benchmark asks which mood best describes an output.
It uses the nearest group of unrelated reference arrangements. Exact
agreement with an original score is retained as a historical diagnostic.

## Results

The [case scores](planner-results/mood.csv) cover 24 MIDI sources, each
used as a full reduction and as inferred chords under every prompt.
Each source, mode and prompt receives equal weight. The 12 validation
sources were reserved for this evaluation. Both sets use the same
reference groups. The 192 validation cases share musical material and
are not 192 independent works.

| Set | Correct prompt | Recognition | Mean feature overlap |
|---|---:|---:|---:|
| Development | 183/192 | 95.3% | 64.0% |
| Validation, full piano | 63/96 | 65.6% | 67.4% |
| Validation, chords | 96/96 | 100.0% | 58.2% |
| Validation, combined | 159/192 | 82.8% | 62.8% |
| All cases | 342/384 | 89.1% | 63.4% |

The 70% overall recognition target is met on this panel. The overlap
score measures absolute similarity and is lower. A deterministic planner
ignoring the prompt can get at most one of eight right per input (12.5%).
Rereading the exports with only GM programs, merging both violin desks,
bassoon with contrabassoon and both clarinets, gave 150/192 (78.1%)
on validation and 319/384 (83.1%) overall.

| Validation prompt | Correct out of 24 |
|---|---:|
| Processional brass | 24 |
| Pastoral winds | 24 |
| Chamber | 15 |
| Thin | 24 |
| Dark | 17 |
| Airy | 18 |
| Bright | 15 |
| Full | 22 |

## Airy calibration

Airy gives the flute more lead notes and raises its eligible notes by an
octave. The octave placement stays within the instrument range and preserves
the source pitch class. The flute share and register settings were selected
on the 12 development sources before evaluating the 12 validation sources.
Airy recognition improved from 14/24 to 23/24 on development and from
9/24 to 18/24 on validation. Overall validation rose from 150/192 to
159/192. Mean validation overlap remained 62.8%. The two metrics capture
different properties of the output, and listening preference remains untested.
All 384 native arrangements matched the offline events. The 21 Python
benchmark tests and seven macOS Release suites passed. GitHub Actions
built the macOS, Windows and both Linux candidates. The Windows job
installed Setup in an isolated directory and verified the installed files.
[Installer candidates](https://github.com/ThePaulin/Khord/actions/runs/50695076395)

## Preserving attacks when a desk fills

The writer reports when a desk cannot play a candidate because it is at
capacity or the attack would duplicate a pitch already sounding there.
The planner then tries the next eligible desk in the selected palette.
Only placed notes count toward the instrument shares.

| Full piano inputs | Previous coverage | With desk fallback |
| --- | ---: | ---: |
| Development (96 cases) | 94.43% | 96.43% |
| Validation (96 cases) | 99.26% | 99.56% |
| Transfer (112 cases) | 94.06% | 96.74% |

Coverage matches each original attack at the same tick and pitch class,
regardless of octave, counting each output attack at most once. Coverage
improved in 173 of 304 full piano cases and held steady in the rest.
Block-chord coverage stayed at 100%. Development and validation mood
recognition matched the prior results. Transfer went from 209/224 to
208/224. The panels measure preservation of attacks and prompt fit.

The [coverage checker](check_mood_coverage.py) takes binaries built from
native_mood.cpp before and after desk fallback. The prior version is on
the planner branch at commit `b08ffdc`. The native and offline writers
matched across all 384 prompt cases after the fallback change. A MIDI
round-trip check covered 2,208 desk tracks and verified instrument ranges,
simultaneous player counts and paired note-ons and note-offs.

In a local 20,000-note synthetic piano stress case, median native
process time including CSV I/O rose from 114 ms to 118 ms for Full.
The output grew from 13,287 to 20,658 attacks, including doublings.
The Orchestration suite also checks a smaller staggered chord fixture
that previously dropped an attack in Processional brass.
GitHub Actions passed Release tests and package checks on Windows,
macOS and both Linux architectures for commit `c3754ad`.
[Windows setup](https://github.com/ThePaulin/Khord/actions/runs/50697745362/artifacts/17395351782) ·
[All installer candidates](https://github.com/ThePaulin/Khord/actions/runs/50697745362)

```sh
python3 -B docs/benchmark/check_mood_coverage.py /tmp/khord-lop.zip \
  previous/native-mood candidate/native-mood
```

## What counts as a match

Each [reference annotation](mood-references.csv) assigns an existing
Khord mood to a score by reading its instrumentation, register and
texture. These are Codex annotations made before scoring the generated
arrangements. LOP supplies no original mood prompts. The arrangements
are independently authored, but the annotations have no independent
human review. Three scores per mood form an equal-weight mean profile.
Leaving each reference out of its own group identified 16/24 reference
labels, including zero of the three Dark examples. Treat the panel as
provisional. The other six Khord moods lack curated groups here.

The planner receives notes and a mood key. The benchmark records the
corresponding text from Source/engine/Orchestration.h. The evaluator
receives note events without the requested label and computes histogram
intersection against every group. The unique highest weighted overlap
must name the requested prompt. Ties count as misses. No time alignment,
source identity, title or text is used in the distance calculation.

| Distribution | Weight | Validation overlap |
|---|---:|---:|
| Section attacks | 25% | 67.8% |
| Instrument family attacks | 15% | 86.4% |
| Register in six-semitone bins | 20% | 75.1% |
| Adjacent intervals in three-semitone bins | 15% | 55.2% |
| Lowest to highest pitch in six-semitone bins | 10% | 46.7% |
| Simultaneous attack count | 10% | 26.1% |
| Unison or octave doubling | 5% | 46.2% |

Voicing measurements use attacks grouped to the nearest sixteenth
because the LOP reader provides onset data. They omit held notes,
articulation, timbral differences between patches and the detailed
sequence of solos and handoffs. No listener preference is implied.
Density remains a priority for further work.

## Use in Khord

Choose a mood under **Planner · Piano MIDI** or **Planner · Block chords**
in Orchestration. The eight benchmark palettes are available in both
groups. Khord embeds the trained counts and uses its native desk writer.
Generation runs on a background worker. MIDI import, editing, MIDI
preview and export use the existing Orchestration page.

The native event comparison matched the offline planner on all 384 cases
at the model timebase of 384 ticks per quarter. Khord rounds other
timebases to 384 for generation and converts the resulting events back
to the source timebase for preview and export.

## Generate and reproduce

The offline count planner uses a separate [30-movement fit](planner-results/mood-training.csv)
on Liszt reductions of Beethoven symphonies excluding the Third, which
appears in the Dark references. None of the input MIDI files or reference
scores train this fit. Some sources were used in earlier separate model
experiments. The local mood.json SHA-256 is
`77460fe8059289e52964d53fcd4853d193c2f5a12230d148648d18bf48c60f38`.
The post-training palette uses section weights, register targets and
learned note probabilities. The C++ writer applies playing constraints.
No reference tables are needed at generation. Existing plug-in behavior
and unprompted offline modes are unchanged.

Use Python with mido, the pinned [LOP archive](PILOT.md#reproduction)
and the anchors and realize binaries from [the planner build](PLANNER.md#reproduce).

```sh
d=build/planner
python3 -B docs/benchmark/train_mood.py /tmp/khord-lop.zip "$d"
python3 -B docs/benchmark/planner.py piano.mid result.mid --mood pastoral
python3 -B docs/benchmark/planner.py blocks.mid strings.mid --mode chords --mood chamber
python3 -B docs/benchmark/mood_eval.py /tmp/khord-lop.zip "$d"
python3 -B docs/benchmark/verify_mood.py /tmp/khord-lop.zip "$d"
```

The eight keys are processional, pastoral, chamber, thin, dark, airy,
bright and full. Use --mood on its own without --hybrid, --sequence or
--light. The evaluation uses default doubling and no counter line.
Keep all exported MIDI and model weights local.

Regenerate the embedded counts and palettes after fitting the model.

```sh
python3 -B docs/benchmark/export_mood.py build/planner/mood.json Source/engine/MoodModel.inc
```

## Additional orchestration training

The [diversity trial](mood_diversity.py) refits with 26 additional LOP pairs.
They cover ballet, chamber arrangements, Baroque pieces and orchestral
transcriptions. Eleven files are excerpts from one ballet, *Swan Lake*.
The two mixtures add either one or eight votes for each additional training
observation. The candidate fits exclude the benchmark sources and reference
scores. No parsed piano or orchestral event sequences matched exactly across
the training and evaluation sets. Some composers recur across those sets.

With the release palettes, the original fit scored 150/192 on validation and
202/224 on the 14-source transfer panel. The two mixtures scored 149/192 and
148/192 on validation and 200/224 each on transfer. The transfer panel
contains works from the existing LOP archive, some previously used in other
planner experiments. It measures repertoire transfer for this comparison.

With the updated Airy palette before desk fallback, validation rose from 159/192 to 160/192
for both mixtures. Transfer moved from 209/224 to 210/224 for the
one-vote mixture and stayed at 209/224 for the eight-vote mixture.
The embedded model uses the Beethoven fit because the benefit from
additional votes varied with the palette and amounted to one case per panel.

After adding desk fallback, the one-vote fit scored 182/192 on
development, 160/192 on validation and 210/224 on transfer. The
Beethoven fit scored 183/192, 159/192 and 208/224 on the same panels.
These small differences do not establish a broad gain from the mixture.

Run both mixtures against the current palette with the local LOP archive.

```sh
python3 -B docs/benchmark/mood_diversity.py /tmp/khord-lop.zip build/planner build/mood-diversity
```

## Jazz combo trial

The [JazzSAMBA trial](mood_jazz.py) uses ground-truth piano MIDI from the
preferred asynchronous takes and automatic note transcriptions of double
bass, trumpet and saxophone. The dataset's song splits give 39 training,
five validation and five test songs with the requisite tracks.
One training song lacks the transcribed stems. Both fits can choose the same
four desks in the offline trial, including prototype alto and tenor sax.
The score requires a matching instrument, pitch and sixteenth-note bin.
[JazzSAMBA dataset and license](https://zenodo.org/records/22943963)

| Input | Validation, Beethoven → jazz fit | Test, Beethoven → jazz fit |
| --- | ---: | ---: |
| Recorded piano | 2.06% → 2.13% | 1.84% → 1.89% |
| Reduction made from the target stems | 67.74% → 69.47% | 65.72% → 67.21% |

The stem reduction supplies the target's pitches and timing, so the
higher scores mainly measure instrument assignment. The recorded piano
plays independently of the other players. Its much lower scores expose
the limitations of learning and scoring shared attacks from combo stems.
The recorded-piano gain was too small to adopt. This trial covers combos
with one trumpet and one saxophone per song.

Use the catalog, asynchronous MIDI overlays, and the original asynchronous
archive or a ZIP containing its `preferred/piano.mid` entries and
`async/splits/*.txt` members.

```sh
python3 -B docs/benchmark/mood_jazz.py JazzSAMBA-catalog.zip JazzSAMBA-async.zip \
  JazzSAMBA-async-derived.zip build/planner/mood.json jazz-scores.csv
```

## Big-band trial

The [RWC trial](mood_big_band.py) fit two big-band charts from RWC Jazz
and tested three distinct charts from RWC Music Genre. The charts share
the same credited band, so this tests transfer to different songs by the
same ensemble. Both fits choose from the same prototype desks, which
include alto, tenor and baritone saxophone. The scorer covers the named
brass, reeds, flute and bass parts and uses the same sixteenth-note match
as the combo trial. The bass uses the existing double-bass register.
[RWC Jazz](https://staff.aist.go.jp/m.goto/RWC-MDB/rwc-mdb-j.html) ·
[RWC Music Genre](https://staff.aist.go.jp/m.goto/RWC-MDB/rwc-mdb-g.html)

| Input | Beethoven fit | Big-band fit |
| --- | ---: | ---: |
| Piano part in the MIDI chart | 8.36% | 11.19% |
| Reduction made from the target parts | 31.82% | 45.50% |

The piano result supports further testing on charts from other bands.
The gain is concentrated in one of three test pieces. This was a local
research trial using the noncommercial RWC archive. No RWC files or
fitted counts are bundled.
[RWC MIDI archive and license](https://github.com/rwc-music/rwc-annotations-archive)

Put RM-J038, RM-J039 and RM-G028 through RM-G030 in a local directory.

```sh
python3 -B docs/benchmark/mood_big_band.py local-rwc-midi build/planner/mood.json
```

The octet panel tests the same fit on five YOU Band charts with saxophone
sections and no brass. Piano-part F1 rose from 2.47% to 7.88%, with
improvements on all five charts. F1 on reductions made from the target
parts rose from 24.99% to 46.97%. This is transfer to a different saxophone
ensemble using the same RWC archive. It leaves independent full big-band
charts and absolute musical quality unverified.

Allowing a one- or two-sixteenth timing tolerance or octave-equivalent
training matches reduced piano F1 on the octet panel. The original
same-bin and same-pitch fit scored 7.88% and the variants scored
6.52% to 7.66%. The wider labels offered no consistent benefit.

```sh
# Also use RM-J026 through RM-J030 from the RWC MIDI archive.
python3 -B docs/benchmark/mood_big_band.py local-rwc-midi build/planner/mood.json --octet
python3 -B docs/benchmark/mood_big_band.py local-rwc-midi build/planner/mood.json --octet \
  --timing-tolerance 2 --octave-matches
```

## Silent-film accompaniment trial

The [photoplay trial](mood_photoplay.py) pairs the piano-conductor notation
with selected orchestral parts in two public-domain scores. The excerpts
cover six bars of Jacques Renée's *Misterioso* and the pickup and first
three bars of Joseph Engleman's *A Tall Story*. Parts were manually read
from the scans and transposed to sounding pitch. Velocities are fixed
within each excerpt. Scoring is limited to the transcribed desks and the
first attacks of tied notes. Source scans are from the Library of Congress,
Music Division.
[*Misterioso*](https://www.loc.gov/item/2020563830/) ·
[*A Tall Story*](https://tile.loc.gov/storage-services/public/music/mussilentfilms-2020563252/mussilentfilms-2020563252.pdf)

Adding one cue to the Beethoven fit did not change exact attack F1 on the
other cue in either direction. The scores were 5.63% for *Misterioso*
and 19.15% for *A Tall Story*. These excerpts test the ingestion and fit
path. A larger set of complete paired cues is needed to estimate the benefit
of film-score training.

```sh
python3 -B docs/benchmark/mood_photoplay.py build/planner/mood.json
```
