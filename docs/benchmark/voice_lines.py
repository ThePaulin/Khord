"""Link piano attacks into likely monophonic lines without changing note timing."""
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import groupby

from pilot import PPQ
from planner import phrases


def match_lines(tick, previous, block):
    """Match eligible lines by pitch distance and time since release."""
    width = len(block) + 1
    if len(previous) * len(block) > 65_536:
        # Dense overlapping MIDI tracks can repeat pitches thousands of times.
        # Keep the search bounded by considering each nearby pitch once per note.
        by_pitch = defaultdict(list)
        for line, old in previous:
            by_pitch[old[2]].append((old[1], -line))
        for group in by_pitch.values():
            group.sort()
        matches = {}
        for j, (_, _, pitch, _) in enumerate(block):
            best = (0, 0, 0)
            for candidate in range(max(0, pitch-15), min(128, pitch+16)):
                if by_pitch[candidate]:
                    end, line = by_pitch[candidate][-1]
                    reward = 16 - abs(candidate-pitch) - 2*((tick-end)//(PPQ//4))
                    if reward > 0:
                        best = max(best, (reward, line, candidate))
            if best[0]:
                _, line, candidate = best
                matches[j] = -line
                by_pitch[candidate].pop()
        return matches

    scores = [[0] * width for _ in range(len(previous) + 1)]
    linked = [[False] * width for _ in range(len(previous) + 1)]
    for i, (_, old) in enumerate(previous, 1):
        gap_cost = 2 * ((tick - old[1]) // (PPQ // 4))
        for j, note in enumerate(block, 1):
            reward = 16 - abs(note[2] - old[2]) - gap_cost
            skip = max(scores[i-1][j], scores[i][j-1])
            link = scores[i-1][j-1] + reward
            linked[i][j] = reward > 0 and link >= skip
            scores[i][j] = link if linked[i][j] else skip
    matches = {}
    i, j = len(previous), len(block)
    while i and j:
        if linked[i][j]:
            matches[j-1] = previous[i-1][0]
            i -= 1
            j -= 1
        elif scores[i-1][j] >= scores[i][j-1]:
            i -= 1
        else:
            j -= 1
    return matches


@dataclass(frozen=True, slots=True)
class Attack:
    note: tuple
    line: int
    role: str
    onset_role: str
    onset_size: int
    interval: int
    rest: int
    phase: int
    activity: int
    contour: int


def track(notes):
    """Keep held notes on their lines and infer stable roles from sounding ranks."""
    lines = []
    recent = {}
    onsets = {}
    for tick, group in groupby(sorted(notes), key=lambda note: note[0]):
        block = sorted(group, key=lambda note: note[2])
        recent = {line: n for line, n in recent.items() if tick-n[1] < PPQ}
        available = sorted(((line, n) for line, n in recent.items() if n[1] <= tick),
                           key=lambda pair: (pair[1][2], pair[0]))
        matched = match_lines(tick, available, block)
        for j, note in enumerate(block):
            line = matched.get(j)
            if line is None:
                line = len(lines)
                lines.append([])
            onsets[line, tick] = ('melody' if j+1 == len(block) else 'bass' if j == 0
                                  else 'inner', min(4, len(block)))
            lines[line].append(note)
            recent[line] = note

    # Each interval contributes time to the lowest, highest and inner sounding lines.
    changes = defaultdict(list)
    for line, notes in enumerate(lines):
        for start, end, pitch, _ in notes:
            changes[start].append((line, pitch))
            changes[end].append((line, -1))
    active = {}
    votes = [Counter() for _ in lines]
    ticks = sorted(changes)
    for tick, following in zip(ticks, ticks[1:]):
        for line, pitch in sorted(changes[tick]):
            if pitch < 0:
                del active[line]
            else:
                active[line] = pitch
        if len(active) > 1:
            order = sorted(active, key=lambda line: (active[line], line))
            for j, line in enumerate(order):
                role = 'melody' if j+1 == len(order) else 'bass' if j == 0 else 'inner'
                votes[line][role] += following-tick

    output = []
    for line, notes in enumerate(lines):
        role = max(('melody', 'bass', 'inner'), key=votes[line].__getitem__)
        previous = None
        for phrase in phrases(notes):
            start = phrase[0][0]
            length = max(PPQ, phrase[-1][1] - start)
            activity = min(3, len(phrase) * PPQ // length)
            delta = phrase[-1][2] - phrase[0][2]
            contour = (delta > 2) - (delta < -2)
            for j, note in enumerate(phrase):
                tick, _, pitch, _ = note
                onset_role, size = onsets[line, tick]
                phase = min(3, 1 + 3 * (tick-start) // length) if j else 0
                interval = pitch - previous[2] if previous else 0
                rest = tick - previous[1] if previous else PPQ
                output.append(Attack(note, line, role, onset_role, size, interval, rest,
                                     phase, activity, contour))
                previous = note
    return sorted(output, key=lambda event: (event.note[0], event.note[2], event.line))
