#include "MoodPlanner.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <string_view>
#include <tuple>

namespace khord::orchestration
{
namespace
{
constexpr int modelQuarter = 384;
constexpr std::array<int, 14> patches {6,7,14,15,0,1,2,3,4,12,8,11,10,16};
struct Hit { int desk, shift, count; };
struct Row { std::string_view key; int total, first, size; };
struct Colour { int desk, weight, center; };
struct Palette { Mood mood; std::vector<Colour> colours; };
#include "MoodModel.inc"

auto paletteFor(Mood mood)
{
    return std::find_if(std::begin(palettes), std::end(palettes),
                        [mood](const Palette& p) { return p.mood == mood; });
}

std::string_view deskName(int desk) { return desk < 0 ? "" : instruments[patches[desk]].name; }
const char* flag(bool b) { return b ? "True" : "False"; }
template<class... Args>
std::string key(Args... args)
{
    std::string result;
    auto append = [&](auto value)
    {
        if (!result.empty()) result += '|';
        if constexpr (std::is_integral_v<decltype(value)>) result += std::to_string(value);
        else result += value;
    };
    (append(args), ...);
    return result;
}

using Priors = std::array<double, patches.size()>;
struct Prediction { Note note; Priors prior; };

std::vector<Prediction> predict(const std::vector<Note>& notes, bool chords, bool light,
                                const std::vector<Note>& originalTiming)
{
    std::vector<Prediction> result;
    const auto mode = chords ? "chords" : "full";
    std::array<int, 3> previous {-1,-1,-1}, when {-3840,-3840,-3840}, leaders {-1,-1,-1};
    for (std::size_t begin = 0; begin < notes.size();)
    {
        auto end = begin + 1;
        int release = notes[begin].end, low = notes[begin].pitch, high = low, velocity = notes[begin].velocity;
        while (end < notes.size() && notes[end].start - release < modelQuarter
               && notes[end].start - notes[begin].start < 8 * modelQuarter)
        {
            release = std::max(release, notes[end].end);
            low = std::min(low, notes[end].pitch);
            high = std::max(high, notes[end].pitch);
            velocity += notes[end++].velocity;
        }
        const int size = static_cast<int>(end - begin);
        const int activity = std::min(4, size / 8), energy = velocity / size / 24, spread = (high-low)/12;
        std::array<std::vector<std::pair<int,int>>, 3> votes;
        int lastTick = -2 * modelQuarter, lastHigh = 0;
        for (auto first = begin; first < end;)
        {
            auto next = first + 1;
            const int tick = notes[first].start;
            while (next < end && notes[next].start == tick) ++next;
            std::vector<const Note*> block;
            for (auto i = first; i < next; ++i) block.push_back(&notes[i]);
            std::stable_sort(block.begin(), block.end(), [](const Note* a, const Note* b) { return a->pitch < b->pitch; });
            const int top = block.back()->pitch, gap = tick - lastTick;
            const int direction = gap > modelQuarter ? 0 : (top > lastHigh) - (top < lastHigh);
            for (std::size_t i = 0; i < block.size(); ++i)
            {
                const auto note = *block[i];
                const int pitch = note.pitch, role = i+1 == block.size() ? 0 : i == 0 ? 1 : 2;
                const auto name = std::array{"top","bass","inner"}[role];
                const auto base = key(mode,name,pitch/12), reg = key(mode,name,"pitch",pitch);
                const int voices = static_cast<int>(std::min<std::size_t>(4,block.size()));
                const auto shortNote = flag(note.end-tick < modelQuarter/2);
                const auto leader = deskName(leaders[role]);
                const std::array keys {
                    std::pair{base,1}, std::pair{key(base,voices,direction,shortNote,flag(note.velocity>=85),flag(gap<192)),2},
                    std::pair{reg,3}, std::pair{key(reg,voices,shortNote),4}, std::pair{key(reg,"beat",flag(tick%384==0)),2},
                    std::pair{key(base,"local",deskName(tick-when[role]<=384 ? previous[role] : -1)),1},
                    std::pair{key(base,"phrase",activity,energy,spread,leader),2},
                    std::pair{key(mode,name,"handoff",leader,activity,energy),1}};
                std::vector<std::pair<std::pair<int,int>,double>> scores;
                double weight = 0;
                for (const auto& [k,w] : keys)
                {
                    const auto row = std::lower_bound(std::begin(rows),std::end(rows),k,
                        [](const Row& entry, std::string_view needle) { return entry.key < needle; });
                    if (row == std::end(rows) || row->key != k) continue;
                    const double factor = w / (row->total + 15.);
                    weight += factor * row->total;
                    for (int j = row->first; j < row->first + row->size; ++j)
                    {
                        const auto hit = hits[j];
                        const auto& instrument = instruments[patches[hit.desk]];
                        const int q = pitch + hit.shift;
                        if (q < instrument.low || q > instrument.high) continue;
                        const double bias = light ? (hit.desk>=9 && hit.desk<=12 ? 1.8 : hit.desk<4 ? .35 : 1.)
                            : chords && hit.desk>=4 && hit.desk<=8 ? 1.5 : 1.;
                        const auto target = std::pair{hit.desk,q};
                        auto found = std::find_if(scores.begin(),scores.end(),[&](const auto& entry) { return entry.first == target; });
                        if (found == scores.end()) scores.emplace_back(target,factor*hit.count*bias);
                        else found->second += factor*hit.count*bias;
                    }
                }
                if (scores.empty())
                {
                    int d = 0;
                    for (; d < static_cast<int>(patches.size()); ++d)
                    {
                        const auto& inst = instruments[patches[d]];
                        if (inst.low<=pitch && pitch<=inst.high) break;
                    }
                    if (d == static_cast<int>(patches.size())) d = pitch<40 ? 8 : 4;
                    scores.push_back({{d,pitch},1.});
                }
                Prediction pred {originalTiming.empty() ? note : originalTiming[block[i] - notes.data()],{}};
                for (const auto& [target,score] : scores)
                    pred.prior[target.first] = score/std::max(weight,.001);
                result.push_back(pred);
                const auto best = std::min_element(scores.begin(),scores.end(),[](const auto& a,const auto& b)
                {
                    return std::tuple{-a.second,deskName(a.first.first),a.first.second}
                         < std::tuple{-b.second,deskName(b.first.first),b.first.second};
                });
                const int desk = best->first.first;
                previous[role] = desk;
                when[role] = tick;
                auto& vote = votes[role];
                auto found = std::find_if(vote.begin(),vote.end(),[desk](auto x){ return x.first==desk; });
                if (found == vote.end()) vote.emplace_back(desk,1);
                else ++found->second;
            }
            lastTick = tick;
            lastHigh = top;
            first = next;
        }
        for (std::size_t role = 0; role < votes.size(); ++role)
        {
            const auto& vote = votes[role];
            leaders[role] = vote.empty() ? -1 : std::max_element(vote.begin(),vote.end(),
                [](auto a,auto b) { return a.second < b.second; })->first;
        }
        begin = end;
    }
    return result;
}

struct DeskBalance
{
    explicit DeskBalance(const Palette& palette)
    {
        for (const auto colour : palette.colours) total += colour.weight;
    }

