# Offline Qwen3-0.6B challenger

The baseline is the existing hybrid in [PLANNER.md](PLANNER.md). The
challenger uses the same sorted note features and supervised desk and
offset labels as sequence_model.py. A fixed random linear projection
maps each note to a 1024-dimensional embedding. All 28 causal transformer
layers process 128-note windows with no text generation. A learned
140-logit head feeds the existing sequence decoder and bounded C++ writer.
The challenger runs independently of the hybrid's extra proposal models.
This comparison measures the two complete pipelines and cannot isolate
the effect of LoRA or of the backbone alone.

MLX uses the 4-bit mlx-community/Qwen3-0.6B-4bit checkpoint at
revision 73e3e38d981303bc594367cd910ea6eb48349da8. The 335,450,584-byte
weights exceed the nominal 300 MB floor for 600 million 4-bit values.
The seven local hybrid model files total 11,684,206 bytes. These are file
sizes and exclude runtimes. The adapter includes the input projection
and prediction head. No model files ship with Khord.

Seed 42 selects 1,600 of 4,971 training windows without replacement for
400 AdamW updates at 0.0005 with batch size four. Padding is masked.
Rank-8 LoRA with scale 2 targets query and value projections in the last
four layers. The head trains alongside the adapters. This is a single
partial-epoch development experiment. No checkpoint was selected on
evaluation scores.

## Reproduction on Apple silicon

Start with the existing planner build, dependencies, archive and hybrid
and fresh evaluation CSVs described in PLANNER.md. Run from the repo
root. Only dependency installation and weight acquisition need network
access. All data processing, training and inference run locally.

```sh
uv venv --python 3.12 build/qenv
uv pip install --python build/qenv/bin/python mlx==0.33.0 mlx-lm==0.32.2
build/qenv/bin/hf download mlx-community/Qwen3-0.6B-4bit config.json model.safetensors --revision 73e3e38d981303bc594367cd910ea6eb48349da8 --local-dir build/qbase
export PYTHONPATH=build/sequence-env:/tmp/khord-piano-tools:docs/benchmark
python3 -B docs/benchmark/qwen_eval.py /tmp/khord-lop.zip prepare
env -u PYTHONPATH build/qenv/bin/python docs/benchmark/qwen_lora.py
python3 -B docs/benchmark/qwen_eval.py /tmp/khord-lop.zip score
```

Pass `--reload` to qwen_lora.py to reuse build/qrun/adapter.safetensors.
The MIDI files, arrays and comparison.csv stay under build/qrun.

## Results

Mean per-input exact F1 across 34 pieces, each evaluated twice.
The rerun reproduced both baseline CSVs byte for byte. Their pooled
mean is 9.865% rounded to three decimals, superseding the 9.79%
estimate in the earlier relative attack notes.

| Input | Cases | Hybrid | Qwen LoRA | Qwen wins |
|---|---:|---:|---:|---:|
| Full | 34 | 15.228% | 9.117% | 2 |
| Chords | 34 | 4.501% | 2.022% | 3 |
| Combined | 68 | 9.865% | 5.569% | 5 |

Keep the hybrid. Qwen fell behind in both modes while requiring about
29 times the stored model bytes including the 1,337,792-byte adapter.
Peak MLX allocation during training and inference was 1,420,090,816
bytes. This does not measure inference-only memory or process RSS.
[Per-case results](planner-results/qwen.csv) include Qwen precision,
recall and near F1 alongside both exact scores. These scores measure
reference agreement. Listening quality remains untested.

All 13 benchmark tests and three temporal checks passed. All 68 Qwen
MIDI exports parsed with mido and contained positive-velocity attacks.
Reloading the adapter reproduced all 68 prediction arrays byte for byte.

## Two full epochs

The extended run matched every saved parameter at step 400 (maximum
absolute difference 0), then continued with the same optimizer state.
Each epoch used one seeded permutation of all 4,971 windows, including
a final batch of three. The final checkpoint at 2,486 updates was
evaluated on the same 68 cases. All MIDI exports parsed with positive
velocity attacks and all baseline scores matched the original CSV.

| Mean exact F1 | Hybrid | 400 updates | 2,486 updates |
|---|---:|---:|---:|
| Full | 15.228% | 9.117% | 10.370% |
| Chords | 4.501% | 2.022% | 1.937% |
| Combined | 9.865% | 5.569% | 6.153% |

[Longer training](planner-results/qwen-two-epochs.csv) improved 30 cases,
tied 25 and regressed on 13 versus the short run. Against the hybrid
it won 5, tied 24 and lost 39. The improvement came from full piano.
Keep the hybrid as baseline. These are repeated development evaluations
and do not establish listening preference.

After preparing shared data as above, run from the repository root with
the same benchmark PYTHONPATH. Outputs go to build/qrun/two_epochs.
Add --reload to the first command to reuse the longer checkpoint.

```sh
env -u PYTHONPATH build/qenv/bin/python -u docs/benchmark/qwen_lora.py --long
python3 -B docs/benchmark/qwen_eval.py /tmp/khord-lop.zip score --long
```
