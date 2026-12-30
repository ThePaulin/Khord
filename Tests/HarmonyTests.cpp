#include "engine/Harmony.h"
#include "engine/Runs.h"
#include "TestSupport.h"

#include <initializer_list>

using namespace khord;

static void expect(const Pitches& pitches, std::initializer_list<int> expected)
{
    CHECK(pitches.size == expected.size());
    std::size_t index = 0;
    for (auto pitch : expected) CHECK(pitches.notes[index++] == pitch);
}

static void testRuns()
{
    RunOptions options;
    options.count = 4;
    CHECK(buildRun(options).pitches == std::vector<int>({60, 64, 69, 72}));
    options.start = 72;
    options.end = 60;
    CHECK(buildRun(options).error == RunError::direction);
    options.direction = RunDirection::down;
    CHECK(buildRun(options).pitches == std::vector<int>({72, 69, 64, 60}));

    options = {0, Scale::ionian, 60, 62, 67, 8, RunDirection::upAndDown};
    CHECK(buildRun(options).pitches == std::vector<int>({60, 62, 64, 65, 67, 65, 64, 62}));
    options.count = 4;
    CHECK(buildRun(options).pitches == std::vector<int>({60, 64, 67, 62}));
    options.count = 9;
    const auto overflow = buildRun(options);
    CHECK(overflow.error == RunError::count && overflow.minimum == 3 && overflow.maximum == 8);
    options.turn = 66;
    CHECK(buildRun(options).error == RunError::turningNote);

    options = {0, Scale::octatonicHalfWhole, 60, 72, 84, 9};
    CHECK(buildRun(options).pitches == std::vector<int>({60, 61, 63, 64, 66, 67, 69, 70, 72}));
    options.end = 71;
    CHECK(buildRun(options).error == RunError::endpoint);
    options.count = 1;
    options.start = options.end = 0;
    CHECK(buildRun(options).pitches == std::vector<int>({0}));
}

int main()
{
    testRuns();
    Harmony harmony;
    expect(makeChord(60, harmony).intervals, {0, 4, 7});
    harmony.quality = Quality::minor;
    expect(voice(makeChord(60, harmony), {}).pitches, {60, 63, 67});
    harmony.quality = Quality::major;
    Voicing settings;
    settings.inversion = 1;
    expect(voice(makeChord(60, harmony), settings).pitches, {64, 67, 72});
    settings.spread = true;
    expect(voice(makeChord(60, harmony), settings).pitches, {64, 72, 79});

    expect(formula(Quality::diminished), {0, 3, 6});
    expect(formula(Quality::augmented), {0, 4, 8});
    expect(formula(Quality::sus2), {0, 2, 7});
    expect(formula(Quality::sus4), {0, 5, 7});
    expect(formula(Quality::sixth), {0, 4, 7, 9});
    expect(formula(Quality::minor6), {0, 3, 7, 9});
    expect(formula(Quality::major7), {0, 4, 7, 11});
    expect(formula(Quality::minor7), {0, 3, 7, 10});
    expect(formula(Quality::dominant7), {0, 4, 7, 10});
    expect(formula(Quality::halfDiminished), {0, 3, 6, 10});
    expect(formula(Quality::diminished7), {0, 3, 6, 9});
    expect(formula(Quality::major9), {0, 4, 7, 11, 14});
    expect(formula(Quality::minor9), {0, 3, 7, 10, 14});
    expect(formula(Quality::dominant9), {0, 4, 7, 10, 14});
    expect(formula(Quality::major11), {0, 4, 7, 11, 14, 17});
    expect(formula(Quality::minor11), {0, 3, 7, 10, 14, 17});
    expect(formula(Quality::dominant11), {0, 4, 7, 10, 14, 17});
    expect(formula(Quality::major13), {0, 4, 7, 11, 14, 17, 21});
    expect(formula(Quality::minor13), {0, 3, 7, 10, 14, 17, 21});
    expect(formula(Quality::dominant13), {0, 4, 7, 10, 14, 17, 21});

    harmony.mode = Mode::diatonic;
    expect(voice(makeChord(62, harmony), {}).pitches, {62, 65, 69});
    CHECK(makeChord(61, harmony).intervals.size == 0);
    harmony.quality = Quality::dominant13;
    expect(makeChord(62, harmony).intervals, {0, 3, 7, 10, 14, 17, 21});
    harmony.mode = Mode::guided;
    CHECK(!inScale(61, harmony));
    CHECK(makeChord(61, harmony).intervals.size == 7);
    harmony.scale = Scale::harmonicMinor;
    CHECK(inScale(71, harmony) && !inScale(70, harmony));
    harmony.tonic = 2;
    CHECK(inScale(61, harmony) && !inScale(60, harmony));

    expect(scaleIntervals(Scale::octatonicHalfWhole), {0, 1, 3, 4, 6, 7, 9, 10});
    expect(scaleIntervals(Scale::octatonicWholeHalf), {0, 2, 3, 5, 6, 8, 9, 11});
    harmony = {0, Scale::octatonicHalfWhole, Mode::diatonic, Quality::major13};
    expect(makeChord(70, harmony).intervals, {0, 3, 6, 9, 12, 15, 18});
    CHECK(makeChord(62, harmony).intervals.size == 0);
    harmony.tonic = 11;
    harmony.scale = Scale::octatonicWholeHalf;
    harmony.quality = Quality::major7;
    expect(voice(makeChord(71, harmony), {}).pitches, {71, 74, 77, 80});
    CHECK(inScale(61, harmony) && !inScale(60, harmony));

    harmony = {};
    settings = {};
    settings.autoBass = true;
    expect(voice(makeChord(60, harmony), settings).pitches, {36, 60, 64, 67});
    expect(voice(makeChord(36, harmony), settings).pitches, {36, 40, 43});
    settings.inversion = 1;
    expect(voice(makeChord(60, harmony), settings).pitches, {36, 64, 67, 72});
    settings.autoBass = false;
    settings.smooth = true;
    const auto previous = voice(makeChord(72, harmony), {}).harmony;
    expect(voice(makeChord(60, harmony), settings, previous).pitches, {76, 79, 84});

    for (int q = 0; q < static_cast<int>(Quality::count); ++q)
    {
        harmony.quality = static_cast<Quality>(q);
        for (int root = 0; root < 128; ++root)
        {
            const auto chord = makeChord(root, harmony);
            for (int inversion = 0; inversion < 7; ++inversion)
            {
                settings.inversion = inversion;
                settings.spread = true;
                settings.smooth = false;
                const auto result = voice(chord, settings);
                CHECK(result.pitches.size == chord.intervals.size);
                CHECK(result.pitches.notes[0] % 12
                      == (root + chord.intervals.notes[inversion % chord.intervals.size]) % 12);
                for (std::size_t i = 1; i < result.pitches.size; ++i)
                    CHECK(result.pitches.notes[i] > result.pitches.notes[i - 1]);
            }
        }
    }
    settings.bassOctave = 116;
    CHECK(!valid(settings));
    CHECK(makeChord(128, harmony).intervals.size == 0);
}
