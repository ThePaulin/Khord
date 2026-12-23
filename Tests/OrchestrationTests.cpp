#include "engine/MoodPlanner.h"
#include "engine/Orchestration.h"
#include "TestSupport.h"

#include <algorithm>
#include <cstdlib>
#include <tuple>

using namespace khord::orchestration;

static void checkPlannerPreservesAttacks()
{
    const std::vector<Note> piano {
        {0,384,43,88}, {0,384,46,88}, {0,384,48,88}, {0,384,51,88}, {0,384,53,88}, {0,384,56,88},
        {192,576,58,88}, {192,576,60,88}, {192,576,63,88},
        {192,576,67,88}, {192,576,70,88}, {192,576,74,88}
    };
    const auto parts = planMood(piano, 384, {Mood::processional, false, false}, false);
    std::vector<std::pair<int, int>> expected, actual;
    for (const auto& note : piano)
        expected.emplace_back(note.start, note.pitch % 12);
    for (const auto& part : parts)
        for (const auto& note : part.notes)
            actual.emplace_back(note.start, note.pitch % 12);
    std::sort(expected.begin(), expected.end());
    std::sort(actual.begin(), actual.end());
    CHECK(actual == expected);
}

static void checkIndividualPlayers()
{
    std::vector<Note> source;
    for (int i = 0; i < 14; ++i) source.push_back({1, 901, 60 + i * 2, 90});
    source.push_back({193, 599, 85, 90}); // All players are still holding their notes.
    source.push_back({901, 1207, 81, 86});

    int omitted = 0;
    const auto score = planMood(source, 960, {Mood::airy, false, false, true}, false, &omitted);
    CHECK(score.size() == 14 && omitted == 1);
    CHECK(std::count_if(score.begin(), score.end(), [](const Part& p)
    {
        return p.instrument == 12 && p.notes.front().start == 1;
    }) >= 2);
    CHECK(std::count_if(score.begin(), score.end(), [](const Part& p)
    {
        return p.instrument == 0 && p.notes.front().start == 1;
    }) >= 2);

    const auto checkParts = [](const std::vector<Part>& parts)
    {
        CHECK(!parts.empty() && parts.size() <= 15);
        std::array<bool, 15> slots {};
        for (const auto& part : parts)
        {
            CHECK(part.player > 0 && part.sectionSlot >= 0 && part.sectionSlot < 15);
            CHECK(!slots[part.sectionSlot]);
            slots[part.sectionSlot] = true;
            int release = 0;
            for (const auto& note : part.notes)
            {
                const auto& instrument = instruments[part.instrument];
                CHECK(note.start >= release && note.end > note.start);
                CHECK(note.pitch >= instrument.low && note.pitch <= instrument.high);
                release = note.end;
            }
        }
    };
    checkParts(score);
    const auto identity = [](const Note& n) { return std::tuple{n.start, n.end, n.pitch % 12, n.velocity}; };
    std::vector<decltype(identity(source.front()))> expected, actual;
    for (const auto& n : source)
        if (n.start != 193) expected.push_back(identity(n));
    for (const auto& part : score)
        for (const auto& n : part.notes) actual.push_back(identity(n));
    std::sort(expected.begin(), expected.end());
    std::sort(actual.begin(), actual.end());
    CHECK(actual == expected);

    for (const int quarter : {96, 960})
        for (const bool chords : {false, true})
            checkParts(planMood(source, quarter, {Mood::full, true, true, true}, chords));
}

