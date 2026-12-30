"""Count model for section assignments and handoffs on tracked piano lines."""
from collections import Counter, defaultdict
from dataclasses import dataclass
import json

from mood import DESK_CAPACITY
import pilot as p
from planner import DESKS, engine
from voice_lines import Attack, track

RANGES = tuple(p.INSTR[desk][1:] for desk in DESKS)
VARIANTS = ('attack', 'tracked', 'line', 'phrase')


def octave_fit(pitch, low, high):
    return min(range(low+(pitch-low)%12, high+1, 12), key=lambda q: abs(q-pitch))


PITCH_OPTIONS = tuple(
    tuple((abs(q-pitch), d, q) for d, (lo, hi) in enumerate(RANGES)
          for q in (octave_fit(pitch, lo, hi),))
    for pitch in range(128)
)


def emission_keys(event, variant):
    start, end, pitch, velocity = event.note
    short = end-start < p.PPQ//2
    yield ('register', pitch//6), 1
    yield ('attack', event.onset_role, pitch//6, event.onset_size, short), 2
    yield ('pitch', event.onset_role, pitch), 3
    yield ('accent', event.onset_role, pitch//12, velocity >= 85, start%p.PPQ == 0), 1
    if variant == 'attack':
        return
    yield ('role', event.role, pitch//6), 1.5
    yield ('line', event.role, pitch//12, event.interval > 0, event.interval < 0, short), 1
    if variant == 'phrase':
        yield ('phase', event.role, pitch//12, event.phase), 1
        yield ('shape', event.role, pitch//12, event.activity, event.contour), 1


def transition_keys(event, previous, variant):
    yield ('section', event.role, previous), 3
    yield ('movement', event.role, previous, abs(event.interval)//4, event.rest >= p.GRID), 2
    if variant == 'phrase':
        yield ('section-phase', event.role, previous, event.phase, event.contour), 2


def handoff_keys(event, variant):
    yield ('change', event.role), 1
    yield ('change-motion', event.role, abs(event.interval)//4, event.rest >= p.GRID), 2
    if variant == 'phrase':
        yield ('change-phase', event.role, event.phase, event.activity, event.contour), 2


@dataclass(frozen=True, slots=True)
class Observation:
    event: Attack
    tick: int
    desks: tuple


def observe(notes, labels, warp):
    """Use only exact-pitch reference attacks on the planner's alignment grid."""
    for event in track(notes):
        start, _, pitch, _ = event.note
        tick = round(warp(start)/p.GRID)
        names = labels.get((tick, pitch), ())
        desks = tuple(i for i, (lo, hi) in enumerate(RANGES)
                      if lo <= pitch <= hi and DESKS[i] in names)
        yield Observation(event, tick, desks)


def observed_transition(previous, current):
    """Only consecutive, unambiguous attacks with advancing reference time."""
    return (previous is not None and previous.tick < current.tick
            and len(previous.desks) == len(current.desks) == 1)


class LineModel:
    def __init__(self):
        self.rows = defaultdict(Counter)

    def fit(self, observations):
        previous = {}
        for observation in observations:
            event = observation.event
            if observation.desks:
                for key, _ in emission_keys(event, 'phrase'):
                    self.rows[key].update({desk: 1/len(observation.desks) for desk in observation.desks})
            old = previous.get(event.line)
            if observed_transition(old, observation):
                for key, _ in transition_keys(event, old.desks[0], 'phrase'):
                    self.rows[key][observation.desks[0]] += 1
                for key, _ in handoff_keys(event, 'phrase'):
                    self.rows[key][int(old.desks != observation.desks)] += 1
            previous[event.line] = observation

    def save(self, path):
        rows = [[key, sorted(counts.items())] for key, counts in sorted(self.rows.items())]
        path.write_text(json.dumps([1, DESKS, rows], separators=(',', ':')))

    @classmethod
    def load(cls, path):
        version, desks, rows = json.loads(path.read_text())
        if version != 1 or tuple(desks) != DESKS:
            raise ValueError('Incompatible line model')
        model = cls()
        model.rows.update({tuple(key): Counter(dict(counts)) for key, counts in rows})
        return model

    def predict(self, events, variant='phrase'):
        totals = {key: row.total() for key, row in self.rows.items()}

        def weighted(keys):
            scores = Counter()
            for key, weight in keys:
                if key in totals:
                    factor = weight / (totals[key] + 12)
                    for desk, count in self.rows[key].items():
                        scores[desk] += factor * count
            return scores

        previous = {}
        for event in events:
            scores = weighted(emission_keys(event, variant))
            probability = None
            if event.line in previous and variant in ('line', 'phrase'):
                change = weighted(handoff_keys(event, variant))
                if change:
                    probability = change[1] / change.total()
                connection = weighted(transition_keys(event, previous[event.line], variant))
                if connection:
                    # Keep history from overwhelming the evidence for the new attack.
                    weight = .20 * scores.total() / connection.total() if scores else 1.
                    for desk, count in connection.items():
                        scores[desk] += weight * count
            pitch = event.note[2]
            choices = sorted(
                (shift, -scores[d], d, q) for shift, d, q in PITCH_OPTIONS[pitch]
            )
            previous[event.line] = choices[0][2]
            yield [(d, q) for _, _, d, q in choices], probability

    def generate(self, writer, notes, variant='phrase', counter=False):
        if not 1 <= len(notes) <= 20000:
            raise ValueError('Expected 1–20000 piano notes')
        events = track(notes)
        ranks = (rank for rank, _ in self.predict(events, variant))
        return engine(writer, sorted(notes), False, doubling=False, counter=counter,
                      plan=make_plan(events, ranks))


def make_plan(events, ranks):
    """Place a ranked primary desk, with fallbacks for simultaneous players."""
    active = [{} for _ in DESKS]
    plan = []
    for event, choices in zip(events, ranks, strict=True):
        t, end, _, velocity = event.note
        for desk, pitch in choices:
            held = {q: old for q, old in active[desk].items() if old[1] > t}
            active[desk] = held
            if pitch in held:
                if held[pitch][0] == t:
                    continue
            elif len(held) >= DESK_CAPACITY[desk]:
                continue
            held[pitch] = (t, end)
            plan.append((desk, 0, t, end, pitch, velocity))
            break
    return plan
