#include "Orchestration.h"
#include "SectionWriting.h"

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
    oboe, englishHorn, bassoon, clarinet, flute, piccolo, trombone, tuba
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

constexpr Assignment chamber[] {
    {V::melody, violin}, {V::upper, secondViolin, 0, -6}, {V::lower, viola, 0, -8},
    {V::bass, cello, 0, -6}, {V::melody, clarinet, 0, -20, true}, {V::counter, oboe, 0, -20}
};
constexpr Assignment expansive[] {
    {V::melody, violin}, {V::upper, secondViolin, 0, -8}, {V::lower, horn, 0, -12},
    {V::bass, cello}, {V::melody, flute, 1, -14, true}, {V::bass, doubleBass, -1, -6, true},
    {V::counter, clarinet, 0, -15}
};
constexpr Assignment jazz[] {
    {V::melody, trumpet, 0, -8}, {V::upper, clarinet, 0, -6}, {V::lower, horn, 0, -12},
    {V::bass, doubleBass}, {V::upper, viola, 0, -18, true}, {V::counter, flute, 0, -18}
};

constexpr Assignment processional[] {
    {V::melody, trumpet}, {V::upper, trumpet, 0, -8}, {V::lower, trumpet, 0, -10},
    {V::bass, tuba, 0, -6}, {V::feature, trombone, 0, -6},
    {V::melody, horn, 0, -10, true}, {V::upper, horn, 0, -12, true},
    {V::lower, horn, 0, -12, true}, {V::counter, trombone, 0, -18}
};
constexpr Assignment pastoral[] {
    {V::melody, oboe, 0, -5}, {V::upper, clarinet, 0, -7}, {V::lower, clarinet, 0, -7},
    {V::bass, bassoon}, {V::feature, horn}, {V::melody, flute, 0, -15, true},
    {V::counter, englishHorn, 0, -18}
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
                               Palette{bright, 1}, Palette{warm, 2}, Palette{airy, 2},
                               Palette{chamber, 2}, Palette{expansive, 2}, Palette{jazz, 1},
                               Palette{processional, 2}, Palette{pastoral, 2}};
static_assert(palettes.size() == static_cast<std::size_t>(Mood::symphonic));
static_assert(moodDescriptions.size() == moodNames.size());

using Active = std::map<int, std::set<std::size_t>>;
using Lines = std::array<std::vector<Note>, 6>;

using Sources = std::array<std::size_t, 4>;
using Pitches = std::array<int, 4>;

// Keep the outer pitch classes. Reduce dense chords before searching octaves,
// so even a full keyboard costs at most two inner permutations per attack.
void chooseInner(Sources& ids, const Active& active, const std::vector<Note>& notes, Mood mood)
{
    const int bass = active.begin()->first;
    const int lead = active.rbegin()->first;
    std::array<bool, 12> present {};
    for (const auto& entry : active) present[(entry.first - bass) % 12] = true;
    auto priority = [&](int pitch)
    {
        const int degree = (pitch - bass) % 12;
        if (degree == 0 || pitch % 12 == lead % 12) return 0;
        if (degree == 4 || (degree == 3 && !present[4])) return 6;
        if (degree >= 10) return 5;
        if (degree == 5 && !present[3] && !present[4]) return 4;
        if (degree == 7) return mood == Mood::jazz ? 1 : 3;
        return 2;
    };
    for (int role : {1, 2})
    {
        ids[role] = notes.size();
        int best = -1;
        for (auto it = std::next(active.begin()); it != std::prev(active.end()); ++it)
        {
            const auto id = *it->second.begin();
            if (role == 2 && id == ids[1]) continue;
            const int score = role == 2 && notes[id].pitch % 12 == notes[ids[1]].pitch % 12
                ? 0 : priority(it->first);
            if (score > best)
            {
                best = score;
                ids[role] = id;
            }
        }
    }
}