static void checkIndividualPlayerBalance()
{
    std::vector<Note> chords;
    for (int start = 0; start < 40 * 384; start += 384)
        for (int pitch : {48, 60, 64, 67})
            chords.push_back({start, start + 320, pitch, 85});

    const auto countByInstrument = [](const std::vector<Part>& parts)
    {
        std::array<int, instruments.size()> counts {};
        for (const auto& part : parts) counts[part.instrument] += static_cast<int>(part.notes.size());
        return counts;
    };
    int omitted = 0;
    const auto sections = countByInstrument(planMood(chords, 384, {Mood::bright, false, false}, false));
    const auto players = countByInstrument(planMood(chords, 384, {Mood::bright, false, false, true}, false, &omitted));
    CHECK(omitted == 0);
    // The previous player scorer assigned the entire passage to strings.
    for (std::size_t i = 0; i < instruments.size(); ++i)
        CHECK(std::abs(players[i] - sections[i]) <= 2);
}

static const Part& findVoice(const std::vector<Part>& parts, Voice voice, bool doubling = false)
{
    const auto part = std::find_if(parts.begin(), parts.end(), [&](const auto& item)
    {
        return item.voice == voice && item.doubling == doubling;
    });
    CHECK(part != parts.end());
    return *part;
}

static void checkConcertVoicings()
{
    // Dm9, G9, Cmaj9. The ninth stays on top and the fifth can be omitted.
    std::vector<Note> progression;
    int tick = 0;
    for (const auto& chord : {std::array{50,53,57,60,64}, {43,47,50,53,57}, {48,52,55,59,62}})
    {
        for (int p : chord) progression.push_back({tick, tick + 480, p, 90});
        tick += 480;
    }
    const auto jazz = arrange(progression, 480, {Mood::jazz, false, false});
    const auto& reed = findVoice(jazz, Voice::upper).notes;
    const auto& horn = findVoice(jazz, Voice::lower).notes;
    CHECK(reed.size() == 3 && horn.size() == 3);
    CHECK(reed[0].pitch == 60 && reed[1].pitch == 59 && reed[2].pitch == 59);
    CHECK(horn[0].pitch == 53 && horn[1].pitch == 53 && horn[2].pitch == 52);

    for (auto mood : {Mood::chamber, Mood::expansive, Mood::jazz})
    {
        const auto parts = arrange(progression, 480, {mood, true, true});
        for (int i = 0; i < 3; ++i)
        {
            const int top = findVoice(parts, Voice::melody).notes[i].pitch;
            const int low = findVoice(parts, Voice::lower).notes[i].pitch;
            CHECK(top % 12 == progression[5*i+4].pitch % 12);
            if (mood == Mood::chamber) CHECK(top - low < 12);
            if (mood == Mood::expansive) CHECK(top - low > 12);
        }
        for (const auto& part : parts)
            for (const auto& note : part.notes)
            {
                const auto& instrument = instruments[part.instrument];
                const int p = voicedPitch(part, note.pitch);
                CHECK(p >= instrument.low && p <= instrument.high);
                if (part.voice == Voice::counter)
                    for (const auto& main : parts)
                        if (!main.doubling && main.voice != Voice::counter)
                            CHECK(p != main.notes[note.start / 480].pitch);
            }

        // Exercise range folding and every transposition of a low cluster.
        for (int root = 0; root <= 116; ++root)
        {
            const auto score = arrange({{0,960,root,81}, {0,480,root+1,72},
                {0,480,root+4,88}, {0,480,root+11,90}}, 480, {mood,false,false});
            CHECK(score.size() == 4);
            int above = 128;
            for (const auto& part : score)
            {
                CHECK(part.notes.size() == 1);
                const auto& n = part.notes.front();
                CHECK(n.pitch == voicedPitch(part, n.pitch) && n.pitch < above);
                CHECK(n.end == (part.voice == Voice::bass ? 960 : 480));
                CHECK((n.pitch - root + 132) % 12 == (n.velocity == 81 ? 0 : n.velocity == 72 ? 1 : n.velocity == 88 ? 4 : 11));
                above = n.pitch;
            }
            CHECK(score[2].notes[0].pitch - above >= 7);
        }
    }
}

