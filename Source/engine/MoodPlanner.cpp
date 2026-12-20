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

std::vector<Prediction> predict(const std::vector<Note>& notes, bool chords, bool light)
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
            std::vector<Note> block(notes.begin()+first, notes.begin()+next);
            std::stable_sort(block.begin(), block.end(), [](Note a, Note b) { return a.pitch < b.pitch; });
            const int top = block.back().pitch, gap = tick - lastTick;
            const int direction = gap > modelQuarter ? 0 : (top > lastHigh) - (top < lastHigh);
            for (std::size_t i = 0; i < block.size(); ++i)
            {
                const auto note = block[i];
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
                Prediction pred {note,{}};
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

void placePredictions(const std::vector<Prediction>& predictions, const Palette& palette,
                      Options options, const PlacePlannerNote& place)
{
    int total = 0;
    for (const auto c : palette.colours) total += c.weight;
    std::array<int, patches.size()> used {};
    int placed = 0;
    for (std::size_t i = 0; i < predictions.size();)
    {
        auto end = i+1;
        while (end<predictions.size() && predictions[end].note.start==predictions[i].note.start) ++end;
        std::array<bool, patches.size()> occupied {};
        for (auto j = i; j < end; ++j)
        {
            if (options.mood==Mood::thin && end-i>3 && j!=i && j!=i+(end-i)/2 && j+1!=end) continue;
            const auto& pred = predictions[j];
            std::vector<std::tuple<double,int,int>> choices;
            for (const auto c : palette.colours)
            {
                const auto& inst = instruments[patches[c.desk]];
                double target = .65*pred.note.pitch+.35*c.center;
                if (options.mood==Mood::dark) target -= 6;
                if (options.mood==Mood::airy || options.mood==Mood::bright) target += 4;
                int pitch = inst.low+(pred.note.pitch-inst.low+120)%12;
                for (int q = pitch+12; q<=inst.high; q+=12)
                    if (std::abs(q-target)<std::abs(pitch-target)) pitch=q;
                const double deficit = static_cast<double>(c.weight)/total*(placed+1)-used[c.desk];
                const double score = std::min(2.,deficit)*.7 + 2*pred.prior[c.desk]
                    - std::abs(c.center-pitch)/10. - occupied[c.desk]*2;
                choices.emplace_back(score,c.desk,pitch);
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
                occupied[desk] = true;
                ++used[desk];
                ++placed;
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
}

bool supportsPlannerMood(Mood mood) noexcept { return paletteFor(mood) != std::end(palettes); }

std::vector<Part> planMood(const std::vector<Note>& source, int quarter, Options options, bool chords)
{
    const auto palette = paletteFor(options.mood);
    if (palette == std::end(palettes) || source.empty() || source.size()>20000 || quarter<=0) return {};
    auto notes = source;
    for (auto& n : notes)
    {
        if (n.start < 0 || static_cast<long long>(n.end)*modelQuarter/quarter >= 2147483647) return {};
        n.start = rescale(n.start,quarter,modelQuarter);
        n.end = std::max(n.start+1,rescale(n.end,quarter,modelQuarter));
    }
    sortNotes(notes);
    const bool light = options.mood==Mood::thin || options.mood==Mood::chamber;
    auto voiced = notes;
    if (chords)
    {
        voiced.clear();
        for (const auto& part : arrange(notes, modelQuarter, {light ? Mood::chamber : Mood::expansive,false,false}))
            voiced.insert(voiced.end(),part.notes.begin(),part.notes.end());
        sortNotes(voiced);
    }
    auto predictions = predict(voiced,chords,light);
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