    double score(const Prediction& pred, Colour colour, int pitch) const
    {
        const double deficit = static_cast<double>(colour.weight)/total*(placed+1)-used[colour.desk];
        return std::min(2.,deficit)*.7 + 2*pred.prior[colour.desk]
            - std::abs(colour.center-pitch)/10. - occupied[colour.desk]*2;
    }

    void record(int desk)
    {
        occupied[desk] = true;
        ++used[desk];
        ++placed;
    }

    std::array<bool, patches.size()> occupied {};
    std::array<int, patches.size()> used {};
    int total = 0;
    int placed = 0;
};

int deskPitch(const Prediction& pred, Colour colour, Mood mood)
{
    const auto& inst = instruments[patches[colour.desk]];
    double target = .65*pred.note.pitch+.35*colour.center;
    if (mood==Mood::dark) target -= 6;
    if (mood==Mood::airy || mood==Mood::bright) target += 4;
    int pitch = inst.low+(pred.note.pitch-inst.low+120)%12;
    for (int q = pitch+12; q<=inst.high; q+=12)
        if (std::abs(q-target)<std::abs(pitch-target)) pitch=q;
    return pitch;
}

void placePredictions(const std::vector<Prediction>& predictions, const Palette& palette,
                      Options options, const PlacePlannerNote& place)
{
    DeskBalance balance(palette);
    for (std::size_t i = 0; i < predictions.size();)
    {
        auto end = i+1;
        while (end<predictions.size() && predictions[end].note.start==predictions[i].note.start) ++end;
        balance.occupied.fill(false);
        for (auto j = i; j < end; ++j)
        {
            if (options.mood==Mood::thin && end-i>3 && j!=i && j!=i+(end-i)/2 && j+1!=end) continue;
            const auto& pred = predictions[j];
            std::vector<std::tuple<double,int,int>> choices;
            for (const auto c : palette.colours)
            {
                const int pitch = deskPitch(pred, c, options.mood);
                choices.emplace_back(balance.score(pred, c, pitch), c.desk, pitch);
            }
            std::sort(choices.rbegin(),choices.rend());
            const int layers = options.doubling && options.mood==Mood::full && (j==i || j+1==end) ? 2 : 1;
            int layer = 0;
            for (const auto& choice : choices)
            {
                const auto [score,desk,pitch] = choice;
                auto note = pred.note;
                note.pitch = pitch;
                const auto& instrument = instruments[patches[desk]];
                if (options.mood == Mood::airy && deskName(desk) == "Flute"
                    && pitch >= 68 && pitch + 12 <= instrument.high)
                    note.pitch += 12;
                note.velocity = std::max(1,note.velocity-layer*12);
                if (!place(desk, note, layer != 0)) continue;
                balance.record(desk);
                if (++layer == layers) break;
            }
        }
        i = end;
    }
}

int rescale(int tick, int from, int to)
{
    const auto numerator = static_cast<long long>(tick)*to;
    const auto whole = numerator/from, fraction = numerator%from;
    return static_cast<int>(whole + (2*fraction > from || (2*fraction == from && whole%2)));
}

void sortNotes(std::vector<Note>& notes)
{
    std::sort(notes.begin(),notes.end(),[](Note a,Note b)
    {
        return std::tie(a.start,a.end,a.pitch,a.velocity) < std::tie(b.start,b.end,b.pitch,b.velocity);
    });
}

struct Player
{
    Colour colour;
    Part part;
    std::vector<Note> doubles;
};

std::vector<Part> writePlayers(std::vector<Prediction>& predictions, const Palette& palette,
                              Options options, int quarter, int& omitted)
{
    constexpr int soloSlots = 14; // Leave the last pitched channel for the answer.
    std::vector<Player> players;
    auto addPlayer = [&](Colour colour, int number)
    {
        const auto slot = static_cast<int>(players.size());
        players.push_back({colour, {Voice::melody, static_cast<std::size_t>(patches[colour.desk]),
                                    0, 0, false, {}, false, slot, number}, {}});
    };
    for (auto colour : palette.colours) addPlayer(colour, 1);
    auto divisiOrder = palette.colours;
    std::stable_partition(divisiOrder.begin(), divisiOrder.end(), [](Colour colour)
    {
        return patches[colour.desk] == 12 || patches[colour.desk] <= 1;
    });
    for (int number = 2; number <= 4 && players.size() < soloSlots; ++number)
        for (auto colour : divisiOrder)
            if (players.size() < soloSlots) addPlayer(colour, number);

    std::stable_sort(predictions.begin(), predictions.end(), [](const auto& a, const auto& b)
    {
        return std::tie(a.note.start, a.note.pitch) < std::tie(b.note.start, b.note.pitch);
    });
    std::vector<std::pair<std::size_t, int>> reinforcement;
    DeskBalance primaryBalance(palette), doublingBalance(palette);
    auto place = [&](const Prediction& prediction, int primaryDesk, DeskBalance& balance)
    {
        const bool layer = primaryDesk >= 0;
        auto note = prediction.note;
        Player* best = nullptr;
        int pitch = note.pitch;
        double bestScore = 0;
        for (auto& player : players)
        {
            const auto colour = player.colour;
            if (colour.desk == primaryDesk) continue;
            const auto& part = player.part;
            const auto& line = part.notes;
            const Note* previous = nullptr;
            if (layer)
            {
                if (!player.doubles.empty() && player.doubles.back().end > note.start) continue;
                const auto next = std::lower_bound(line.begin(), line.end(), note.start,
                    [](const Note& n, int start) { return n.start < start; });
                if (next != line.end() && next->start < note.end) continue;
                if (next != line.begin()) previous = &*std::prev(next);
                if (!player.doubles.empty() && (!previous || previous->end < player.doubles.back().end))
                    previous = &player.doubles.back();
            }
            else if (!line.empty()) previous = &line.back();
            if (previous && previous->end > note.start) continue;

            const auto& instrument = instruments[part.instrument];
            const int center = colour.center;
            const double target = .65 * note.pitch + .35 * center;
            const double deskScore = balance.score(prediction, colour, deskPitch(prediction, colour, options.mood));
            for (int q = instrument.low + (note.pitch - instrument.low + 132) % 12; q <= instrument.high; q += 12)
            {
                double playerScore = -.06 * std::abs(q - target) - .08 * std::abs(q - center) - .3 * (part.player - 1);
                if (previous && note.start - previous->end < quarter)
                    playerScore += .65 - .11 * std::abs(q - previous->pitch);
                const double score = deskScore + .25 * playerScore;
                if (!best || score > bestScore)
                {
                    best = &player;
                    pitch = q;
                    bestScore = score;
                }
            }
        }
        if (!best) return -1;
        note.pitch = pitch;
        if (layer) note.velocity = std::max(1, note.velocity - 12);
        (layer ? best->doubles : best->part.notes).push_back(note);
        balance.record(best->colour.desk);
        return best->colour.desk;
    };
    for (std::size_t begin = 0; begin < predictions.size();)
    {
        auto end = begin + 1;
        while (end < predictions.size() && predictions[end].note.start == predictions[begin].note.start) ++end;
        primaryBalance.occupied.fill(false);
        auto write = [&](std::size_t i, bool outer)
        {
            const int desk = place(predictions[i], -1, primaryBalance);
            if (desk < 0) ++omitted;
            else if (outer && options.doubling && options.mood == Mood::full)
                reinforcement.emplace_back(i, desk);
        };
        write(begin, true);
        if (end - begin > 1) write(end - 1, true);
        if (options.mood == Mood::thin && end - begin > 3) write(begin + (end - begin) / 2, false);
        else for (auto i = begin + 1; i + 1 < end; ++i) write(i, false);
        begin = end;
    }
    int lastDouble = -1;
    for (auto [index, desk] : reinforcement)
    {
        if (predictions[index].note.start != lastDouble)
        {
            lastDouble = predictions[index].note.start;
            doublingBalance.occupied.fill(false);
        }
        place(predictions[index], desk, doublingBalance);
    }

    std::vector<Part> parts;
    for (auto& player : players)
    {
        auto& notes = player.part.notes;
        if (!player.doubles.empty())
        {
            notes.insert(notes.end(), player.doubles.begin(), player.doubles.end());
            sortNotes(notes);
        }
        if (!notes.empty()) parts.push_back(std::move(player.part));
    }
    return parts;
}
}

bool supportsPlannerMood(Mood mood) noexcept { return paletteFor(mood) != std::end(palettes); }

std::vector<Part> planMood(const std::vector<Note>& source, int quarter, Options options, bool chords, int* omitted)
{
    if (omitted) *omitted = 0;
    const auto palette = paletteFor(options.mood);
    if (palette == std::end(palettes) || source.empty() || source.size()>20000 || quarter<=0) return {};
    auto notes = source;
    for (auto& n : notes)
    {
        if (n.start < 0 || static_cast<long long>(n.end)*modelQuarter/quarter >= 2147483647) return {};
        n.start = rescale(n.start,quarter,modelQuarter);
        n.end = std::max(n.start+1,rescale(n.end,quarter,modelQuarter));
    }
    std::vector<Note> originalTiming;
    if (options.individualPlayers && !chords)
    {
        std::vector<std::pair<Note, Note>> timed;
        for (std::size_t i = 0; i < notes.size(); ++i) timed.emplace_back(notes[i], source[i]);
        std::sort(timed.begin(), timed.end(), [](const auto& a, const auto& b)
        {
            return std::tie(a.first.start, a.first.end, a.first.pitch, a.first.velocity)
                 < std::tie(b.first.start, b.first.end, b.first.pitch, b.first.velocity);
        });
        notes.clear();
        for (const auto& [normalized, original] : timed)
        {
            notes.push_back(normalized);
            originalTiming.push_back(original);
        }
    }
    else sortNotes(notes);
    const bool light = options.mood==Mood::thin || options.mood==Mood::chamber;
    auto voiced = notes;
    if (chords)
    {
        voiced.clear();
        for (const auto& part : arrange(notes, modelQuarter, {light ? Mood::chamber : Mood::expansive,false,false}))
            voiced.insert(voiced.end(),part.notes.begin(),part.notes.end());
        sortNotes(voiced);
    }
    auto predictions = predict(voiced,chords,light,originalTiming);
    if (options.individualPlayers)
    {
        if (chords)
            for (auto& pred : predictions)
            {
                pred.note.start = rescale(pred.note.start, modelQuarter, quarter);
                pred.note.end = std::max(pred.note.start + 1, rescale(pred.note.end, modelQuarter, quarter));
            }
        int dropped = 0;
        auto parts = writePlayers(predictions, *palette, options, quarter, dropped);
        if (omitted) *omitted = dropped;
        if (options.counter)
            for (const auto& part : arrange(source, quarter, {light ? Mood::pastoral : Mood::processional, false, true}))
                if (part.voice == Voice::counter)
                {
                    Part answer {Voice::counter, 9, 0, 0, false, {}, false, 14, 1};
                    for (auto note : part.notes)
                    {
                        if (!answer.notes.empty() && answer.notes.back().end > note.start) continue;
                        note.pitch = voicedPitch(answer, note.pitch);
                        note.velocity = std::clamp(note.velocity + part.velocityOffset, 1, 127);
                        answer.notes.push_back(note);
                    }
                    if (!answer.notes.empty()) parts.push_back(std::move(answer));
                }
        return parts;
    }
    auto parts = realizePlan(notes, modelQuarter, options, light, [&](const PlacePlannerNote& place)
    {
        placePredictions(predictions, *palette, options, place);
    });
    for (auto& part : parts)
        for (auto& note : part.notes)
        {
            note.start = rescale(note.start,modelQuarter,quarter);
            note.end = std::max(note.start+1,rescale(note.end,modelQuarter,quarter));
        }
    return parts;
}
}
