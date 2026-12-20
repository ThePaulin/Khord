#include "SectionWriting.h"
#include "MoodPlanner.h"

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
    std::array<int, count> capacity = players;
    bool doubleParts;
    std::array<std::vector<Note>, count> lines;
    int tick = 0;

    // At capacity omit the new part rather than interrupt another pitch.
    // A repeated attack on a desk ends the previous instance of that pitch.
    bool play(Desk desk, Note n, int offset = 0, int shift = 0, bool layer = false)
    {
        if (n.start != tick || (layer && !doubleParts)) return false;
        const auto& range = instruments[instrumentsByDesk[desk]];
        n.pitch += shift;
        if (layer && (n.pitch < range.low || n.pitch > range.high)) return false;
        while (n.pitch < range.low) n.pitch += 12;
        while (n.pitch > range.high) n.pitch -= 12;
        auto& line = lines[desk];
        auto& held = sounding[desk];
        held.erase(std::remove_if(held.begin(), held.end(), [&](auto id) { return line[id].end <= tick; }),
                   held.end());
        const auto same = std::find_if(held.begin(), held.end(), [&](auto id) { return line[id].pitch == n.pitch; });
        if (same != held.end())
        {
            if (line[*same].start == tick || layer) return false;
            line[*same].end = tick;
            held.erase(same);
        }
        if (held.size() >= static_cast<std::size_t>(capacity[desk])) return false;
        n.velocity = std::clamp(n.velocity + offset, 1, 127);
        held.push_back(line.size());
        line.push_back(n);
        return true;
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

// A moving window of bass attacks distinguishes a repeated pedal from a
// moving bass line, even when the right hand supplies many more attacks.
struct Adaptive
{
    static constexpr Desk bassReed = trumpet;
    static constexpr Desk harp = trombone;
    bool reedSolo = false, sustained = false;

    void prepare(Score& score, const Chord& notes, int quarter)
    {
        // A fixed MIDI program per track means selecting the soloist once.
        // Prefer a singing reed when a pedal dominates the lower register.
        std::array<int, 50> counts {};
        int lows = 0, longNotes = 0;
        for (const auto& n : notes)
        {
            if (n.end - n.start >= 2 * quarter) ++longNotes;
            if (n.pitch < 50)
            {
                ++counts[n.pitch];
                ++lows;
            }
        }
        sustained = longNotes * 2 > static_cast<int>(notes.size());
        reedSolo = !sustained && lows >= 8 && *std::max_element(counts.begin(), counts.end()) * 2 > lows
            && lows * 6 >= static_cast<int>(notes.size());
        score.instrumentsByDesk[bassReed] = 17;
        if (!sustained) score.instrumentsByDesk[harp] = 5;
        if (reedSolo) score.instrumentsByDesk[lowSolo] = 18;
        score.capacity[bassReed] = 1;
        if (!sustained) score.capacity[harp] = 6;
        score.capacity[bass] = 2;
    }

    struct Attack { int tick, pitch; };
    std::array<Attack, 16> recent {};
    int cursor = 0, filled = 0;

    // Follow new attacks independently of held accompaniment. A leap or
    // repeated pulse can change the colour without splitting a scalar line.
    int lastTick = -1, peak = 0, floorPitch = 0, width = 0, pulse = 0;
    bool windCall = false, windLead = false;

    bool gesture(Score& score, const Chord& chord, int quarter, int nextGap, bool nextChord)
    {
        const int gap = lastTick < 0 ? quarter : score.tick - lastTick;
        const int previous = peak, previousWidth = width;
        lastTick = score.tick;
        width = 0;
        int bottom = 128;
        bool newSustain = false;
        for (const auto& n : chord)
        {
            if (n.start != score.tick) continue;
            if ((n.end - n.start) * 2 > quarter) newSustain = true;
            else
            {
                bottom = std::min(bottom, n.pitch);
                peak = n.pitch;
                ++width;
            }
        }
        const int leap = peak - previous;
        const bool sameBass = bottom == floorPitch;
        floorPitch = bottom;
        const bool linked = gap * 2 <= quarter;
        const bool rapid = std::min(gap, nextGap) * 3 <= quarter;
        if (!linked || !previousWidth)
        {
            windCall = windLead = false;
            pulse = 0;
        }
        if (!width || bottom < 50 || (chord.front().pitch < 50 && width == 1) || width > 4
            || peak - bottom >= 12)
        {
            width = 0;
            return false;
        }
        // Let the normal writer place a newly sustained voice, but remember
        // the contour of the short notes that started with it.
        if (newSustain)
        {
            pulse = 0;
            windCall = false;
            return false;
        }
        const bool repeated = linked && previousWidth == width && leap == 0;
        pulse = repeated && sameBass ? pulse + 1 : 0;
        const bool echo = linked && windCall && leap <= -7;
        windCall = width >= 2 && peak >= 77 && bottom >= 65
            && ((!rapid && linked && previousWidth >= 2 && leap >= 7) ||
                (previousWidth == 1 && gap * 5 <= quarter && std::abs(leap) <= 4));
        if (windCall || (echo && bottom >= 58))
        {
            for (const auto& n : chord)
            {
                if (n.start != score.tick) continue;
                score.play(n.pitch == bottom ? clarinet : oboe, n, echo ? -7 : -2);
                if (windCall && !sustained) score.play(harp, n, -11, 0, true);
            }
            return true;
        }
        if (!rapid || (width == 1 && !nextChord &&
                       previousWidth <= 1 && std::min(gap, nextGap) * 5 > quarter))
        {
            pulse = 0;
            return false;
        }

        // Light pickup into a chord. Let the flute release before the reeds enter.
        if (width == 1 && nextChord && peak >= 76 && nextGap * 5 <= quarter && gap * 3 > quarter)
        {
            score.play(flute, *std::find_if(chord.begin(), chord.end(),
                [&](const Note& n) { return n.start == score.tick; }));
            return true;
        }
        if (pulse == 2 || (linked && previousWidth && leap >= 7))
            windLead = !windLead;
        const bool punch = width > 1 && peak <= 75 && repeated;
        for (const auto& n : chord)
        {
            if (n.start != score.tick) continue;
            if (width == 1 && linked && previousWidth > 1 && leap <= -7 && peak <= 76)
            {
                score.play(cello, n, -3);
                score.play(horn, n, -9, 0, true);
            }
            else if (punch)
            {
                score.play(horn, n, -5);
                score.play(n.pitch == bottom ? cello : second, n, -9, 0, true);
            }
            else if (n.pitch == peak)
            {
                const Desk wind = peak >= 72 ? flute : clarinet;
                const Desk string = peak >= 55 ? first : viola;
                score.play(windLead ? wind : string, n, -1);
                if (width > 1 || n.velocity >= 100)
                    score.play(windLead ? string : wind, n, -8, 0, true);
            }
            else
            {
                const Desk strings = n.pitch < 55 ? cello : n.pitch < 62 && n.pitch == bottom ? viola : second;
                const Desk winds = n.pitch < 60 ? horn : n.pitch == bottom ? clarinet : oboe;
                score.play(windLead ? winds : strings, n, -6);
                if (!windLead || n.velocity >= 90)
                    score.play(windLead ? strings : winds, n, -11, 0, true);
            }
        }
        return true;
    }

    void write(Score& score, const Chord& chord, int quarter, int nextGap, bool nextChord)
    {
        const auto& low = chord.front();
        const auto& top = chord.back();
        const auto size = chord.size();
        const int tick = score.tick;
        if (low.start == tick && low.pitch < 53)
        {
            recent[cursor] = {tick, low.pitch};
            cursor = (cursor + 1) % static_cast<int>(recent.size());
            filled = std::min(filled + 1, static_cast<int>(recent.size()));
        }
        int repeats = 0, attacks = 0;
        for (int j = 0; j < filled; ++j)
            if (tick - recent[j].tick <= 8 * quarter)
            {
                ++attacks;
                if (recent[j].pitch == low.pitch) ++repeats;
            }
        const bool pedal = repeats >= 3 && repeats * 4 >= attacks * 3;
        if (pedal && reedSolo) width = 0;
        else if (gesture(score, chord, quarter, nextGap, nextChord)) return;
        const bool quick = (top.end - top.start) * 2 <= quarter;
        const bool octave = size == 2 && top.pitch - low.pitch == 12;
        const bool strong = top.velocity >= 100;
        // Slow block writing permits long wind and brass sonorities.
        // Leave the lowest octave open, then fill the middle in horns.
        if (sustained && size >= 3)
        {
            score.play(lowSolo, low, -6);
            score.play(bass, low, -9, 0, true);
            score.play(contra, low, -12, 0, true);
            for (std::size_t i = 1; i < size; ++i)
            {
                const auto& n = chord[i];
                score.play(i <= 2 ? trombone : n.pitch <= 76 ? horn : first, n, -6);
                score.play(n.pitch < 58 ? bassoon : clarinet, n, -11, 0, true);
                if (i <= 2 && n.pitch >= 50) score.play(horn, n, -10, 0, true);
            }
            return;
        }
        if (pedal && reedSolo)
        {
            // Keep the ostinato on one desk as the voices above it change.
            score.play(cello, low, -5);
            if (size >= 5) score.play(bass, low, -11, 0, true);
            for (std::size_t i = 1; i < size; ++i)
            {
                const auto& n = chord[i];
                if (n.pitch < 57)
                {
                    score.play(bassoon, n, -6);
                    if (n.end - n.start > quarter) score.play(viola, n, -9, 0, true);
                }
                else if (size <= 3 && n.pitch <= 76)
                    score.play(i+1 == size ? lowSolo : clarinet, n, -3);
                else
                {
                    score.play(i+1 == size ? first : n.pitch < 60 ? viola : second, n, -4);
                    if (i+1 == size) score.play(flute, n, -10, 0, true);
                    else if (n.pitch >= 60) score.play(clarinet, n, -12, 0, true);
                }
            }
            return;
        }

        // Octave runs belong to a single gesture. Reinforce the lower
        // octave in reeds instead of forcing a trumpet into its low register.
        if (octave || size == 1)
        {
            for (const auto& n : chord)
            {
                if (n.pitch < 50)
                {
                    score.play(bass, n, -4);
                    score.play(bassReed, n, -7, 0, true);
                    if (!quick || octave || strong)
                    {
                        score.play(cello, n, -5, 0, true);
                        score.play(bassoon, n, -6, 0, true);
                    }
                }
                else if (n.pitch < 64)
                {
                    score.play(n.pitch < 60 ? bassoon : clarinet, n, -3);
                    if (octave || strong) score.play(viola, n, -8, 0, true);
                    if (octave && n.pitch < 60)
                    {
                        score.play(clarinet, n, -9, 0, true);
                        score.play(cello, n, -7, 0, true);
                    }
                }
                else
                {
                    score.play(n.pitch >= 79 ? flute : clarinet, n);
                    score.play(oboe, n, -8, 0, true);
                    if (n.pitch >= 79) score.play(clarinet, n, -9, 0, true);
                    if (strong || octave) score.play(first, n, -9, 0, true);
                    if (strong) score.play(second, n, -10, 0, true);
                }
            }
            return;
        }

        // Separate a pulsing low accompaniment from its longer melody.
        std::size_t bottom = 0;
        while (bottom < size && chord[bottom].pitch < 50) ++bottom;
        if (bottom >= 2 && low.pitch < 43)
        {
            score.play(bass, low, -4);
            score.play(contra, low, -8, 0, true);
            for (std::size_t i = 1; i < bottom; ++i)
            {
                const auto& n = chord[i];
                score.play(cello, n, -3);
                score.play(bassoon, n, -8, 0, true);
                if (i == 1 && bottom >= 3) score.play(bass, n, -10, 0, true);
            }
            if (!sustained && (size >= 5 || strong))
                for (std::size_t i = 0; i < bottom; ++i) score.play(harp, chord[i], -14, 0, true);
            if (size == bottom + 1 && top.pitch <= 67)
            {
                score.play(lowSolo, top, -3);
                return;
            }
            for (std::size_t i = bottom; i < size; ++i)
            {
                const auto& n = chord[i];
                const int shift = top.pitch >= 84 && n.pitch >= 72 ? -12 : 0;
                score.play(i+1 == size ? first : second, n, -3, shift);
                if (i == bottom)
                {
                    score.play(viola, n, -8, n.pitch >= 60 ? -12 : 0, true);
                    score.play(horn, n, -10, n.pitch >= 67 ? -12 : 0, true);
                }
                score.play(n.pitch + shift >= 70 ? oboe : clarinet, n, -10, shift, true);
                if (i+1 == size) score.play(flute, n, -12, 0, true);
                if (!sustained && size >= bottom+3) score.play(harp, n, -12, shift, true);
            }
            return;
        }

        // Close, middle-register pads sit well on divided strings. Let
        // a moving top line shine through an octave above when possible.
        if (size >= 3 && size <= 4 && low.pitch >= 55 && top.pitch < 79 && !strong)
        {
            score.play(first, top, -3);
            for (std::size_t i = 0; i+1 < size; ++i)
                score.play(i == 0 && size == 4 ? viola : second, chord[i], -5);
            score.play(flute, top, -12, 12, true);
            return;
        }

        // Sustained chords favour blended strings and horns. For a mobile
        // texture interlock pairs of reeds and reserve flute for the top.
        const bool held = top.end - top.start >= quarter * 2;
        for (std::size_t i = 0; i < size; ++i)
        {
            const auto& n = chord[i];
            if (n.pitch < 49)
            {
                score.play(cello, n, -4);
                score.play(bassoon, n, -7, 0, true);
                if (strong || held) score.play(bass, n, -10, 0, true);
            }
            else if (held)
            {
                score.play(n.pitch <= 72 ? horn : first, n, -5);
                score.play(n.pitch < 60 ? viola : clarinet, n, -9, 0, true);
            }
            else if (i+1 == size)
            {
                score.play(oboe, n);
                score.play(n.pitch >= 75 ? flute : clarinet, n, -10, 0, true);
                if (strong || (quick && size < 5)) score.play(first, n, -9, 0, true);
            }
            else
            {
                score.play(i % 2 == 0 && n.pitch <= 68 ? bassoon : clarinet, n, -6);
                if (strong || (quick && size < 5)) score.play(n.pitch < 65 ? viola : second, n, -11, 0, true);
            }
        }
    }
};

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
    const bool blocks = blockProgression(sorted) && (options.mood != Mood::adaptive ||
        std::any_of(sorted.begin(), sorted.end(), [quarter](const Note& n)
        {
            return (n.end - n.start) * 2 > quarter;
        }));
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
    Adaptive adaptive;
    if (options.mood == Mood::adaptive) adaptive.prepare(score, sorted, quarter);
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
        if (options.mood == Mood::adaptive) adaptive.write(score, chord, quarter,
            i < sorted.size() ? sorted[i].start - score.tick : quarter,
            i + 1 < sorted.size() && sorted[i].start == sorted[i+1].start);
        else if (options.mood == Mood::lyric) lyric(score, chord, quarter);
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
std::vector<Part> realizePlan(const std::vector<Note>& input, int quarter, Options options, bool light,
                              const std::function<void(const PlacePlannerNote&)>& write)
{
    Score score({Mood::symphonic, options.doubling, options.counter});
    write([&](int desk, Note note, bool layer)
    {
        score.tick = note.start;
        return score.play(static_cast<Desk>(desk), note, 0, 0, layer);
    });
    if (options.counter)
        for (const auto& part : arrange(input, quarter, {light ? Mood::pastoral : Mood::processional, false, true}))
            if (part.voice == Voice::counter)
                for (auto note : part.notes)
                {
                    score.tick = note.start;
                    score.play(answer, note, part.velocityOffset);
                }
    std::vector<Part> parts;
    for (int d = 0; d < count; ++d)
        if (!score.lines[d].empty())
            parts.push_back({d == answer ? Voice::counter : Voice::melody, patches[d], 0, 0, false,
                             std::move(score.lines[d]), false, d});
    return parts;
}

}
