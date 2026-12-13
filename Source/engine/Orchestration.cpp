#include "Orchestration.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <tuple>

namespace khord::orchestration
{
namespace
{
enum InstrumentId : std::size_t
{
    violin, secondViolin, viola, cello, doubleBass, harp, trumpet, horn,
    oboe, englishHorn, bassoon, clarinet, flute, piccolo
};
using V = Voice;

struct Assignment
{
    Voice voice;
    InstrumentId instrument;
    int octave = 0;
    int velocity = 0;
    bool doubling = false;
};

constexpr Assignment full[] {
    {V::melody, violin}, {V::upper, secondViolin}, {V::lower, viola}, {V::bass, cello},
    {V::melody, flute, 1, -12, true}, {V::lower, horn, 0, -14, true},
    {V::bass, doubleBass, -1, -8, true}, {V::counter, clarinet, 0, -18}
};
constexpr Assignment thin[] {
    {V::melody, clarinet, 0, -5}, {V::upper, viola, 0, -12}, {V::bass, cello, 0, -8},
    {V::melody, violin, 0, -18, true}, {V::counter, flute, 0, -22}
};
constexpr Assignment dark[] {
    {V::melody, cello, -1, -4}, {V::upper, viola, -1, -12}, {V::lower, horn, -1, -13},
    {V::bass, bassoon, -1, -5}, {V::bass, doubleBass, -1, -10, true},
    {V::counter, englishHorn, -1, -22}
};
constexpr Assignment bright[] {
    {V::melody, flute}, {V::upper, secondViolin, 0, -9}, {V::lower, viola, 0, -11},
    {V::bass, cello, 0, -6}, {V::melody, trumpet, 0, -11, true},
    {V::melody, piccolo, 1, -16, true}, {V::counter, oboe, 0, -16}
};
constexpr Assignment warm[] {
    {V::melody, oboe, 0, -6}, {V::upper, secondViolin, 0, -10}, {V::lower, viola, 0, -11},
    {V::bass, cello, 0, -6}, {V::upper, horn, 0, -18, true}, {V::counter, clarinet, 0, -22}
};
constexpr Assignment airy[] {
    {V::melody, flute, 0, -9}, {V::upper, violin, 0, -16}, {V::lower, harp, 0, -18},
    {V::bass, cello, 0, -11}, {V::melody, piccolo, 1, -24, true}, {V::counter, oboe, 0, -25}
};

struct Palette
{
    template <std::size_t size>
    constexpr Palette(const Assignment (&assignments)[size], int beats) : begin(assignments), end(assignments + size), stride(beats) {}
    const Assignment* begin;
    const Assignment* end;
    int stride;
};
constexpr std::array palettes {Palette{full, 1}, Palette{thin, 2}, Palette{dark, 2},
                               Palette{bright, 1}, Palette{warm, 2}, Palette{airy, 2}};

using Active = std::map<int, std::set<std::size_t>>;
using Lines = std::array<std::vector<Note>, 5>;

struct Boundary
{
    int tick;
    std::size_t note;
    bool enters;
};

int fitPitch(int pitch, const Instrument& instrument)
{
    while (pitch < instrument.low) pitch += 12;
    while (pitch > instrument.high) pitch -= 12;
    return pitch;
}

struct CounterLine
{
    void add(const Active& active, const std::vector<Note>& notes, int start, int end);
    std::vector<Note>& line;
    Part part, melody;
    int origin, quarter, stride;
    int lastLead = -1;
};

void CounterLine::add(const Active& active, const std::vector<Note>& notes, int start, int end)
{
    // Answer on the offbeat, at most once per pulse. The pulse starts at the first note.
    const int period = quarter * stride;
    const int offset = quarter / 2;
    int pulse = origin + ((start - origin) / period) * period + offset;
    if (pulse + quarter - offset <= start) pulse += period;
    if (!line.empty() && line.back().start >= pulse)
    {
        auto& held = line.back();
        const bool harmonyHolds = std::any_of(active.begin(), active.end(), [&](const auto& sounding)
        {
            return sounding.first % 12 == held.pitch % 12;
        });
        if (held.end == start && harmonyHolds)
            held.end = std::min(end, pulse + quarter - offset);
        pulse += period;
    }
    if (active.size() < 3) return;
    const int onset = std::max(start, pulse);
    const int release = std::min(end, pulse + quarter - offset);
    if (release - onset < std::max(1, quarter / 8)) return;

    const int lead = active.rbegin()->first;
    const auto& instrument = instruments[part.instrument];
    const int previous = line.empty() ? (instrument.low + instrument.high) / 2 : line.back().pitch;
    const int direction = (lead > lastLead) - (lead < lastLead);
    const int voicedLead = voicedPitch(melody, lead);
    int bestPitch = -1;
    int bestScore = std::numeric_limits<int>::max();
    for (auto inner = std::next(active.begin()); inner != std::prev(active.end()); ++inner)
    {
        if (inner->first % 12 == lead % 12) continue;
        const int preferred = voicedPitch(part, inner->first);
        for (int pitch = instrument.low + (inner->first - instrument.low + 132) % 12;
             pitch <= instrument.high; pitch += 12)
        {
            // Keep the answer below the melody when possible and favor contrary stepwise movement.
            const int movement = pitch - previous;
            const int contrary = lastLead >= 0 && direction != 0 && movement * direction >= 0 ? 8 : 0;
            const int score = 3 * std::abs(movement) + std::abs(pitch - preferred)
                + contrary + (pitch >= voicedLead ? 36 : 0) + (movement == 0 ? 6 : 0);
            if (score < bestScore)
            {
                bestScore = score;
                bestPitch = pitch;
            }
        }
    }
    if (bestPitch < 0) return;
    line.push_back({onset, release, bestPitch, notes[*active.rbegin()->second.begin()].velocity});
    lastLead = lead;
}
}

int voicedPitch(const Part& part, int pitch) noexcept
{
    return fitPitch(pitch + part.octave * 12, instruments[part.instrument]);
}

const char* roleName(const Part& part) noexcept
{
    if (part.doubling)
    {
        if (part.octave > 0) return "Octave above melody";
        if (part.octave < 0) return "Octave below bass";
        if (part.voice == V::melody) return "Melody doubling";
        return "Inner voice doubling";
    }
    constexpr std::array names {"Melody", "Upper harmony", "Lower harmony", "Bass", "Countermelody"};
    return names[static_cast<std::size_t>(part.voice)];
}

std::vector<Part> arrange(const std::vector<Note>& notes, int quarter, Options options)
{
    if (notes.size() > maxNotes || quarter <= 0 || quarter > 32767) return {};
    const auto& palette = palettes[static_cast<std::size_t>(options.mood)];
    const auto* counterAssignment = std::find_if(palette.begin, palette.end,
                                                  [](auto a) { return a.voice == V::counter; });

    std::vector<Boundary> boundaries;
    boundaries.reserve(notes.size() * 2);
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        const auto& note = notes[i];
        if (note.start < 0 || note.end <= note.start || note.end > maxTick || note.pitch < 0 || note.pitch > 127
            || note.velocity < 1 || note.velocity > 127) continue;
        boundaries.push_back({note.start, i, true});
        boundaries.push_back({note.end, i, false});
    }
    if (boundaries.empty()) return {};
    std::sort(boundaries.begin(), boundaries.end(), [](const auto& a, const auto& b)
    {
        return std::tie(a.tick, a.enters, a.note) < std::tie(b.tick, b.enters, b.note);
    });

