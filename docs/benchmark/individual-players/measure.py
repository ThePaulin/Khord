"""Measure the actual MIDI exports from Khord's Bright Piano MIDI planner."""
from collections import Counter, defaultdict, deque
import csv
import hashlib
import json
import math
from pathlib import Path
import statistics

import mido

ROOT = Path(__file__).resolve().parent
CENTRES = {"Flute": 80, "Oboe": 73, "Trumpet": 72, "Violin I": 76,
           "Violin II": 68, "Viola": 62, "Cello": 55}
WINDS_AND_BRASS = {"Flute", "Oboe", "Trumpet"}


def read_track(track):
    tick = 0
    notes = []
    channels = set()
    held = defaultdict(deque)
    for msg in track:
        tick += msg.time
        if msg.type not in {"note_on", "note_off"} or msg.channel == 9:
            continue
        channels.add(msg.channel + 1)
        key = msg.channel, msg.note
        if msg.type == "note_on" and msg.velocity:
            held[key].append(tick)
        else:
            assert held[key], (track.name, msg, tick)
            start = held[key].popleft()
            if tick > start:
                notes.append((start, tick, msg.note))
    assert not any(held.values()), track.name
    return sorted(notes), channels


def time_at_polyphony(notes):
    edges = Counter()
    for start, end, _ in notes:
        edges[start] += 1
        edges[end] -= 1
    times = Counter()
    active = 0
    ticks = sorted(edges)
    for start, end in zip(ticks, ticks[1:]):
        active += edges[start]
        times[active] += end - start
    return times


def overlap_attacks(notes):
    involved = 0
    latest_release = 0
    for i, (start, end, _) in enumerate(notes):
        if start < latest_release or (i + 1 < len(notes) and notes[i + 1][0] < end):
            involved += 1
        latest_release = max(latest_release, end)
    return involved


def preservation(source, output, releases):
    key = (lambda n: (n[0], n[1], n[2] % 12)) if releases else (lambda n: (n[0], n[2] % 12))
    source_counts = Counter(map(key, source))
    output_counts = Counter(map(key, output))
    return sum((source_counts & output_counts).values())


def conductor_messages(midi):
    events = []
    for track in midi.tracks:
        tick = 0
        for msg in track:
            tick += msg.time
            if msg.type in {"set_tempo", "time_signature", "key_signature"}:
                events.append((tick, str(msg.copy(time=0))))
    return sorted(events)


with (ROOT / "part-metadata.csv").open() as stream:
    meta = {(row["mode"], int(row["track"])): row for row in csv.DictReader(stream)}
piano_path = ROOT / "great-gate-piano.mid"
piano = mido.MidiFile(piano_path)
source = sorted(note for track in piano.tracks for note in read_track(track)[0])
source_polyphony = time_at_polyphony(source)
source_sounding = sum(ticks for k, ticks in source_polyphony.items() if k)
summary = {"source": {"sha256": hashlib.sha256(piano_path.read_bytes()).hexdigest(),
                      "ppq": piano.ticks_per_beat, "notes": len(source), "peak": max(source_polyphony),
                      "four_or_more_pct": sum(ticks for k, ticks in source_polyphony.items() if k >= 4)
                      / source_sounding * 100}}
track_rows = []
for mode in ("section-tracks", "individual-players"):
    midi = mido.MidiFile(ROOT / f"{mode}.mid")
    assert midi.type == 1 and midi.ticks_per_beat == piano.ticks_per_beat
    assert conductor_messages(midi) == conductor_messages(piano)
    parts = []
    channels = set()
    deviations = []
    leaps = []
    output = []
    instrument_notes = defaultdict(list)
    for i, track in enumerate(midi.tracks[1:], 1):
        notes, routed = read_track(track)
        assert len(routed) == 1 and not (channels & routed)
        channels |= routed
        row = meta[mode, i]
        low, high = int(row["low"]), int(row["high"])
        instrument = row["instrument"]
        histogram = time_at_polyphony(notes)
        distance = [abs(note[2] - CENTRES[instrument]) for note in notes]
        deviations.extend(distance)
        data = dict(mode=mode, track=track.name, instrument=instrument, channel=routed.pop(),
                    notes=len(notes), peak=max(histogram), overlap_attacks=overlap_attacks(notes),
                    sounding_ticks=sum(ticks for k, ticks in histogram.items() if k),
                    overlap_ticks=sum(ticks for k, ticks in histogram.items() if k >= 2),
                    out_of_range=sum(not low <= pitch <= high for _, _, pitch in notes),
                    mean_centre_distance=statistics.mean(distance))
        parts.append(data)
        if mode == "individual-players":
            for first, second in zip(notes, notes[1:]):
                if 0 <= second[0] - first[1] <= midi.ticks_per_beat:
                    leaps.append(abs(second[2] - first[2]))
        output.extend(notes)
        instrument_notes[instrument].extend(notes)
    track_rows.extend(parts)
    part_sounding = sum(row["sounding_ticks"] for row in parts)
    result = dict(tracks=len(parts), polyphonic_tracks=sum(row["peak"] > 1 for row in parts),
                  wind_brass_polyphonic_tracks=sum(row["peak"] > 1 and row["instrument"] in WINDS_AND_BRASS
                                                   for row in parts),
                  peak_per_track=max(row["peak"] for row in parts),
                  overlap_part_time_pct=sum(row["overlap_ticks"] for row in parts) / part_sounding * 100,
                  overlap_attacks=sum(row["overlap_attacks"] for row in parts),
                  out_of_range=sum(row["out_of_range"] for row in parts),
                  mean_centre_distance=statistics.mean(deviations),
                  notes_within_7_semitones_pct=sum(d <= 7 for d in deviations) / len(deviations) * 100,
                  output_notes=len(output), preserved_attacks=preservation(source, output, False),
                  preserved_intervals=preservation(source, output, True),
                  omitted_reported=int(meta[mode, 1]["omitted"]) if mode == "individual-players" else None)
    if leaps:
        result["player_leaps"] = dict(count=len(leaps), median=statistics.median(leaps),
                                      p95=sorted(leaps)[math.ceil(len(leaps) * .95) - 1],
                                      over_octave=sum(leap > 12 for leap in leaps))
    result["by_instrument"] = {}
    for instrument, notes in sorted(instrument_notes.items()):
        histogram = time_at_polyphony(notes)
        result["by_instrument"][instrument] = dict(
            notes=len(notes), combined_peak=max(histogram),
            quarters_with_multiple_notes=sum(ticks for k, ticks in histogram.items() if k > 1)
            / midi.ticks_per_beat)
    summary[mode] = result

assert summary["individual-players"]["polyphonic_tracks"] == 0
assert summary["individual-players"]["out_of_range"] == 0
with (ROOT / "by-track.csv").open("w") as stream:
    writer = csv.DictWriter(stream, fieldnames=track_rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(track_rows)
(ROOT / "results.json").write_text(json.dumps(summary, indent=2) + "\n")
print(json.dumps(summary, indent=2))
