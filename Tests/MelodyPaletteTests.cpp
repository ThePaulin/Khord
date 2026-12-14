#include "engine/MelodyPalette.h"
#include "TestSupport.h"

#include <algorithm>

using namespace khord::palette;

static void checkNote(const Note& note, int start, int end, int pitch, int velocity)
{
    CHECK(note.start == start && note.end == end && note.pitch == pitch && note.velocity == velocity);
}

int main()
{
    const std::vector<Note> phrase {{30, 111, 60, 89}, {143, 249, 64, 77}, {260, 481, 67, 98}};
    const auto reverse = generate(phrase, 480, Variation::retrograde, {});
    checkNote(reverse.melody[0], 30, 251, 67, 98);
    checkNote(reverse.melody[1], 262, 368, 64, 77);
    checkNote(reverse.melody[2], 400, 481, 60, 89);
    const auto twice = generate(reverse.melody, 480, Variation::retrograde, {});
    for (std::size_t i = 0; i < phrase.size(); ++i)
        checkNote(twice.melody[i], phrase[i].start, phrase[i].end, phrase[i].pitch, phrase[i].velocity);

    const auto inversion = generate(phrase, 480, Variation::inversion, {});
    checkNote(inversion.melody[0], 30, 111, 60, 89);
    checkNote(inversion.melody[1], 143, 249, 56, 77);
    checkNote(inversion.melody[2], 260, 481, 53, 98);
    const auto centred = generate(phrase, 480, Variation::inversion, {-1, 2, true});
    checkNote(centred.melody[0], 30, 111, 67, 89);
    checkNote(centred.melody[2], 260, 481, 60, 98);
    const auto boundary = generate({{0, 1, 0, 100}, {1, 2, 127, 100}}, 480, Variation::inversion, {});
    CHECK(boundary.melody[0].pitch == 127 && boundary.melody[1].pitch == 0);

    const auto augmented = generate(phrase, 480, Variation::augmented, {});
    CHECK(augmented.ticksPerQuarter == 480);
    checkNote(augmented.melody[1], 286, 498, 64, 77);
    const auto diminished = generate(phrase, 480, Variation::diminished, {});
    CHECK(diminished.ticksPerQuarter == 960);
    checkNote(diminished.melody[1], 143, 249, 64, 77);
    const auto dense = generate({{1, 2, 60, 100}, {2, 3, 62, 100}}, 32767, Variation::diminished, {});
    checkNote(dense.melody[1], 1, 2, 62, 100);
    CHECK(dense.ticksPerQuarter == 32767);

    const std::vector<Note> tonic {{0, 480, 60, 95}};
    CHECK(estimateTonic(tonic, 480) == 0);
    const auto major = generate(tonic, 480, Variation::major, {0, 1, false});
    const auto minor = generate(tonic, 480, Variation::minor, {0, 1, false});
    const auto heroic = generate(tonic, 480, Variation::heroic, {0, 1, false});
    const auto sinister = generate(tonic, 480, Variation::sinister, {0, 1, false});
    auto has = [](const auto& clip, int pitchClass)
    {
        return std::any_of(clip.harmony.begin(), clip.harmony.end(),
                           [=](const auto& n) { return n.pitch % 12 == pitchClass; });
    };
    CHECK(major.harmony.size() == 3 && has(major, 4) && !has(major, 3));
    CHECK(minor.harmony.size() == 3 && has(minor, 3) && !has(minor, 4));
    CHECK(heroic.harmony[1].pitch - heroic.harmony.front().pitch > 12
          && heroic.harmony[2].pitch - heroic.harmony.front().pitch == 7);
    CHECK(has(sinister, 0) && has(sinister, 2) && has(sinister, 8));
    for (const auto* clip : {&major, &minor, &heroic, &sinister})
    {
        checkNote(clip->melody.front(), 0, 480, 60, 95);
        for (const auto& note : clip->harmony)
            CHECK(note.start == 0 && note.end == 480 && note.pitch < 60 && note.velocity < 95);
    }
    const std::vector<Note> sparse {{0, 10, 68, 100}, {khord::orchestration::maxTick - 5,
        khord::orchestration::maxTick, 30, 100}};
    const auto dark = generate(sparse, 480, Variation::sinister, {0, 4, false});
    CHECK(dark.harmony.front().end == 10 && dark.harmony.back().start == sparse.back().start);

    const std::vector<Note> twoBeats {{0, 480, 60, 100}, {480, 960, 65, 100}};
    const auto onBeats = generate(twoBeats, 480, Variation::major, {0, 1, false});
    const auto onHalf = generate(twoBeats, 480, Variation::major, {0, 2, false});
    CHECK(std::any_of(onBeats.harmony.begin(), onBeats.harmony.end(), [](const auto& n) { return n.start == 480; }));
    CHECK(std::all_of(onHalf.harmony.begin(), onHalf.harmony.end(), [](const auto& n) { return n.start == 0 && n.end == 960; }));
}
