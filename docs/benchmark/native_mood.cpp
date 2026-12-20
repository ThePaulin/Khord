#include "engine/MoodPlanner.h"
#include <iostream>

int main()
{
    using namespace khord::orchestration;
    int mood, chords;
    if (!(std::cin >> mood >> chords)) return 1;
    Note note {};
    std::vector<Note> notes;
    while (std::cin >> note.start >> note.end >> note.pitch >> note.velocity) notes.push_back(note);
    const auto parts = planMood(notes,384,{static_cast<Mood>(mood),true,false},chords!=0);
    for (const auto& part : parts)
        for (const auto& n : part.notes)
        {
            const auto& inst = instruments[part.instrument];
            std::cout << inst.name << ',' << inst.program << ',' << n.start << ',' << n.end
                      << ',' << n.pitch << ',' << n.velocity << '\n';
        }
}
