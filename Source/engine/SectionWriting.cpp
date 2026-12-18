#include "SectionWriting.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <tuple>

namespace khord::orchestration
{
namespace
{
// One lane per section. The last pitched channel is reserved for an optional answer.
enum Desk { trumpet, horn, trombone, lowSolo, first, second, viola, cello, bass, flute,
            oboe, clarinet, bassoon, contra, answer, count };
constexpr std::array<std::size_t, count> patches {6,7,14,15,0,1,2,3,4,12,8,11,10,16,9};
constexpr std::array<int, count> players {3,4,3,1,3,3,2,2,1,3,3,2,2,1,1};
using Chord = std::vector<Note>; // Sounding notes in ascending order.

// With a simple progression there is no independent piano figuration to
// protect. Use the joint voice-leading search before assigning sections.
bool blockProgression(const Chord& sorted)
{
    int groups = 0;
    for (std::size_t i = 0; i < sorted.size();)
    {
        const auto& firstNote = sorted[i];
        const auto begin = i;
        do
        {
            if (sorted[i].end != firstNote.end) return false;
            ++i;
        } while (i < sorted.size() && sorted[i].start == firstNote.start);
        if (i-begin < 3 || i-begin > 4 || (i < sorted.size() && sorted[i].start < firstNote.end))
            return false;
        ++groups;
    }
    return groups > 1;
}

struct Score
{
    explicit Score(Options options) : doubleParts(options.doubling)
    {
        if (options.mood == Mood::lyric) instrumentsByDesk[lowSolo] = 17; // Bass clarinet instead of low brass.
    }
    std::array<std::size_t, count> instrumentsByDesk = patches;
    bool doubleParts;
    std::array<std::vector<Note>, count> lines;
    int tick = 0;

    // At capacity omit the new part rather than interrupt another pitch.
    // A repeated attack on a desk ends the previous instance of that pitch.
    void play(Desk desk, Note n, int offset = 0, int shift = 0, bool layer = false)
    {
        if (n.start != tick || (layer && !doubleParts)) return;
        const auto& range = instruments[instrumentsByDesk[desk]];
        n.pitch += shift;
        if (layer && (n.pitch < range.low || n.pitch > range.high)) return;
        while (n.pitch < range.low) n.pitch += 12;
        while (n.pitch > range.high) n.pitch -= 12;
        auto& line = lines[desk];
        auto& held = sounding[desk];
        held.erase(std::remove_if(held.begin(), held.end(), [&](auto id) { return line[id].end <= tick; }),
                   held.end());
        const auto same = std::find_if(held.begin(), held.end(), [&](auto id) { return line[id].pitch == n.pitch; });
        if (same != held.end())
        {
            if (line[*same].start == tick || layer) return;
            line[*same].end = tick;
            held.erase(same);
        }
        if (held.size() >= static_cast<std::size_t>(players[desk])) return;
        n.velocity = std::clamp(n.velocity + offset, 1, 127);
        held.push_back(line.size());
        line.push_back(n);
    }
    std::array<std::vector<std::size_t>, count> sounding;
};

void lyric(Score& score, const Chord& chord, int quarter)
{
    const auto& top = chord.back();
    const auto& low = chord.front();
    const auto size = chord.size();
    if (size == 1)
    {
        score.play(horn, top);
        return;
    }
    // A sustained upper octave floats independently above moving reeds.
    const auto& next = chord[size-2];
    if (size >= 4 && top.pitch >= 76 && top.pitch - next.pitch == 12
        && std::abs(top.end - next.end) <= quarter / 8
        && top.end - top.start >= quarter - quarter / 8 && top.velocity <= low.velocity + 10)
    {
        score.play(first, top, -8);
        score.play(second, next, -10);
        score.play(lowSolo, low, -4); // Lyric bass clarinet
        for (std::size_t i = 1; i + 2 < size; ++i) score.play(clarinet, chord[i], -6);
        return;
    }
    // A long pedal frees both bassoons to support an oboe and flute choir.
    if (size >= 3 && low.end - low.start >= 2 * quarter - quarter / 8)
    {
        score.play(low.pitch < 41 ? contra : horn, low, -7);
        score.play(oboe, top, -4);
        for (std::size_t i = 1; i + 1 < size; ++i) score.play(bassoon, chord[i], -5);
        for (std::size_t i = size; i-- > 1;) score.play(flute, chord[i], -11, 0, true);
        return;
    }
    score.play(bassoon, low);
    if (size >= 5 && top.pitch >= 72 && chord[size-4].pitch == top.pitch - 12)
    {
        for (std::size_t i = size-3; i < size; ++i) score.play(flute, chord[i], -7);
        score.play(clarinet, chord[size-4], -10);
    }
    else
    {
        score.play(oboe, top, -5);
        for (std::size_t i = size-1; i-- > 1;) score.play(clarinet, chord[i], -7);
    }
}

enum class Texture { call, strings, reeds, tutti };

struct Symphony
{
    Texture texture = Texture::call;
    int lastEnd = 0;
    // Relate colour changes to the solo register of this phrase. A small
    // transposition should not make an entire section disappear. Physical
    // instrument ranges stay absolute.
    int highestSolo = -1, lowestSolo = 128, registerShift = 0;
    bool opening = true;
    bool exposedOctaves = false;
    bool brassReturn = false;
    bool finale = false;