static void checkPianoColours()
{
    // An exposed theme, staggered right hand over moving bass, then an
    // octave-framed upper chord. No work title, meter or bar number required.
    const std::vector<Note> sketch {
        {0,480,53,90}, {480,960,51,90},
        {960,1200,53,90}, {965,1440,61,69}, {970,1440,65,69}, {975,1440,68,69},
        {1200,1440,58,90}, {1440,1920,51,90}, {1440,1920,67,70},
        {1440,1920,70,70}, {1440,1920,75,70}, {1440,1920,79,70}
    };
    const auto winds = arrange(sketch, 480, {Mood::pastoral, false, false});
    CHECK(winds.size() == 9);
    const auto& solo = findVoice(winds, Voice::feature);
    CHECK(instruments[solo.instrument].program == 60 && solo.notes.size() == 2);
    const auto& bass = findVoice(winds, Voice::bass);
    CHECK(instruments[bass.instrument].program == 70 && bass.notes.size() == 3);
    int flutes = 0, reeds = 0;
    for (const auto& part : winds)
    {
        if (part.voice == Voice::feature || part.instrument == bass.instrument) continue;
        CHECK(part.notes.size() == 1);
        const auto& n = part.notes.front();
        CHECK(n.start == (part.alternate ? 1440 : 960) && n.end == n.start + 480);
        if (instruments[part.instrument].program == 73) ++flutes;
        if (instruments[part.instrument].program == 71) ++reeds;
    }
    CHECK(flutes == 3 && reeds == 3);

    std::vector<Note> piano {{0,480,67,90}};
    for (int p : {43,55,58,62,67}) piano.push_back({480,960,p,90});
    for (int p : {30,42,56,63,68}) piano.push_back({960,1920,p,90});
    for (int p : {36,48,60,64,67,72}) piano.push_back({1920,2400,p,90});
    const auto brass = arrange(piano, 480, {Mood::processional,true,false});
    CHECK(brass.size() == 13);
    for (const auto& part : brass)
    {
        const auto& n = part.notes.front();
        if (part.alternate) CHECK(n.start == 960 && part.notes.size() == 2);
        else if (part.voice == Voice::melody && !part.doubling)
            CHECK(n.start == 0 && instruments[part.instrument].program == 56);
        else CHECK(n.start == 480);
        CHECK(part.notes.back().start == 1920);
    }
    const auto octaves = arrange({{0,480,36,90},{0,480,48,90},{0,480,60,90},{0,480,72,90}},
                                 480, {Mood::processional,false,false});
    for (const auto& part : octaves)
        CHECK(part.notes.front().pitch > 0 && part.notes.front().pitch % 12 == 0);
}

