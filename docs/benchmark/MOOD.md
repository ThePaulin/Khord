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
| Development | 174/192 | 90.6% | 64.1% |
| Validation, full piano | 59/96 | 61.5% | 67.5% |
| Validation, chords | 91/96 | 94.8% | 58.0% |
| Validation, combined | 150/192 | 78.1% | 62.8% |
| All cases | 324/384 | 84.4% | 63.5% |

The 70% overall recognition target is met on this panel. The overlap
score measures absolute similarity and is lower. A deterministic planner
ignoring the prompt can get at most one of eight right per input (12.5%).
Rereading the exports with only GM programs, merging both violin desks,
bassoon with contrabassoon and both clarinets, gave 145/192 (75.5%)
on validation and 313/384 (81.5%) overall.

| Validation prompt | Correct out of 24 |
|---|---:|
| Processional brass | 24 |
| Pastoral winds | 24 |
| Chamber | 15 |
| Thin | 24 |
| Dark | 17 |
| Airy | 9 |
| Bright | 15 |
| Full | 22 |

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
| Register in six-semitone bins | 20% | 75.3% |
| Adjacent intervals in three-semitone bins | 15% | 55.3% |
| Lowest to highest pitch in six-semitone bins | 10% | 45.8% |
| Simultaneous attack count | 10% | 26.3% |
| Unison or octave doubling | 5% | 46.3% |

Voicing measurements use attacks grouped to the nearest sixteenth
because the LOP reader provides onset data. They omit held notes,
articulation, timbral differences between patches and the detailed
sequence of solos and handoffs. No listener preference is implied.
Density and Airy are priorities for further work.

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
