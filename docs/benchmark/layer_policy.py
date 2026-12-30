"""Learned voice budgets and optional lead and bass reinforcement."""
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import groupby
import json

from mood import DESK_CAPACITY, desk_choices
import pilot as p
from planner import DESKS, phrases


@dataclass(frozen=True)
class Frame:
    tick: int
    phase: int
    held: int
    attacks: int
    accent: bool
    lead: tuple | None
    bass: tuple | None
    inner: tuple
    pitch_classes: Counter

    def contexts(self, mood, mode):
        base = (mode, mood)
        texture = (min(4, self.held), min(4, self.attacks))
        return [(mode,), base, (*base, 'phase', self.phase),
                (*base, 'texture', *texture), (*base, self.phase, *texture, self.accent)]


def frames(notes):
    """Describe each attack using the source notes that are still sounding."""
    held = []
    for phrase in phrases(sorted(notes)):
        first, last = phrase[0][0], phrase[-1][0]
        length = max(last - first + 1, 2 * p.PPQ)
        for tick, group in groupby(phrase, key=lambda n: n[0]):
            block = list(group)
            held = [note for note in held if note[1] > tick]
            pitches = [note[2] for note in (*held, *block)]
            low, high = min(pitches), max(pitches)
            lead = max((n for n in block if n[2] == high), key=lambda n: n[1], default=None)
            bass = max((n for n in block if n[2] == low < high), key=lambda n: n[1], default=None)
            yield Frame(tick, 4 * (tick - first) // length, len(held), len(block),
                        max(n[3] for n in block) >= 85, lead, bass,
                        tuple(sorted((n for n in block if low < n[2] < high),
                                     key=lambda n: n[1], reverse=True)),
                        Counter(pitch % 12 for pitch in pitches))
            held.extend(block)


class LayerModel:
    def __init__(self):
        self.rows = {}

    def fit_piece(self, mood, mode, examples):
        """Learn from one score, assigning equal total weight to each piece."""
        weight = 64 / len(examples)
        for frame, targets in examples:
            for context in frame.contexts(mood, mode):
                totals = self.rows.setdefault(context, [0.] * 6)
                for i, target in enumerate(targets):
                    if target is not None:
                        totals[2*i] += weight * target
                        totals[2*i+1] += weight

    def predict(self, mood, mode, frame):
        result = [0., 0., 0.]
        for context in frame.contexts(mood, mode):
            for i, value in enumerate(result):
                total, weight = self.rows.get(context, (0.,) * 6)[2*i:2*i+2]
                if weight:
                    result[i] = (total + 3 * value) / (weight + 3)
        extra, lead, bass = result
        return frame.held + frame.attacks + extra, lead, bass

    def mood_mean(self, mood, mode):
        totals = self.rows.get((mode, mood), (0.,) * 6)
        return tuple(total / weight if weight else 0.
                     for total, weight in zip(totals[::2], totals[1::2]))

    def save(self, path):
        path.write_text(json.dumps([1, sorted(self.rows.items(), key=lambda row: repr(row[0]))],
                                   separators=(',', ':')))

    @classmethod
    def load(cls, path):
        version, rows = json.loads(path.read_text())
        if version != 1:
            raise ValueError('Incompatible layer model')
        model = cls()
        model.rows = {tuple(key): value for key, value in rows}
        return model


def add_layers(primary, predictions, mood, mode, model, *, doubling_probabilities=None):
    """Fit optional copies around the primary plan, including its future attacks."""
    priors = dict(predictions)
    requests = frames(note for note, _ in predictions)
    by_tick = defaultdict(list)
    for event in primary:
        by_tick[event[2]].append(event)

    # Track copies by their indices so an earlier release updates the emitted note.
    held = {}
    optional = {}
    copies = []
    used = Counter()
    placed = 0

    def release(key, tick):
        index = optional.pop(key)
        d, layer, start, _, pitch, velocity = copies[index]
        copies[index] = (d, layer, start, tick, pitch, velocity)

    for frame in requests:
        tick = frame.tick
        held = {key: end for key, end in held.items() if end > tick}
        optional = {key: index for key, index in optional.items() if copies[index][3] > tick}
        sustained_primary = bool(held)
        new_desks = set()
        for d, _, _, end, pitch, _ in by_tick[tick]:
            if (d, pitch) in optional:
                release((d, pitch), tick)
            held[d, pitch] = end
            used[d] += 1
            placed += 1
            new_desks.add(d)

        target, lead, bass = model.predict(mood, mode, frame)
        if doubling_probabilities is not None:
            lead, bass = doubling_probabilities
        budget = max(0, round(target) - len(held))
        if mood == 'airy' and sustained_primary:
            # Leave the new lead exposed over the primary sustain.
            lead = 0.
        required = Counter(d for d, _ in held)
        occupied = required + Counter(d for d, _ in optional)
        for key in list(optional):
            d, _ = key
            if len(optional) > budget or occupied[d] > DESK_CAPACITY[d]:
                release(key, tick)
                occupied[d] -= 1

        roles = sorted(((lead, frame.lead), (bass, frame.bass)),
                       key=lambda pair: pair[0], reverse=True)
        candidates = [note for probability, note in roles if note is not None and probability >= .5]
        candidates.extend(note for note in frame.inner
                          if mood != 'airy' or note[1]-tick >= p.PPQ//2)
        for note in candidates:
            if len(optional) >= budget:
                break
            _, end, pitch, velocity = note
            choices = desk_choices(pitch, priors[note], mood, DESKS, used, placed, new_desks)
            for _, d, _, fitted in choices:
                if occupied[d] >= DESK_CAPACITY[d]:
                    continue
                if any(desk == d and (q-pitch) % 12 == 0 for desk, q in (*held, *optional)):
                    continue
                if mood == 'airy' and frame.lead and note != frame.lead:
                    if fitted >= frame.lead[2] or (pitch-frame.lead[2]) % 12 == 0:
                        continue
                optional[d, fitted] = len(copies)
                copies.append((d, 1, tick, end, fitted, max(1, velocity-18)))
                occupied[d] += 1
                used[d] += 1
                placed += 1
                new_desks.add(d)
                break
    return sorted([*primary, *copies], key=lambda event: (event[2], event[1]))