static void checkSections()
{
    // A held pedal keeps sounding under new upper attacks. The same
    // shape transposes without requiring a particular key, tempo or bar.
    for (int step : {-2, 0, 3})
    {
        const std::vector<Note> phrase {{17,137,53+step,82}, {137,497,50+step,84},
            {137,257,60+step,82}, {137,257,64+step,79}, {137,257,68+step,80},
            {257,497,61+step,84}, {257,497,65+step,82}, {257,497,70+step,81},
            {497,737,82+step,60}, {497,737,70+step,60}, {497,617,56+step,78},
            {497,617,61+step,76}, {497,617,65+step,77}};
        const auto parts = arrange(phrase,120,{Mood::lyric,true,false});
        auto has = [&](int program, int pitch, int start, int end)
        {
            for (const auto& part : parts)
                if (instruments[part.instrument].program == program)
                    for (const auto& n : part.notes)
                        if (n.pitch == pitch+step && n.start == start && n.end == end) return true;
            return false;
        };
        CHECK(has(60,53,17,137) && has(60,50,137,497));
        CHECK(has(68,68,137,257) && has(73,68,137,257));
        CHECK(has(70,61,257,497) && has(70,65,257,497));
        CHECK(has(40,82,497,737) && has(40,70,497,737));
        CHECK(has(71,56,497,617));
    }

    std::vector<Note> progression;
    for (int i = 0; i < 3; ++i)
        for (int p : {36,40,43,47}) progression.push_back({480*i,480*(i+1),p+i,65+20*i});
    const auto score = arrange(progression,480,{Mood::symphonic,true,false});
    bool strings = false, reeds = false, brass = false;
    for (const auto& part : score)
    {
        const auto& instrument = instruments[part.instrument];
        if (instrument.program == 40) strings |= part.notes.front().start == 0;
        if (instrument.program == 68) reeds |= part.notes.front().start == 480;
        if (instrument.program == 56) brass |= part.notes.front().start == 960;
        for (const auto& n : part.notes)
        {
            CHECK(n.pitch >= instrument.low && n.pitch <= instrument.high);
            const int degree = (n.pitch - n.start/480) % 12;
            CHECK(degree == 0 || degree == 4 || degree == 7 || degree == 11);
        }
    }
    CHECK(strings && reeds && brass);

    const std::vector<Note> call {{0,480,66,90},{480,960,42,90},{480,960,54,90},
        {480,960,57,90},{480,960,61,90},{480,960,66,90}};
    const auto response = arrange(call,480,{Mood::symphonic,true,false});
    CHECK(response.size() == 4);
    for (const auto& part : response)
    {
        const auto program = instruments[part.instrument].program;
        if (program == 60) CHECK(part.notes.size() == 4);
        if (program == 56) CHECK(part.notes.size() == 4 && part.notes.front().end == 400);
        else CHECK(part.notes.front().start == 480);
    }
    // The same low pedal and rise into a high chord should call in the
    // full winds after transposition, even with staggered hands and tails.
    for (int shift : {-2, 0, 2})
    {
        std::vector<Note> played {{0,480,65+shift,90},{480,960,77+shift,90}};
        for (int p : {30,42,57,63,69}) played.push_back({960,1920,p+shift,90});
        int delta = 0;
        for (int p : {43,55,65,68,72,77})
        {
            played.push_back({1920+delta,2400-delta,p+shift,90});
            delta += 5;
        }
        const auto lifted = arrange(played,480,{Mood::symphonic,true,false});
        const auto winds = std::find_if(lifted.begin(),lifted.end(),[](const auto& part)
        {
            return instruments[part.instrument].program == 73;
        });
        CHECK(winds != lifted.end() && winds->notes.front().start == 1920);
    }
    const auto repeated = arrange({{0,60,67,80},{12,120,67,85}},480,{Mood::lyric,true,false});
    CHECK(repeated.size() == 1 && repeated.front().notes.size() == 2);
    CHECK(repeated.front().notes[0].end == 12 && repeated.front().notes[1].start == 12);
    const auto reduced = arrange(call,480,{Mood::symphonic,false,false});
    CHECK(reduced.size() == 3);
}

static void checkDialogue()
{
    for (int q : {96, 480, 960})
    for (int shift : {-2, 3})
    {
        const auto has = [](const auto& parts, std::size_t instrument, int tick, int pitch)
        {
            for (const auto& p : parts)
                if (p.instrument == instrument)
                    for (const auto& n : p.notes)
                        if (n.start == tick && n.pitch == pitch) return true;
            return false;
        };
        const int beat = q/8;
        std::vector<Note> phrase {{0,beat,83+shift,88}};
        for (int pitch : {73,78,82})
        {
            phrase.push_back({beat,4*beat,pitch+shift,86});
            phrase.push_back({5*beat,8*beat,pitch+shift-10,82});
        }
        auto parts = arrange(phrase,q,{Mood::adaptive,true,false});
        CHECK(has(parts,12,0,83+shift));
        CHECK(has(parts,5,beat,82+shift));
        CHECK(has(parts,8,5*beat,72+shift));
        CHECK(!has(parts,5,5*beat,72+shift));
        parts = arrange(phrase,q,{Mood::adaptive,false,false});
        std::size_t total = 0;
        for (const auto& p : parts) total += p.notes.size();
        CHECK(total == phrase.size());

        // A leap hands the lead to winds. Keep it there through steps,
        // then return to strings after a rest, leaving the held note alone.
        phrase = {{0,8*beat,55,70}};
        for (int i : {0,2,4,16,18})
        {
            const int pitch = (i == 0 ? 69 : i == 2 ? 79 : 81) + shift;
            phrase.push_back({i*beat,(i+1)*beat,pitch,90});
            phrase.push_back({i*beat,(i+1)*beat,pitch-4,80});
        }
        parts = arrange(phrase,q,{Mood::adaptive,false,false});
        CHECK(has(parts,12,2*beat,79+shift));
        CHECK(has(parts,12,4*beat,81+shift));
        CHECK(has(parts,0,16*beat,81+shift));
        CHECK(has(parts,0,18*beat,81+shift));
        int held = 0;
        for (const auto& p : parts)
            for (const auto& n : p.notes)
                if (n.pitch == 55) { ++held; CHECK(n.start == 0 && n.end == 8*beat); }
        CHECK(held == 1);
    }
}

