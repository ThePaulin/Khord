"""Compare three Khord modes on local Mutopia and Galimberti MIDI files."""
import argparse
import csv
import io
import subprocess
from collections import Counter, defaultdict, deque
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

import mido

# File boundaries in quarter notes. None of this metadata is sent to Khord.
CASES = [
    ("gnomus", 1, 158, 512),
    ("il-vecchio-castello", 2, 82, 405),
    ("tuileries", 3, 56, 174),
    ("bydlo", 4, 4, 132),
    ("ballet", 5, 65, 265),
    ("limoges", 7, 8, 160),
    ("catacombae", 7, 160, 249),
]
HASHES = {
    6: "d95d835d2266931321d08b3d4431fd34fab3a4a6cfd5600e18563912e5a35cf7",
    8: "66b9f9dc2a5b139f8fb3c1b04f6c1392eb4faadc1075eb2664d2e872797c97be",
    9: "bab78d2a91a454320d67c2cc60d8d92b7d2d7ebcadb7fe6f26f929f44787f64a",
    1: "ec22a8983d62f19b4e2a6b1086dd0fff5b7d70d74d1e926f8d4b070b46dc3075",
    2: "965fde0c54f5c6437195ff82e114c59e3ce05c615a91c60489db609c1c4bb9fc",
    3: "4ed6cccccea6aa048daaea16652480085460a2a697a87c3733044b8956e6726d",
    4: "77754ca65807fa25772cf335efe07d7e946ed279ee3b2dd938c3b649e8924bd8",
    5: "d759fb1824a9dbc86ebe54c26193d8759281b471046f8d1ea94e902c53f8730d",
    7: "90df6a1fed9e4bb6282935b74c0f51d703d6d74eec475298463a1ac84f020d6e",
}
NAMES = {
    "Ottavino": "Piccolo", "Flauti": "Flute", "Oboi": "Oboe", "Clarinetti": "Clarinet",
    "Clarinetto": "Bass clarinet", "Fagotti": "Bassoon", "Fagotto": "Bassoon",
    "Controfagotto": "Contrabassoon", "Corni": "French horn", "Corno": "French horn",
    "Trombe": "Trumpet", "Tromba": "Trumpet", "Trombone": "Trombone",
    "Tromboni": "Trombone", "Tuba": "Tuba", "Arpa": "Harp", "Viole": "Viola",
    "Violoncelli": "Cello", "Contrabbassi": "Double bass", "Sassofono": "Alto sax",
    "Silofono": "Xylophone", "Celesta": "Celesta", "Timpani": "Timpani",
    "Campanelli": "Glockenspiel",
}
PPQ = 384


def piano_notes(midi):
    notes = []
    if midi.ticks_per_beat != PPQ:
        raise ValueError("Unexpected piano timebase")
    for track in midi.tracks:
        held = defaultdict(deque)
        tick = 0
        for msg in track:
            tick += msg.time
            if msg.type not in ("note_on", "note_off") or msg.channel == 9:
                continue
            queue = held[msg.channel, msg.note]
            if msg.type == "note_on" and msg.velocity:
                queue.append((tick, msg.velocity))
            elif queue:
                start, velocity = queue.popleft()
                if tick > start:
                    notes.append((start, tick, msg.note, velocity))
        if any(held.values()):
            raise ValueError("Unreleased note in piano edition")
    return sorted(notes)


def reference(path, number, start, end):
    if sha256(path.read_bytes()).hexdigest() != HASHES[number]:
        raise ValueError(f"Wrong edition or file number for {path}")
    midi = mido.MidiFile(path)
    if midi.ticks_per_beat != 192:
        raise ValueError("Unexpected reference timebase")
    events = []
    for track in midi.tracks:
        name = track.name
        if not name:
            continue
        inst = NAMES.get(name.split()[0])
        if name.startswith("Violini"):
            inst = name.replace("Violini", "Violin")
            if number == 9:
                inst = " ".join(inst.split()[:2])  # merge divisi and pizzicato tracks
        if number == 9 and name == "Campana":
            inst = "Bell"
        if name.startswith("Corno inglese"):
            inst = "English horn"
        if inst is None:
            continue
        tick = 0
        for msg in track:
            tick += msg.time * 2
            if (start * PPQ <= tick < end * PPQ and msg.type == "note_on" and msg.velocity):
                events.append((tick - start * PPQ, msg.note, inst))
    return events


def align(name, number, notes):
    # Compensate for edition differences after generating, without inspecting
    # Khord's instrument choice, changing its MIDI or fitting a tempo warp.
    for inst, program, tick, end, pitch, velocity in notes:
        if name == "il-vecchio-castello" and tick >= 53.5 * PPQ:
            tick += 3 * PPQ
        if name == "ballet":
            tick -= (6 if tick >= 201 * PPQ else 2) * PPQ
        if inst == "Tuba" and number != 4:
            inst = "Trombone"  # combined low brass staff
        yield tick, pitch, inst


def matches(target, output, tolerance):
    # Greedy one-to-one matching within each pitch and instrument.
    remaining = defaultdict(deque)
    for tick, pitch, inst in sorted(output):
        remaining[pitch, inst].append(tick)
    hits = 0
    for tick, pitch, inst in sorted(target):
        queue = remaining[pitch, inst]
        while queue and queue[0] < tick - tolerance:
            queue.popleft()
        if queue and queue[0] <= tick + tolerance:
            queue.popleft()
            hits += 1
    return hits


def generate(exe, mode, midi):
    payload = str(PPQ) + "\n" + "".join("%d %d %d %d\n" % n for n in piano_notes(midi))
    raw = subprocess.run([exe, mode], input=payload, capture_output=True, text=True, check=True)
    return [(name, *map(int, fields)) for name, *fields in csv.reader(io.StringIO(raw.stdout))]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine", type=Path)
    parser.add_argument("piano_zip", type=Path)
    parser.add_argument("references", type=Path)
    args = parser.parse_args()
    print("movement,mode,target,output,hits,precision,recall,f1,f1_within_eighth_of_quarter")
    with ZipFile(args.piano_zip) as archive:
        for name, number, start, end in CASES:
            piano = mido.MidiFile(file=io.BytesIO(archive.read(name + ".mid")))
            ref = reference(args.references / f"{number}.mid", number, start, end)
            for mode in ("symphonic", "lyric", "adaptive"):
                output = list(align(name, number, generate(args.engine.resolve(), mode, piano)))
                hits = matches(ref, output, 0)
                assert hits == sum((Counter(ref) & Counter(output)).values())
                relaxed = matches(ref, output, PPQ // 8)
                total = len(ref) + len(output)
                print(f"{name},{mode},{len(ref)},{len(output)},{hits},"
                      f"{hits/len(output):.4f},{hits/len(ref):.4f},"
                      f"{2*hits/total:.4f},{2*relaxed/total:.4f}")


if __name__ == "__main__":
    main()
