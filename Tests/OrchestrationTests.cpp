#include "engine/Orchestration.h"
#include "TestSupport.h"

#include <algorithm>

using namespace khord::orchestration;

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

int main()
{
    checkPianoColours();
    checkConcertVoicings();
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