static void checkAdaptive()
{
    constexpr Options adaptive {Mood::adaptive, true, false};
    for (int shift : {-3, 0, 2})
    {
        std::vector<Note> sketch;
        for (int i = 0; i < 10; ++i)
        {
            sketch.push_back({i*240,i*240+240,42+shift,77});
            if (i % 2 == 0) sketch.push_back({i*240,i*240+480,63+i+shift,88});
        }
        auto sections = arrange(sketch,480,adaptive);
        const auto reed = std::find_if(sections.begin(),sections.end(),[](const auto& p)
        {
            return instruments[p.instrument].program == 65;
        });
        CHECK(reed != sections.end() && reed->notes.size() == 4);
        CHECK(reed->notes.front().pitch == 65+shift && reed->notes.front().end == 960);
        for (auto& n : sketch)
            if (n.pitch == 42+shift) n.pitch += (n.start / 240) % 5;
        sections = arrange(sketch,480,adaptive);
        for (const auto& p : sections) CHECK(instruments[p.instrument].program != 65);
    }

    // Same pitches, distinct rates. Long chords can support held brass.
    std::vector<Note> chord {{0,120,36,85},{0,120,43,78},{0,120,55,81},{0,120,63,86}};
    for (const auto& p : arrange(chord,480,adaptive))
        CHECK(instruments[p.instrument].program != 57);
    for (auto& n : chord) n.end = 1440;
    const auto longChord = arrange(chord,480,adaptive);
    CHECK(std::any_of(longChord.begin(),longChord.end(),[](const auto& p)
    {
        return instruments[p.instrument].program == 57 && p.notes.size() == 2;
    }));

    const std::vector<Note> run {{0,120,38,92},{0,120,50,92},{120,240,39,82},{120,240,51,82}};
    const auto low = arrange(run,480,adaptive);
    CHECK(low.size() >= 4);
    for (const auto& p : low)
    {
        CHECK(instruments[p.instrument].program != 56);
        for (const auto& n : p.notes)
            CHECK(n.pitch == voicedPitch(p,n.pitch) && n.end-n.start == 120);
    }
}

