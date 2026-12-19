# Does paired training improve orchestral dialogue?

The planner matched more of the reference section changes in both complete
held-out works under both input conditions. Chord-only results were weak for
both systems. Blind listening was skipped by request. The results measure
agreement with the reference scores. They cannot establish listener preference.

Before expanding the corpus, rotate the held-out works within these nine
symphonies and compare against the same planner trained on shuffled pairings.
This would test whether the gains depend on correct piano–orchestra alignment.

## MIDI results

Percentages average two works equally. Within each work, sum the counts over
all files before computing ratios. Changes are measured within files. The
last two movements of No. 5 share a file and play continuously.

|Input|System|Precision|Recall|Exact F1|Tolerant F1|Change F1|
|---|---|---:|---:|---:|---:|---:|
|Full|Adaptive|8.49|10.77|9.42|21.21|23.60|
|Full|Planner|13.47|13.47|13.38|28.49|27.56|
|Chords|Adaptive|3.43|1.56|2.14|4.71|2.89|
|Chords|Planner|4.14|1.84|2.54|5.96|4.94|

|Symphony|Input|Adaptive change F1|Planner change F1|
|---|---|---:|---:|
|1|Full|28.77|33.99|
|5|Full|18.42|21.13|
|1|Chords|3.34|5.18|
|5|Chords|2.45|4.71|

[Counts and scores](pilot-results/scores.csv) use the Ravel scripts' one-to-one
pitch and section attack matching, exact or within 48 of 384 ticks per quarter.
Change F1 compares entries and exits of attacking sections across adjacent
nonempty quarters. Doublings count. A convincing answer to a phrase can
score poorly if another section plays it.

## Design and limitations

The [LOP paired database](https://qsdfo.github.io/LOP/database) was the
assumed source. Use only its Liszt Classical Archives subset, with complete
Beethoven symphonies identifiable by number. The [split](pilot-results/split.csv)
assigns all 34 file pairs before fitting. Nos. 1 and 5 were chosen for complete
movement coverage and broadly similar piano and orchestra lengths. The other
seven supply 27 training pairs. No other editions, excerpts, Ravel material,
pretrained weights or validation search entered this experiment. One composer
and two test works give limited evidence of generalization.

The planner learns 1,474 conditional count tables from scratch. Targets are
sections attacking the same sounding pitch in the aligned sixteenth bin.
The model combines register and role, local texture and contour, and the
previous section for that role. It uses the alphabetically first matching
section as training history when doubled and its own top prediction at test.
It retains up to two sections per note within instrument ranges and uses a
range fallback for unseen cases. It preserves input timing and dynamics
except for trimming or merging overlapping repeats. Unsupported labels
including timpani stay in the scoring denominator. Adaptive uses the frozen
0.3.6 adapter with doubling on and countermelody off.

Both systems get identical events at 384 PPQ. Chords are an inferred proxy
for chord history. Each sounding quarter becomes the duration-weighted
best major, minor, diminished or augmented triad in fixed root position
at velocity 80. Sparse beats can imply ambiguous chords. Full inputs keep
the Liszt notes. No orchestral information enters test generation.

Global sequence alignment matches pitch-class sets in occupied sixteenth
bins. The most frequent matched offset per four quarters shifts generated
attacks for scoring only. Empty windows borrow the nearest offset. All
events remain in the denominators, but offset jumps can reorder or collapse
beats at repeats. Anchor counts in the split measure coverage, not accuracy.
With just the [initial offset](pilot-results/fixed.csv), the planner still
leads in change F1 in all four cases. No. 5 full falls to 8.64% for Adaptive
and 10.01% for the planner. No. 1 has staggered reference attacks. Only
Violin I coincided exactly with the aligned chord grid and neither system
matched the section and pitch there. Both have zero exact chord F1 on No. 1.
These values depend on the editions and are unsuitable for direct comparison
with Ravel scores. A baseline comparison alone cannot isolate the effect of
pairing from model architecture.

## Reproduction

Use Python 3.13 with mido 1.3.3, Clang and the repository root.
Keep source data and generated music local.

```sh
curl -fsSL https://qsdfo.github.io/LOP/database/LOP_database_06_09_17.zip -o /tmp/khord-lop.zip
c++ -O3 -std=c++17 docs/benchmark/anchors.cpp -o /tmp/khord-anchors
c++ -O2 -std=c++17 -ISource docs/benchmark/arrange.cpp \
  Source/engine/Orchestration.cpp Source/engine/SectionWriting.cpp -o /tmp/khord-pilot-adaptive
python3 -B docs/benchmark/pilot.py /tmp/khord-lop.zip /tmp/khord-pilot-adaptive /tmp/khord-anchors build/fresh-pilot
python3 -B docs/benchmark/test_pilot.py
```

Two runs produced identical model.json, split.csv and scores.csv and the
same set of 28 distinct MIDI hashes. Each export was reopened to check
program, pitch, start, release and velocity. Five pilot tests and five
existing local engine test binaries passed. The ballot test uses temporary
synthetic votes only.
