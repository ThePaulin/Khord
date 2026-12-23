#include "engine/MoodPlanner.h"
#include <iostream>
#include <string_view>

int main(int argc, char** argv)
{
    using namespace khord::orchestration;
    const bool detailed = argc > 1 && std::string_view(argv[1]) == "balance";
    int mood, chords;
    if (!(std::cin >> mood >> chords)) return 1;
    int players = 0, doubling = 1, quarter = 384;
    if (detailed && !(std::cin >> players >> doubling >> quarter)) return 1;
    Note note {};
    std::vector<Note> notes;
    while (std::cin >> note.start >> note.end >> note.pitch >> note.velocity) notes.push_back(note);
    int omitted = 0;
    const auto parts = planMood(notes, quarter, {static_cast<Mood>(mood), doubling != 0, false, players != 0},
                                chords != 0, &omitted);
    if (detailed) std::cout << omitted << '\n';
    for (const auto& part : parts)
        for (const auto& n : part.notes)
        {
            const auto& inst = instruments[part.instrument];
            std::cout << inst.name << ',' << inst.program << ',' << n.start << ',' << n.end
                      << ',' << n.pitch << ',' << n.velocity;
            if (detailed) std::cout << ',' << part.sectionSlot << ',' << inst.low << ',' << inst.high;
            std::cout << '\n';
        }
}