int main()
{
    checkAdaptive();
    checkDialogue();
    checkSections();
    checkPianoColours();
    checkConcertVoicings();
    checkPlannerPreservesAttacks();
    checkIndividualPlayers();
    checkIndividualPlayerBalance();
    const std::vector<Note> sketch {
        {0, 440, 72, 92}, {0, 480, 64, 82}, {0, 480, 60, 78}, {0, 480, 48, 88},
        {480, 960, 76, 96}, {480, 960, 65, 79}, {480, 960, 62, 81}, {480, 960, 50, 84}
    };
    constexpr int quarter = 480;
    const auto full = arrange(sketch, quarter, {Mood::full, true, true});
    CHECK(full.size() == 8);
    const auto& melody = findVoice(full, Voice::melody);
    CHECK(melody.notes.size() == 2 && melody.notes[0].pitch == 72 && melody.notes[1].pitch == 76);
    CHECK(melody.notes[0].end == 440 && melody.notes[1].start == 480);
    const auto& inner = findVoice(full, Voice::upper);
    CHECK(inner.notes[0].pitch == 64 && inner.notes[0].end == 480);
    CHECK(findVoice(full, Voice::lower).notes[0].pitch == 60);
    const auto& bass = findVoice(full, Voice::bass);
    CHECK(bass.notes[0].pitch == 48 && bass.notes[0].end == 480);
    const auto& answer = findVoice(full, Voice::counter);
    CHECK(answer.notes.size() == 2 && answer.notes[0].start == 240 && answer.notes[0].end == 480);
    CHECK(answer.notes[0].pitch % 12 == 4 && answer.notes[1].pitch < answer.notes[0].pitch);
    const auto& octave = findVoice(full, Voice::melody, true);
    CHECK(voicedPitch(octave, octave.notes[0].pitch) == voicedPitch(melody, melody.notes[0].pitch) + 12);
    const auto& unison = findVoice(full, Voice::lower, true);
    CHECK(voicedPitch(unison, unison.notes.front().pitch) == 60);

    const auto thin = arrange(sketch, quarter, {Mood::thin, false, true});
    CHECK(thin.size() == 4 && findVoice(thin, Voice::counter).notes.size() == 1);
    const auto dark = arrange(sketch, quarter, {Mood::dark, true, true});
    const auto& darkMelody = findVoice(dark, Voice::melody);
    CHECK(voicedPitch(darkMelody, darkMelody.notes[0].pitch) == 60);
    CHECK(melody.instrument != darkMelody.instrument);

    const auto plain = arrange(sketch, quarter, {Mood::full, false, false});
    CHECK(plain.size() == 4);
    for (const auto& part : plain)
        CHECK(!part.doubling && part.voice != Voice::counter);

    const std::vector<Note> edge {
        {0, 13, 127, 100}, {13, 20, 127, 75}, {40, 51, 0, 127},
        {40, 46, 0, 55}, {60, 60, 66, 62}, {80, 90, 128, 62}
    };
    for (std::size_t mood = 0; mood < moodNames.size(); ++mood)
    {
        const auto parts = arrange(edge, 1, {static_cast<Mood>(mood), true, true});
        const auto solo = static_cast<Mood>(mood) == Mood::pastoral ? Voice::feature : Voice::melody;
        if (static_cast<Mood>(mood) == Mood::adaptive)
        {
            // Extreme high and low phrases can move to different sections.
            bool first = false, second = false, low = false;
            for (const auto& part : parts)
                for (const auto& n : part.notes)
                {
                    CHECK(voicedPitch(part, n.pitch) == n.pitch);
                    CHECK(n.pitch % 12 == (n.start == 40 ? 0 : 7));
                    first |= n.start == 0 && n.end == 13;
                    second |= n.start == 13 && n.end == 20 && n.velocity == 75;
                    low |= n.start == 40 && n.end == 51;
                    CHECK(n.start == 0 || n.start == 13 || n.start == 40);
                }
            CHECK(first && second && low);
            continue;
        }
        const auto& lead = findVoice(parts, solo);
        CHECK(lead.notes.size() == 3);
        CHECK(lead.notes[0].end == lead.notes[1].start && lead.notes[1].velocity == 75);
        CHECK(lead.notes[1].end == 20 && lead.notes[2].start == 40 && lead.notes[2].end == 51);
        for (const auto& part : parts)
        {
            CHECK(part.voice == solo);
            const auto& instrument = instruments[part.instrument];
            for (const auto& note : part.notes)
            {
                const int pitch = voicedPitch(part, note.pitch);
                CHECK(pitch >= instrument.low && pitch <= instrument.high && pitch % 12 == note.pitch % 12);
            }
        }
    }
    CHECK(arrange({}, 480, {}).empty());
    CHECK(arrange(sketch, 0, {}).empty());
}
