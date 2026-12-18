// Offline adapter. No titles, track names or reference data reach the engine.
#include "engine/Orchestration.h"
#include <iostream>
#include <string_view>

int main(int argc, char** argv)
{
    using namespace khord::orchestration;
    if (argc != 2) return 1;
    const std::string_view style = argv[1];
    Mood mood;
    if (style == "symphonic") mood = Mood::symphonic;
    else if (style == "lyric") mood = Mood::lyric;
    else if (style == "adaptive") mood = Mood::adaptive;
    else return 1;
    int quarter;
    if (!(std::cin >> quarter)) return 1;
    std::vector<Note> input;
    Note n {};
    while (std::cin >> n.start >> n.end >> n.pitch >> n.velocity) input.push_back(n);
    const auto parts = arrange(input, quarter, {mood, true, false});
    if (parts.empty() || parts.size() > 15) return 2;
    for (const auto& part : parts)
    {
        const auto& inst = instruments[part.instrument];
        int releases[128] {};
        for (const auto& note : part.notes)
        {
            const int pitch = voicedPitch(part, note.pitch);
            if (pitch < inst.low || pitch > inst.high || note.start < releases[pitch]
                || note.end <= note.start || note.velocity < 1 || note.velocity > 127)
                return 3;
            releases[pitch] = note.end;
            std::cout << inst.name << ',' << inst.program << ',' << note.start << ',' << note.end
                      << ',' << pitch << ',' << note.velocity << '\n';
        }
    }
}