    Lines lines;
    const auto noNote = notes.size();
    std::array<std::size_t, 4> previousIds {noNote, noNote, noNote, noNote};
    CounterLine counter {lines.back(), {V::counter, counterAssignment->instrument, counterAssignment->octave,
                                        counterAssignment->velocity, false, {}},
                         {V::melody, palette.begin->instrument, palette.begin->octave, 0, false, {}},
                         boundaries.front().tick, quarter, palette.stride};
    Active active;
    for (std::size_t i = 0; i < boundaries.size();)
    {
        const int start = boundaries[i].tick;
        bool notesEnter = false;
        do
        {
            const auto& boundary = boundaries[i++];
            notesEnter |= boundary.enters;
            const int pitch = notes[boundary.note].pitch;
            auto& copies = active[pitch];
            if (boundary.enters) copies.insert(boundary.note);
            else
            {
                copies.erase(boundary.note);
                if (copies.empty()) active.erase(pitch);
            }
        } while (i < boundaries.size() && boundaries[i].tick == start);
        if (i == boundaries.size()) break;
        const int end = boundaries[i].tick;
        if (active.empty())
        {
            previousIds.fill(noNote);
            continue;
        }

        std::array<std::size_t, 4> ids {noNote, noNote, noNote, noNote};
        // When other parts release, keep surviving notes in their existing roles.
        if (!notesEnter)
            for (std::size_t j = 0; j < ids.size(); ++j)
            {
                const auto old = previousIds[j];
                if (old == noNote) continue;
                if (const auto found = active.find(notes[old].pitch); found != active.end())
                    ids[j] = *found->second.begin();
            }
        const bool keptVoices = ids != std::array<std::size_t, 4>{noNote, noNote, noNote, noNote};
        const auto lead = *active.rbegin()->second.begin();
        if (!keptVoices && active.size() == 1)
        {
            // A sustained note keeps its assigned voice if the other parts stop.
            const auto oldVoice = std::find(previousIds.begin(), previousIds.end(), lead);
            const auto voice = oldVoice == previousIds.end() ? 0 : std::distance(previousIds.begin(), oldVoice);
            ids[static_cast<std::size_t>(voice)] = lead;
        }
        else if (!keptVoices)
        {
            ids[0] = lead;
            ids[3] = *active.begin()->second.begin();
            if (active.size() >= 3) ids[1] = *std::next(active.rbegin())->second.begin();
            if (active.size() >= 4) ids[2] = *std::next(active.begin())->second.begin();
        }
        for (std::size_t j = 0; j < ids.size(); ++j)
        {
            const auto id = ids[j];
            if (id == noNote) continue;
            auto& line = lines[j];
            if (id == previousIds[j]) line.back().end = end;
            else line.push_back({start, end, notes[id].pitch, notes[id].velocity});
        }
        previousIds = ids;
        if (options.counter) counter.add(active, notes, start, end);
    }

    std::vector<Part> parts;
    for (auto a = palette.begin; a != palette.end; ++a)
    {
        const auto& line = lines[static_cast<std::size_t>(a->voice)];
        if (line.empty() || (a->doubling && !options.doubling)) continue;
        Part part {a->voice, a->instrument, a->octave, a->velocity, a->doubling, line};
        // Counter pitches were chosen directly in the destination register.
        if (part.voice == V::counter) part.octave = 0;
        parts.push_back(std::move(part));
    }
    return parts;
}
}
