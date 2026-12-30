# Offline orchestration planner

Use [prompt fit](MOOD.md) as the primary evaluation. The offline
`--mood` option uses its own checkpoint. The exact-score comparisons
below document earlier experiments and remain diagnostic only.

The local checkpoint is `build/planner/model.json` (SHA-256
`30676d044c726628685422d6fe43ea5628441dc910d49f777c75710e36182b8d`).
Keep weights and music local pending redistribution review. Build outputs
are ignored by Git. The CLI uses Python 3.13, mido 1.3.3 and the compiled
desk writer. From the repository root, with a fresh output path, run

```sh
python3 -B docs/benchmark/planner.py piano.mid score.mid
python3 -B docs/benchmark/planner.py blocks.mid chamber.mid --mode chords --light --counter
```

Use pitched type 0/1 MIDI with up to 20,000 notes. Chords mode expects
supplied block chords. Use --no-doubling to suppress layers. The light
setting biases winds and uses chamber spacing. Default spacing is expansive.
Mood preferences are explicit rules because LOP supplies no mood targets.

## Tracking sections along piano lines

This offline experiment treats each piano note as an attack and a release.
At an onset, it matches new notes to recently released lines by pitch
distance and elapsed rest. Held notes keep their lines, so a staggered
upper entry can follow the melody while a bass pedal or inner voice is
still sounding. The role of each inferred line comes from how long it
sounds highest, lowest or between other lines. A line without concurrent
notes defaults to melody.

The count model uses the same 30 Beethoven and Liszt training pairs as
the mood fit. Four variants use the same alignment and playable desk
ranges. The attack model starts with register, onset rank and articulation.
The tracked model adds the inferred role and preceding pitch movement.
The line model scores desk transitions from the previous predicted section
and learns a separate probability that a handoff occurs. The phrase model
also uses position within the inferred phrase, its activity and its
contour. A beat of rest or an eight-beat window ends a phrase.

The first panel holds out each complete symphony in turn. A model trained
on all 30 pairs then runs on the 16 existing other-composer excerpts and
the eight IMSLP transfer excerpts. Section accuracy uses exact-pitch
aligned notes with a supported desk, and accepts any of their reference
desk labels. Handoff scores use consecutive attacks on the same inferred
line with distinct, increasing aligned times and one reference desk per
attack. Handoff F1 measures whether the chosen section changes at the
right attack. Handoff average precision measures the separate probability
of a change, averaged over excerpts with at least one labeled change.

Run the evaluation and load its fitted tables from the offline MIDI CLI.
The native planner does not use these tables.

```sh
d=build/planner-lines
python3 -B docs/benchmark/line_eval.py /tmp/khord-lop.zip build/planner "$d"
python3 -B docs/benchmark/planner.py piano.mid lines.mid --line-model "$d/line-model.json"
```

`assignments.csv` records section accuracy and handoffs by role and excerpt.
`arrangements.csv` records note coverage and exact section agreement after
the existing desk writer applies range and player limits.

| Panel | Scoring | Section accuracy | Handoff F1 | Handoff average precision |
| --- | --- | ---: | ---: | ---: |
| Held-out symphonies | Attack | 52.46% | 34.51% | — |
| | Tracked | 51.91% | 33.59% | — |
| | Line | 50.56% | 22.61% | 34.68% |
| | Phrase | 50.02% | 20.46% | 35.61% |
| Other composers | Attack | 48.50% | 32.10% | — |
| | Tracked | 48.76% | 31.36% | — |
| | Line | 51.35% | 22.54% | 34.65% |
| | Phrase | 50.59% | 21.22% | 38.62% |
| IMSLP transfer | Attack | 44.42% | 8.18% | — |
| | Tracked | 44.57% | 8.52% | — |
| | Line | 47.50% | 10.25% | 12.57% |
| | Phrase | 47.59% | 8.18% | 12.68% |

Phrase context improved the ranking of likely handoffs on all three
panels. It lowered handoff F1 from the selected desk sequence on each
panel. On the symphony folds, the attack control predicted 15,671
changes and the phrase model predicted 5,202 across 71,925 comparable
links with 8,559 reference changes. Section accuracy rose with phrase
context only on the IMSLP panel. The 216 renders preserved every input
attack and passed desk-range, polyphony and overlap checks. Exact
rendered agreement is reported per excerpt. The reference files label
orchestral attacks, so the inferred piano-line identities have fixture
coverage and no manual annotations in this corpus.

## Evidence