// Search the four principal desks together in sounding pitch. The first four
// assignments in each concert palette run from melody down to bass.
Pitches voiceChord(Sources& ids, const Sources& previous, const Lines& lines,
                   const std::vector<Note>& notes, const Palette& palette, Mood mood)
{
    const bool wide = mood == Mood::expansive;
    const Pitches centres = wide ? Pitches{76, 67, 58, 42}
        : mood == Mood::jazz ? Pitches{70, 63, 56, 40} : Pitches{72, 67, 62, 48};
    int best = std::numeric_limits<int>::max();
    Pitches result {}, candidate {};
    auto selected = ids;
    auto search = [&](auto& self, int role, int above, int score) -> void
    {
        if (score >= best) return;
        if (role == 4)
        {
            best = score;
            result = candidate;
            selected = ids;
            return;
        }
        const auto id = ids[role];
        if (id == notes.size()) return self(self, role + 1, above, score);
        const auto& instrument = instruments[palette.begin[role].instrument];
        const int source = notes[id].pitch;
        for (int p = instrument.low + (source - instrument.low + 132) % 12;
             p <= instrument.high && p < above; p += 12)
        {
            int cost = 2 * std::abs(p - centres[role]);
            // In a piano reduction the written register and held voices carry
            // information about the original parts. Preserve them when playable.
            if (pianoStyle(mood)) cost += 48 * std::abs(p - source);
            if (role == 0) cost += 2 * std::abs(p - std::clamp(source, 65, 80));
            if (previous[role] != notes.size())
            {
                const int motion = std::abs(lines[role].back().pitch - p);
                const int weight = mood == Mood::jazz && (role == 1 || role == 2) ? 12 : 3;
                cost += weight * motion + 4 * std::max(0, motion - 7);
                if (id == previous[role] && motion != 0) cost += 300;
            }
            if (role != 0)
            {
                const int gap = above - p;
                // Wider low partials, closer high partials. Keep seconds out
                // of the low register even in the chamber setting.
                const int minimum = p < 43 ? 12 : p < 50 ? 7 : p < 55 ? 4 : 1;
                cost += 24 * std::max(0, minimum - gap);
                if (role == 3)
                    cost += std::abs(gap - (wide ? 16 : 12));
                else
                {
                    cost += 4 * std::abs(gap - (wide ? 9 : 4));
                    if (wide && ids[2] == notes.size()) cost += 12 * std::max(0, 8 - gap);
                    const int span = candidate[0] - p;
                    if (role == 2 && mood != Mood::jazz)
                        cost += 16 * (wide ? std::max(0, 13 - span) : std::max(0, span - 11));
                }
            }
            candidate[role] = p;
            self(self, role + 1, p, score + cost);
        }
    };
    search(search, 0, 128, 0);
    if (ids[2] != notes.size())
    {
        std::swap(ids[1], ids[2]);
        search(search, 0, 128, 0);
    }
    // Three trumpets cannot always stack the requested classes in order.
    // Omit a middle voice rather than inventing a pitch on search failure.
    if (best == std::numeric_limits<int>::max())
    {
        ids = selected;
        ids[2] = notes.size();
        search(search, 0, 128, 0);
    }
    ids = selected;
    return result;
}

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
    void add(const Active& active, const std::vector<Note>& notes, int start, int end, const Pitches* voicing);
    std::vector<Note>& line;
    Part part, melody;
    int origin, quarter, stride;
    int lastLead = -1;
};

void CounterLine::add(const Active& active, const std::vector<Note>& notes, int start, int end, const Pitches* voicing)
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
        const bool clear = !voicing || (held.pitch < (*voicing)[0] && held.pitch > (*voicing)[3]
            && held.pitch != (*voicing)[1] && held.pitch != (*voicing)[2]);
        if (held.end == start && harmonyHolds && clear)
            held.end = std::min(end, pulse + quarter - offset);
        pulse += period;
    }
    if (active.size() < 3) return;
    const int onset = std::max(start, pulse);
    const int release = std::min(end, pulse + quarter - offset);
    if (release - onset < std::max(1, quarter / 8)) return;

    const int lead = voicing ? (*voicing)[0] : active.rbegin()->first;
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
            if (voicing && (pitch >= lead || pitch == (*voicing)[1] || pitch == (*voicing)[2]
                            || pitch <= (*voicing)[3])) continue;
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
    if (part.player > 0 && part.voice != V::counter)
    {
        constexpr std::array players {"Player 1", "Player 2", "Player 3", "Player 4"};
        constexpr std::array divisi {"Divisi 1", "Divisi 2", "Divisi 3", "Divisi 4"};
        return (part.instrument <= 4 ? divisi : players)[static_cast<std::size_t>(part.player - 1)];
    }
    if (part.sectionSlot >= 0 && part.voice != V::counter) return "Section";
    if (part.doubling)
    {
        if (part.octave > 0) return "Octave above melody";
        if (part.octave < 0) return "Octave below bass";
        if (part.voice == V::melody) return "Melody doubling";
        return "Inner voice doubling";
    }
    if (part.voice == V::feature) return "Featured line";
    if (part.alternate && part.voice == V::bass && part.instrument == clarinet) return "Low harmony";
    constexpr std::array names {"Melody", "Upper harmony", "Lower harmony", "Bass", "Countermelody"};
    return names[static_cast<std::size_t>(part.voice)];
}

