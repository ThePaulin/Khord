// Offline adapter to the private desk writer. Compile without a second
// SectionWriting translation unit. All plan events are in attack order.
#include "engine/SectionWriting.cpp"
#include <iostream>

int main()
{
    using namespace khord::orchestration;
    int quarter, light, doubling, counter, chords, size;
    if (!(std::cin >> quarter >> light >> doubling >> counter >> chords >> size)
        || quarter <= 0 || size <= 0) return 1;
    Chord input(size);
    for (auto& n : input)
        if (!(std::cin >> n.start >> n.end >> n.pitch >> n.velocity)) return 2;
    if (chords)
    {
        for (const auto& part : arrange(input, quarter, {light ? Mood::chamber : Mood::expansive, false, false}))
            for (auto n : part.notes)
                std::cout << n.start << ' ' << n.end << ' ' << n.pitch << ' ' << n.velocity << '\n';
        return 0;
    }
    Score score({Mood::symphonic, bool(doubling), bool(counter)});
    int desk, layer;
    Note n {};
    while (std::cin >> desk >> layer >> n.start >> n.end >> n.pitch >> n.velocity)
    {
        if (desk < 0 || desk >= answer || n.start < score.tick || n.end <= n.start) return 3;
        score.tick = n.start;
        score.play(static_cast<Desk>(desk), n, 0, 0, layer);
    }
    if (counter)
        for (const auto& part : arrange(input, quarter, {light ? Mood::pastoral : Mood::processional, false, true}))
            if (part.voice == Voice::counter)
                for (auto note : part.notes)
                {
                    score.tick = note.start;
                    score.play(answer, note, part.velocityOffset);
                }
    for (int d = 0; d < count; ++d)
    {
        const auto& inst = instruments[patches[d]];
        for (auto note : score.lines[d])
            std::cout << inst.name << ',' << inst.program << ',' << note.start << ',' << note.end
                      << ',' << note.pitch << ',' << note.velocity << '\n';
    }
}
