#include "engine/MoodPlanner.h"
#include "plugin/OrchestrationMidi.h"
#include <iostream>

int main(int argc, char** argv)
{
    using namespace khord::orchestration;
    if (argc != 3) return 1;
    const auto root = juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]);
    auto source = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]).createInputStream();
    if (!source) return 2;
    Sketch sketch;
    if (const auto result = readSketch(*source, sketch); result.failed())
    {
        std::cerr << result.getErrorMessage() << '\n';
        return 3;
    }
    std::cout << "mode,track,instrument,low,high,player,omitted\n";
    for (bool players : {false, true})
    {
        const auto mode = players ? "individual-players" : "section-tracks";
        int omitted = 0;
        const auto score = planMood(sketch.notes, sketch.ticksPerQuarter, {Mood::bright, false, false, players},
                                    false, &omitted);
        juce::MemoryOutputStream bytes;
        if (!writeScore(bytes, sketch, score)
            || !root.getChildFile(juce::String(mode) + ".mid").replaceWithData(bytes.getData(), bytes.getDataSize()))
            return 4;
        for (std::size_t i = 0; i < score.size(); ++i)
        {
            const auto& part = score[i];
            const auto& instrument = instruments[part.instrument];
            std::cout << mode << ',' << i + 1 << ',' << instrument.name << ',' << instrument.low << ','
                      << instrument.high << ',' << part.player << ',' << omitted << '\n';
        }
    }
}