    void write(Score& score, const Chord& c, int quarter)
    {
        const auto& top = c.back();
        const auto& low = c.front();
        const auto size = c.size();
        const bool octave = size >= 3 && c[1].pitch == low.pitch + 12;
        if (score.tick - lastEnd >= quarter)
        {
            texture = Texture::call;
            exposedOctaves = brassReturn = finale = false;
            opening = true;
            highestSolo = -1;
            lowestSolo = 128;
            registerShift = 0;
        }
        for (const auto& n : c) lastEnd = std::max(lastEnd, n.end);
        if (size == 1)
        {
            if (opening)
            {
                highestSolo = std::max(highestSolo, top.pitch);
                lowestSolo = std::min(lowestSolo, top.pitch);
                if (highestSolo - lowestSolo >= 7)
                    registerShift = std::clamp((highestSolo + lowestSolo) / 2 - 71, -3, 3);
            }
            score.play(trumpet, top);
            return;
        }

        opening = false;
        const int floor = low.pitch - registerShift;
        const int peak = top.pitch - registerShift;
        // A deep sustained octave changes the foreground. Increasing density,
        // a higher bass or a strong accent can bring the full ensemble back.
        if (octave && floor < 36 && low.end - low.start > quarter && texture != Texture::strings)
            texture = Texture::strings;
        else if (size >= 5 && top.velocity >= 108)
            texture = Texture::tutti;
        else if (texture != Texture::call && size >= 6 && floor >= 43
                 && c[size-4].pitch - registerShift >= 65 && std::abs(low.end - top.end) <= quarter / 8)
            texture = Texture::tutti;
        else if (texture == Texture::strings
                 && (size >= 6 || (octave && floor >= 34 && low.end - low.start > quarter)))
            texture = Texture::reeds;
        else if (texture == Texture::call && size >= 6)
            texture = Texture::tutti;

        const std::size_t split = (octave && size >= 4) || (size >= 5 && c[1].pitch < 56) ? 2 : 1;
        const bool full = texture == Texture::tutti;
        const bool octaveCall = size == 2 && top.pitch - low.pitch == 12;
        // A bare octave call can signal a return of brass. Leave its upper
        // register free for winds and strings when the low brass descends.
        if (!full) exposedOctaves = brassReturn = finale = false;
        if (full && octaveCall) exposedOctaves = true;
        if (exposedOctaves && size >= 5 && peak <= 72) brassReturn = true;
        if (brassReturn && floor < 36 && c[split].pitch - registerShift < 60) finale = true;
        const bool chorale = brassReturn && !finale;
        if (texture == Texture::call || chorale || (full && octaveCall))
        {
            if (octaveCall)
            {
                score.play(trumpet, top);
                score.play(trombone, low, -5);
                return;
            }
            score.play(lowSolo, low, -6);
            if (split == 2) score.play(trombone, c[1], -5);
            for (std::size_t i = size; i-- > split;)
            {
                score.play(trumpet, c[i], i == size-1 ? 0 : -9);
                if (c[i].pitch <= 74)
                    score.play(horn, c[i], -10, chorale && c[i].pitch > 67 ? -12 : 0, true);
            }
            score.play(horn, top, -13, -12, true);
            if (split == 2 && size == 4) score.play(horn, c[1], -14, 0, true);
            if (chorale)
            {
                score.play(trombone, c[split], -12, 0, true);
                score.play(contra, low, -12, 0, true);
                if (split == 2) score.play(bassoon, c[1], -9, 0, true);
            }
            return;
        }

        // A thinner answer following a full chord goes to winds over
        // double bass. A strong accent keeps the strings in the foreground.
        const bool windAnswer = full && !finale && octave && size == 5
            && floor >= 36 && top.velocity < 100 && score.doubleParts;
        const bool high = peak >= 76;
        const bool expanded = finale || (full && floor >= 36 && size >= 6);
        score.play(bass, low, -5);
        // Crown the final return with an octave of winds above divided
        // strings. The brass keep the written octave to retain definition.
        if (finale && size >= 5 && split == 2 && score.doubleParts)
        {
            score.play(cello, c[1], -4);
            score.play(viola, c[split], -4);
            score.play(contra, low, -12, 0, true);
            score.play(lowSolo, low, -10, 0, true);
            score.play(trombone, c[1], -9, 0, true);
            score.play(trombone, c[split], -10, 0, true);
            score.play(bassoon, c[1], -9, 0, true);
            score.play(bassoon, c[split], -11, 0, true);
            score.play(horn, c[split], -9, 0, true);
            for (std::size_t i = size; i-- > split && size-i <= 3;)
            {
                score.play(second, c[i], -5);
                score.play(first, c[i], -6, 12, true);
                score.play(trumpet, c[i], -12, 0, true);
                score.play(horn, c[i], -13, c[i].pitch >= 68 ? -12 : 0, true);
                score.play(oboe, c[i], -12, 12, true);
                score.play(flute, c[i], -13, 12, true);
                if (size-i != 2) score.play(clarinet, c[i], -11, 12, true);
            }
            return;
        }
        if (!windAnswer)
        {
            if (split == 2) score.play(cello, c[1], -4);
            else score.play(cello, low, -9, 12, true);
            score.play(first, top);
            for (std::size_t i = split; i + 1 < size; ++i)
            {
                const bool underMelody = full && size > 4 ? i > split : c[i].pitch == top.pitch - 12;
                score.play(underMelody && c[i].pitch >= 55 ? second : viola, c[i], -5);
            }
        }
        if (texture == Texture::strings) return;
        if (!full && size == 5 && split == 2 && c[split].pitch == top.pitch - 12
            && c[split+1].end - c[split+1].start > quarter)
            score.play(horn, c[split+1], -12, 0, true);

        // Interlock reeds with the strings. A high chord admits a third oboe.
        if (full && !expanded && !windAnswer && size >= 6)
        {
            score.play(oboe, c[size-2], -9, 0, true);
            score.play(clarinet, top, -10, 0, true);
            score.play(clarinet, c[size-3], -11, 0, true);
        }
        else
        {
            if (!full && size <= 5)
            {
                score.play(oboe, top, -9, 0, true);
                score.play(oboe, c[split], -10, 0, true);
            }
            else
                for (std::size_t i = size; i-- > split && size-i <= (full ? 3u : 2u);)
                    score.play(oboe, c[i], -9, 0, true);
            score.play(clarinet, c[split], -10, 0, true);
            if (full || size == 4 || (size == 5 && top.pitch - c[split].pitch == 12)) score.play(clarinet, top, -10, 0, true);
            else if (size > split + 1) score.play(clarinet, c[split+1], -11, 0, true);
        }
        if (floor < 36 || full) score.play(contra, low, -12, 0, true);
        if (split == 2) score.play(bassoon, c[1], -10, 0, true);
        if (floor >= 36) score.play(bassoon, low, -9, 0, true);
        else score.play(bassoon, c[split], -11, 0, true);
        if (!full) return;

        if (expanded || high || (windAnswer && peak >= 74))
            for (std::size_t i = size; i-- > split && size-i <= 2;)
                score.play(flute, c[i], -12, expanded && high && !finale ? 12 : 0, true);
        if (expanded && high && size >= 5)
            score.play(flute, c[size-3], -14, 12, true);
        if (windAnswer) return;
        if (full && !expanded && octave && size == 4 && top.pitch - c[split].pitch == 12)
        {
            // An octave frame leaves room for viola and horn beneath it.
            score.play(viola, c[split], -10, -12, true);
            score.play(horn, c[split], -12, -12, true);
        }
        if (expanded && split == 2) score.play(horn, c[1], -12, 0, true);
        if (expanded || size < 6) score.play(horn, c[split], -13, 0, true);
        if (expanded || top.velocity >= 100)
        {
            score.play(trumpet, top, -10, finale && high ? -12 : 0, true);
            score.play(trumpet, c[std::min(split+1, size-1)], -14, 0, true);
            if (finale)
            {
                score.play(lowSolo, low, -11, 0, true);
                if (split == 2) score.play(trombone, c[1], -12, 0, true);
                score.play(trombone, c[split], -14, 0, true);
                score.play(horn, top, -13, -12, true);
            if (split == 2 && size == 4) score.play(horn, c[1], -14, 0, true);
                score.play(first, top, -9, 12, true);
            }
        }
    }
};
}

std::vector<Part> arrangeSections(const std::vector<Note>& notes, int quarter, Options options)
{
    Chord sorted;
    for (const auto& n : notes)
        if (n.start >= 0 && n.end > n.start && n.end <= maxTick && n.pitch >= 0 && n.pitch <= 127
            && n.velocity > 0 && n.velocity <= 127) sorted.push_back(n);
    const auto byAttack = [](const auto& a, const auto& b)
    {
        return std::tie(a.start, a.pitch, a.end, a.velocity) < std::tie(b.start, b.pitch, b.end, b.velocity);
    };
    std::sort(sorted.begin(), sorted.end(), byAttack);
    const bool blocks = blockProgression(sorted);
    if (blocks)
    {
        const auto spacing = options.mood == Mood::lyric ? Mood::chamber : Mood::expansive;
        const auto voiced = arrange(sorted, quarter, {spacing, false, false});
        sorted.clear();
        for (const auto& part : voiced)
            sorted.insert(sorted.end(), part.notes.begin(), part.notes.end());
        std::sort(sorted.begin(), sorted.end(), byAttack);
    }
    Score score(options);
    Symphony symphony;
    std::map<int, Note> active;
    Chord chord;
    for (std::size_t i = 0; i < sorted.size();)
    {
        score.tick = sorted[i].start;
        // Treat a small roll as one attack. A release or a repeated
        // key ends the group, even inside the tolerance.
        int limit = score.tick + quarter / 16;
        for (auto it = active.begin(); it != active.end();)
            if (it->second.end <= score.tick) it = active.erase(it);
            else
            {
                limit = std::min(limit, it->second.end - 1);
                ++it;
            }
        do
        {
            auto n = sorted[i++];
            n.start = score.tick;
            limit = std::min(limit, n.end - 1);
            active[n.pitch] = n;
            if (i < sorted.size() && sorted[i].start > score.tick)
            {
                const auto prior = active.find(sorted[i].pitch);
                if (prior != active.end() && prior->second.start == score.tick) break;
            }
        } while (i < sorted.size() && sorted[i].start <= limit);
        chord.clear();
        for (const auto& entry : active) chord.push_back(entry.second);
        if (options.mood == Mood::lyric) lyric(score, chord, quarter);
        else
        {
            if (blocks)
            {
                const int strength = chord.back().velocity;
                symphony.texture = strength >= 100 ? Texture::tutti
                    : strength >= 80 ? Texture::reeds : Texture::strings;
            }
            symphony.write(score, chord, quarter);
        }
    }
    if (options.counter)
    {
        const auto base = options.mood == Mood::lyric ? Mood::pastoral : Mood::processional;
        for (const auto& part : arrange(notes, quarter, {base, false, true}))
            if (part.voice == Voice::counter)
                for (auto n : part.notes)
                {
                    score.tick = n.start;
                    score.play(answer, n, part.velocityOffset);
                }
    }
    // Separate full-beat wind and brass attacks in the processional style.
    // Leave short articulations, string pedals and longer ties intact.
    if (options.mood == Mood::symphonic)
        for (int d = 0; d < answer; ++d)
            if (d < first || d > bass)
                for (auto& n : score.lines[d])
                    if (n.end - n.start == quarter) n.end -= quarter / 6;
    std::vector<Part> parts;
    for (int d = 0; d < count; ++d)
        if (!score.lines[d].empty())
            parts.push_back({d == answer ? Voice::counter : Voice::melody, score.instrumentsByDesk[d], 0, 0, false,
                             std::move(score.lines[d]), false, d});
    return parts;
}
}
