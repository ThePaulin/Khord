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

int main()
{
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
        const auto& lead = findVoice(parts, Voice::melody);
        CHECK(lead.notes.size() == 3);
        CHECK(lead.notes[0].end == lead.notes[1].start && lead.notes[1].velocity == 75);
        CHECK(lead.notes[1].end == 20 && lead.notes[2].start == 40 && lead.notes[2].end == 51);
        for (const auto& part : parts)
        {
            CHECK(part.voice == Voice::melody);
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