Before expanding the [pilot](PILOT.md), each Beethoven symphony was held
out once. [Nine-fold results](planner-results/rotation.csv) average works
equally. The wrong-work control rotates training symphonies by four,
wrapping movement indices for shorter works. This also changes label
coverage. Adaptive restarts at an attack boundary for inputs over 20,000 notes.

|Pilot system|Full exact F1|Full change F1|Chord exact F1|Chord change F1|
|---|---:|---:|---:|---:|
|Adaptive|12.08%|18.46%|2.40%|2.48%|
|Wrong work|14.25%|19.95%|2.51%|2.20%|
|Paired|16.30%|21.93%|3.17%|4.65%|

The [final split](planner-results/manifest.csv) uses the same pinned LOP
archive. It includes all 34 Liszt pairs, 15 Bouliane pairs and 22 Swan
Lake pairs plus 13 other hand-picked pairs, totaling 442,074 piano notes
and 908,603 orchestral attacks. One more candidate fell below threshold.
Ten further candidates had unreleased notes. The minimum supported
aligned pitch match rate was set at 15%. Only training pairs enter the
12,481 count tables. Both chord spacings train on the pilot's inferred
triads. Reference alignment supplies labels during fitting and offsets
during scoring only.

The model tracks the leading section per voice role across eight-quarter
windows or rests of a quarter or longer. It combines transitions, texture,
register, contour and local history. Aligned section counts guide doubling
density and chord octave placement. Full reductions retain the source
rhythm and pitches subject to section ranges, repeat handling and capacity.
The offline C++ adapter reuses Khord's chord voice leading, desk writer
and optional counter line. It compiles SectionWriting.cpp directly to
access the private writer without changing the plug-in.

[Final scores](planner-results/scores.csv) average 16 files equally.
Brahms, Haydn, Mozart, Dvořák and Grieg are held out across both input
conditions. Thirteen excerpts come from Bouliane and three longer pairs
from hand_picked_Spotify. Related excerpts and editions stay on the
test side and are correlated. These are different tests from the rotation.

|System|Full exact F1|Full change F1|Chord exact F1|Chord change F1|
|---|---:|---:|---:|---:|
|Adaptive|14.31%|24.43%|1.29%|2.60%|
|[Original](planner-results/original.csv)|21.65%|34.18%|4.40%|4.41%|
|[Register refit](planner-results/register.csv)|23.24%|34.16%|4.73%|4.50%|
|Register refit with rhythm|23.40%|34.70%|4.89%|4.50%|
|Expanded|23.26%|35.92%|5.42%|4.19%|
|Expanded with rhythm|23.48%|36.38%|5.47%|4.17%|

Expanding the training set alone yielded 4.95% chord exact F1. A 1.5×
string preference for default chord input further improved exact F1 but
reduced chord change F1. An alternative using exact tick labels and
absolute chord pitches scored 21.40% full and 3.71% chords and was rejected.

On eight additional IMSLP pairs, [expanded](planner-results/transfer.csv)
overall exact F1 was 4.20% default and 5.24% with rhythm, compared to
4.17% and 5.18% for the [register refit](planner-results/register-transfer.csv).
These include brass and small string arrangements. Chord exact F1 fell
from 1.54% to 1.44% on this set. The gains do not generalize consistently.

Use `--rhythm` to move attacks within 24 ticks of a sixteenth to that
grid at 384 PPQ, keeping releases fixed. In chords mode it also repeats
violin notes lasting at least a quarter after an eighth at reduced velocity.
Repeating in full mode reduced full exact F1 to 22.19% and was dropped.
Overall exact F1 rose from 13.02% to 14.34% by default and 14.48% with
this option. The refit reproduced identical weights and split across runs.
All 11 benchmark tests passed and 96 MIDI files were generated.

The refit adds MIDI pitch, pitch conditioned on attack size and duration
class, and pitch conditioned on quarter-beat position. It raises the
default doubling threshold from 0.65 to 0.84 before the density adjustment.
The 16 files were used to compare rhythms and doubling thresholds, so these results
are development estimates. A fresh composer split is needed to assess
generalization. No reference events enter generation.

## Limits of exact agreement

Overall exact F1 averages both modes and all 16 files equally. A match
requires the same aligned tick, MIDI pitch and section. With both rhythm and the
counter line disabled, the writer can only emit attacks at piano or
voiced chord onsets. If H of R reference events fall on those aligned
ticks, even emitting just those H events perfectly gives at most
2H/(R+H). This ignores pitch, range and desk capacity constraints.
The mean upper bounds are 71.21% full, 53.69% chords and 62.45% overall.
Additional training pairs alone cannot reach 70% under these constraints.