std::vector<Part> arrange(const std::vector<Note>& notes, int quarter, Options options)
{
    if (notes.size() > maxNotes || quarter <= 0 || quarter > 32767) return {};
    if (sectionStyle(options.mood)) return arrangeSections(notes, quarter, options);
    if (static_cast<std::size_t>(options.mood) >= palettes.size()) return {};
    const bool adaptive = options.mood >= Mood::chamber;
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

    // Group near-simultaneous piano attacks without crossing a release.
    // This avoids a few ticks of false solo before a hand-played chord.
    if (pianoStyle(options.mood))
    {
        int anchor = -quarter;
        for (auto& boundary : boundaries)
        {
            if (!boundary.enters) anchor = -quarter;
            else if (boundary.tick - anchor > quarter / 32) anchor = boundary.tick;
            else boundary.tick = anchor;
        }
    }
    Lines lines;
    const auto noNote = notes.size();
    std::array<std::size_t, 4> previousIds {noNote, noNote, noNote, noNote};
    CounterLine counter {lines[static_cast<std::size_t>(V::counter)], {V::counter, counterAssignment->instrument, counterAssignment->octave,
                                        counterAssignment->velocity, false, {}},
                         {V::melody, palette.begin->instrument, palette.begin->octave, 0, false, {}},
                         boundaries.front().tick, quarter, palette.stride};
    const bool piano = pianoStyle(options.mood);
    auto& feature = lines[static_cast<std::size_t>(V::feature)];
    auto previousFeature = noNote;
    // Store changes by attack, so an instrumental handoff never cuts a held note.
    enum class Section { principal, alternate, combined };
    std::map<int, Section> colour;
    bool combined = false;
    bool alternate = false;
    std::vector<Note> windHarmony;
    auto previousWind = noNote;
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
            previousFeature = previousWind = noNote;
            combined = alternate = false;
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
        if (piano && notesEnter)
        {
            const int bottom = active.begin()->first;
            const int top = active.rbegin()->first;
            if (options.mood == Mood::pastoral)
            {
                // A high four-note right hand enclosing an octave invites
                // three flutes above a clarinet, with the bassoon still free.
                alternate = active.size() >= 5 && top >= 72
                    && std::next(active.rbegin(), 3)->first == top - 12;
            }
            else if (active.size() >= 4 && bottom < 36 && active.count(bottom + 12)
                     && notes[*active.begin()->second.begin()].end - start > quarter)
                alternate = true; // Sustained low octave under moving figures.
            else if (active.size() == 1)
                combined = alternate = false;
            else if (alternate && active.size() >= 6 && bottom >= 36)
            {
                alternate = false;
                combined = options.doubling;
            }
            colour.emplace(start, alternate ? Section::alternate
                : combined ? Section::combined : Section::principal);
        }
        if (options.mood == Mood::pastoral)
        {
            auto id = noNote;
            if (notesEnter && alternate) id = *std::next(active.rbegin(), 3)->second.begin();
            else if (!notesEnter && previousWind != noNote && notes[previousWind].end > start)
                id = previousWind;
            if (id != noNote)
            {
                if (id == previousWind) windHarmony.back().end = end;
                else windHarmony.push_back({start, end, notes[id].pitch, notes[id].velocity});
            }
            previousWind = id;
        }

        auto featureId = noNote;
        if (options.mood == Mood::pastoral && active.size() == 1
            && (notesEnter || previousFeature == lead))
        {
            // Only new solo attacks change colour. A chord releasing one
            // voice at a time must not turn its last held note into a solo.
            featureId = lead;
            ids.fill(noNote);
        }
        if (options.mood == Mood::processional)
        {
            if (notesEnter && active.size() >= 5)
                featureId = *std::next(active.begin())->second.begin();
            else if (!notesEnter && previousFeature != noNote && notes[previousFeature].end > start)
                featureId = previousFeature;
        }
        if (!notesEnter)
            for (auto& id : ids)
                if (id == featureId || id == previousWind) id = noNote;
        if (featureId != noNote)
        {
            const auto& n = notes[featureId];
            if (previousFeature == featureId) feature.back().end = end;
            else feature.push_back({start, end, n.pitch, n.velocity});
        }
        previousFeature = featureId;
        Pitches pitches {};
        if (adaptive && !keptVoices && active.size() > 1 && ids[0] != noNote && ids[3] != noNote)
        {
            if (piano && active.size() >= 4)
                ids[2] = *std::next(active.rbegin(), 2)->second.begin();
            else if (!piano && active.size() >= 3)
                chooseInner(ids, active, notes, options.mood);
            pitches = voiceChord(ids, previousIds, lines, notes, palette, options.mood);
        }
        else
        {
            for (std::size_t j = 0; j < ids.size(); ++j)
                if (ids[j] != noNote)
                    pitches[j] = adaptive && keptVoices ? lines[j].back().pitch : notes[ids[j]].pitch;
        }
        for (std::size_t j = 0; j < ids.size(); ++j)
        {
            const auto id = ids[j];
            if (id == noNote) continue;
            auto& line = lines[j];
            if (id == previousIds[j] && line.back().pitch == pitches[j]) line.back().end = end;
            else line.push_back({start, end, pitches[j], notes[id].velocity});
        }
        previousIds = ids;
        if (options.counter) counter.add(active, notes, start, end, adaptive ? &pitches : nullptr);
    }

    std::vector<Part> parts;
    for (auto a = palette.begin; a != palette.end; ++a)
    {
        const auto& line = lines[static_cast<std::size_t>(a->voice)];
        if (line.empty() || (a->doubling && !options.doubling)) continue;
        Part part {a->voice, a->instrument, a->octave, a->velocity, a->doubling, line};
        const bool brass = options.mood == Mood::processional;
        if (piano && part.voice != V::counter && (brass || part.voice < V::bass))
        {
            constexpr std::array<std::size_t, 6> strings {violin, secondViolin, viola, doubleBass, cello, cello};
            const auto destination = brass ? strings[static_cast<std::size_t>(part.voice)] : std::size_t{flute};
            Part change {part.voice, destination, 0, part.velocityOffset, false, {}, true};
            part.notes.clear();
            for (const auto& n : line)
            {
                const auto at = colour.find(n.start);
                if (at == colour.end() || at->second != Section::alternate) part.notes.push_back(n);
                if (at != colour.end() && at->second != Section::principal && !part.doubling)
                    change.notes.push_back(n);
            }
            if (!change.notes.empty()) parts.push_back(std::move(change));
            if (part.notes.empty()) continue;
        }
        if (piano && part.doubling)
        {
            // Reinforce the ensemble, leaving exposed statements unaccompanied.
            const auto& bass = lines[static_cast<std::size_t>(V::bass)];
            auto sounding = bass.begin();
            std::vector<Note> reinforcement;
            for (const auto& n : part.notes)
            {
                while (sounding != bass.end() && sounding->end <= n.start) ++sounding;
                if (sounding == bass.end() || sounding->start > n.start) continue;
                if (a->instrument == horn && n.pitch > 74) continue;
                reinforcement.push_back(n);
            }
            if (reinforcement.empty()) continue;
            part.notes = std::move(reinforcement);
        }
        // Counter pitches were chosen directly in the destination register.
        if (part.voice == V::counter) part.octave = 0;
        parts.push_back(std::move(part));
    }
    if (!windHarmony.empty())
        parts.push_back({V::bass, clarinet, 0, -10, false, std::move(windHarmony), true});
    return parts;
}
}