## Original run

The longest observed planner generation took 0.21 seconds for full input
and 0.46 seconds for chords, including subprocess calls after model load.
Two fits produced byte-identical weights, manifests and 64 MIDI exports.
All scores excluding elapsed time matched. Eight Python tests and five
local engine test binaries passed.

Chord agreement remains low. Section tags, edition alignment and inferred
harmony are imperfect. The training set is Beethoven-heavy. Composer
holdout does not guarantee independence of arrangers or MIDI editors.
No listener preference has been established. Blind listening, distribution
clearance, plug-in integration and playback load testing remain open.

## Reproduce

Use the [pilot archive download](PILOT.md#reproduction) and run

```sh
d=build/planner
mkdir -p "$d"
c++ -O3 -std=c++17 docs/benchmark/anchors.cpp -o "$d/anchors"
c++ -O2 -std=c++17 -ISource docs/benchmark/arrange.cpp Source/engine/Orchestration.cpp Source/engine/SectionWriting.cpp -o "$d/adaptive"
c++ -O2 -std=c++17 -ISource docs/benchmark/realize.cpp Source/engine/Orchestration.cpp -o "$d/realize"
python3 -B docs/benchmark/rotate.py /tmp/khord-lop.zip "$d/adaptive" "$d/anchors" "$d/rotation.csv"
python3 -B docs/benchmark/train.py /tmp/khord-lop.zip "$d"
python3 -B docs/benchmark/transfer.py /tmp/khord-lop.zip "$d"
python3 -B docs/benchmark/onset_bound.py /tmp/khord-lop.zip "$d"
python3 -B -m unittest discover -s docs/benchmark -p 'test_*.py'
```

## Optional temporal model

Use `--hybrid` with the default musical settings. Full reductions blend the expanded planner with the temporal network and learned octave layers. Chords blend the temporal network with a beat model.
`--sequence` runs the network alone for either input. Both options are
experimental. The plug-in and existing CLI defaults are unchanged.

The CPU fit used PyTorch 2.16.0 and NumPy 2.5.5. Four residual convolutions
read up to 15 notes on each side. Training uses 4,804 nonoverlapping
128-note windows from the training manifest, dropping incomplete tails.
The chord outputs represent 14 desks at five octave placements on the
attack and half a quarter later. Full inputs predict desks at the original
pitch and onset. Labels use the same sixteenth-note bins as the count model.
The decoder caps candidates per note at three for chords and two for full.
The checkpoint is local at `build/planner/sequence.pt`, SHA-256
`b6ea76050a12654d5a676bf018195a123bf8062859f82b3da530fccaeb406ad9`.

[Sequence results](planner-results/sequence.csv) cover 48 exports.
The first hybrid averages combine the full rhythm rows above and sequence chord
rows with equal weight. Both sets informed model selection.

|System|16 full|16 chords|16 overall|8 IMSLP overall|
|---|---:|---:|---:|---:|
|Sequence exact F1|21.26%|5.81%|13.53%|3.45%|
|First hybrid exact F1|23.48%|5.81%|14.64%|5.47%|
|[Chord blend](planner-results/chord-blend.csv)|23.48%|7.35%|15.41%|5.76%|
|[Full and chord blend](planner-results/hybrid-before-timing.csv)|24.06%|7.35%|15.70%|5.76%|
|[With learned timing](planner-results/hybrid-before-intervals.csv)|24.45%|7.35%|15.90%|5.76%|
|[With interval proposals](planner-results/hybrid-before-direct.csv)|24.45%|7.52%|15.99%|5.79%|
|[With direct predictions](planner-results/hybrid-before-preserve.csv)|24.45%|7.87%|16.16%|5.69%|
|[Preserved expressive timing](planner-results/hybrid-before-brass.csv)|25.59%|7.87%|16.73%|5.69%|
|[Brass specialist](planner-results/hybrid-five.csv)|25.59%|7.87%|16.73%|7.32%|

Full mode combines 85% count scores and 15% temporal scores, retaining a
second desk at 75% of the leading score. This yielded 23.88% full F1.
The octave model estimates missing doubling frequencies by role, register,
attack size and note length. A threshold of 0.24 raised full F1 to 24.06%.
The additional set showed no overall improvement at two decimal places.
The local octaves.json SHA-256 is
`7782cc360426b3b0d046378255f99187819317b0400821322f2e323da5b6dc36`.

The first hybrid had an optimistic exact F1 bound of 62.51% under
its onset and pitch class constraints. The [beat model](planner-results/beat.csv)
learns exact aligned attacks on four subdivisions per quarter from chord
pitch classes, their neighbors, repetition and beat parity. This permits
additional pitches and rhythms. The hybrid pools predictions across each
block, weighting sequence predictions by 0.8 and the top 24 beat
predictions by 0.2. It requests up to ten attacks per block with a 0.075
cutoff after three. This can produce dense writing and omit chord tones.
Both evaluation sets informed the blend. The local beat.json SHA-256 is
`d22c267766c8b742d3b6115c2ebaafab5f22a70d7f92a4fd0f2004c5418696bd`.

All 13 existing tests and three optional checks passed. The updated hybrid
exported 48 benchmark files and CLI smoke examples.
The target remains unmet. The blend still limits chord attacks to a sixteenth grid relative to each block.

After the count fit, with the optional packages available, run

```sh
python3 -B docs/benchmark/sequence_model.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/sequence_checks.py
python3 -B docs/benchmark/sequence_eval.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/octaves.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/beat_model.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/beat_eval.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/intervals.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/brass.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/direct.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/timing.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/sequence_eval.py /tmp/khord-lop.zip build/planner --hybrid
python3 -B docs/benchmark/hybrid_bound.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/fresh_eval.py /tmp/khord-lop.zip build/planner
python3 -B docs/benchmark/planner.py blocks.mid hybrid.mid --mode chords --hybrid
```

## Timing and additional validation

The full hybrid learns exact timing residuals within aligned sixteenths.
Applying this everywhere reduced full F1 to 21.41%. The selected rule
uses the timing model only when at least three distinct tick offsets
modulo a sixteenth each account for 10% or more of source notes.
Only one main file benefited. The local timing.json SHA-256 is
`3a79fa3c623844ba5acfa409ebc3600034a995c303beea044f5e69fda81f63e4`.

Ten further IMSLP pairs were scored [before](planner-results/fresh-before-timing.csv)
and [after](planner-results/fresh-before-intervals.csv) enabling the same timing rule.
The initial comparison preceded inspection of these scores. Retesting
after inspection makes the second comparison exploratory. The hybrid
rose from 2.22% to 3.07% overall, versus 1.62% Adaptive and 3.76%
expanded. Three references had no supported section labels and remain
in the denominator. Several brass arrangements scored zero.
This limits confidence in generalization. The main 16, transfer eight
and further ten together averaged 9.74% before interval proposals over 68 hybrid cases.

The interval hybrid’s optimistic exact F1 bound is 61.92% on the main
set. For each aligned onset the diagnostic admits any playable section
and octave for every candidate pitch class, including the beat model's
24 highest ranked events and the accepted interval proposals. It ignores capacity, false positives and
duplicate matches. Even perfect ranking cannot exceed this bound
with these candidate restrictions.

## Relative attack model

The hybrid chord path now adds attacks predicted relative to the top
and bass notes of each block. Training counts tick offsets, semitone
intervals and desks up to the next onset or one quarter, whichever
comes first. A coarse register and duration table backs up a second
table conditioned on attack size and pitch span. Each voice proposes
up to 12 events with a minimum weighted frequency of 0.08. Duplicate
desk, tick and pitch triples are suppressed. The full-input experiment
reduced exact F1 and is excluded from inference.

The model can propose off-grid events but the selected cutoff did not
raise the main-set ceiling. With the [ten further pairs](planner-results/fresh-before-direct.csv)
included, overall exact F1 was 9.79% across 68 cases. The third split
regressed slightly from 3.0709% to 3.0693%. These are development results.
The local intervals.json SHA-256 is
`55f57e2327688511ea29dd92b2e2482b93cd05314be63a429bd8346dd8ab792e`.

## Direct predictions

The [direct model](planner-results/direct.csv) uses two hidden layers of
64 units to predict sections and within-cell timing for playable pitches
22 through 103. Training sampled background pitches alongside positive
labels and corrected the loss for sampling. Standalone scores were weaker.
The hybrid uses direct chord proposals above a 0.12 probability threshold.
Overall exact F1 reached 9.86% across 68 inputs. The [additional set](planner-results/fresh-before-preserve.csv)
improved, while the eight-work transfer set regressed. The [Qwen trials](QWEN.md)
also used this version as their baseline. The local direct.npz SHA-256 is
`c0b7f768f59ea94d656d14c32d27365f79ee72fc95cec2a7d3bdb5033a8ed854`.

Run `python3 -B docs/benchmark/verify_hybrid.py /tmp/khord-lop.zip build/planner`
after training for the optional tests, all three evaluations, the main
candidate bound and both CLI smoke exports.

## Preserving expressive timing

The current hybrid preserves full-input onsets when at least three
sixteenth-relative offsets each account for 10% of the attacks.
Other full inputs keep the prior snapping behavior. A seven-neighbor
policy trained on the 84 training pairs using aligned pitch agreement
(timing_policy.py) failed to select either of the two improved pieces
for preservation and is excluded from inference.

Only Bouliane 36 and IMSLP 9 improved, from 22.16% to 40.30% and
25.04% to 47.15% respectively. The other 66 exact F1 scores matched.
The [additional ten](planner-results/fresh-before-brass.csv) averaged 4.23%.
Overall exact F1 was 10.46% across all 68 cases. Both improved works
were inspected during development. The main-set optimistic bound rose
to 62.80%, including interval and direct proposals. All 16 tests passed.

## Full reduction brass specialist

The hybrid now uses 15 additional IMSLP pairs listed in brass.py.
None of the parsed solo or orchestral event sequences exactly matched
any of the 34 evaluation pairs. Composers and editors can overlap.
The local brass.json SHA-256 is
`c0b91159677ba4e5ea88043ef7f59eaa897f18963d0fb3dbf40bf3aa8f986a27`.

The initial five nearest training examples had to unanimously favor brass. The ratio
of unique attack times to notes must fall within the brass training
range. This safeguard was added after the first trial incorrectly
assigned IMSLP 75 to brass. The specialist learns trumpet and trombone
assignment, octave and tick offsets from register and attack position.

Across 68 inputs exact F1 rose from 10.46% to 10.85%. Only full
reductions 15, 87 and 60 in IMSLP changed. Their scores rose from zero
to 15.60%, 10.42% and 1.00%. The [ten additional pairs](planner-results/fresh-five.csv)
averaged 4.28%. These splits informed development and the result needs
independent validation. Fourteen standard and three optional tests passed.

The current fit chooses the number of unanimous neighbors from one
through six by leave-one-pair-out brass classification F1 within the
99 training examples. Ties favor larger neighborhoods. Two neighbors
recovered 12 of the 15 brass pairs with zero false positives, versus
four with five neighbors. The 84 general examples are treated as
negatives. The polyphony safeguard remains in place.

The [additional split](planner-results/fresh-before-offsets.csv) reached 4.79% and
the 68-case mean reached 11.00%. Only IMSLP 0 improved in exact F1,
from zero to 10.19%. IMSLP 3 reached 54.40% near F1 with zero exact
matches. Two neighbors also selected a vocal arrangement (IMSLP 61)
outside the supported instrument set. Inspecting these evaluation
cases influenced the experiment, so independent validation is needed.
Fifteen standard tests and three optional checks passed.

## Brass timing calibration

The brass model now pools same-pitch attack delays within 12 ticks
by velocity band, octave and grid position. The winning delay must
outscore zero by more than 0.06 summed votes. This margin was tuned
on development results. No extra evaluation files entered training.

The 68-case mean exact F1 rose from 11.00% to 11.09%.
[Additional cases](planner-results/fresh.csv) averaged 5.28%, up from
4.79%. [Transfer](planner-results/hybrid.csv) fell from 7.32% to 7.07%.
IMSLP 3 and 60 improved, while 0, 15 and 87 regressed. The main
16-file score and upper bound were unchanged. The small gain does
not demonstrate generalization. Sixteen standard tests and three
optional tests passed, including both CLI smoke exports in verification.

## Rejected chord ensemble experiment

The [34 chord comparisons](planner-results/chord-style.csv) tested
adding up to two brass layers per chord when four of five neighboring
training progressions came from the brass subset. The features include
progression length, repeated chords, shared pitch classes and rests.
The experiment used the same 99 training pairs. The classifier
mistook two string arrangements for brass. Three gains did not offset
the losses, reducing the 68-case exact F1 from 11.0884% to 11.0811%.
The deployed offline hybrid excludes these layers. To refit the
experimental tables, run

```sh
python3 -B docs/benchmark/chord_style.py /tmp/khord-lop.zip build/planner
```

For the ablation, append the events yielded by
`chord_style.layers(root, notes)` to the hybrid chord plan after direct
predictions and sort by onset before realization. A separate trial weighting
each training movement equally in the beat model reduced chord exact F1
from 7.87% to 7.80% on the main split and from 2.15% to 2.11% on transfer.
