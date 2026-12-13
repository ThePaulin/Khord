#include "Keyswitches.h"

namespace khord
{
namespace
{
int valueOf(const Settings& settings, SwitchTarget target) noexcept
{
    switch (target)
    {
        case SwitchTarget::quality: return static_cast<int>(settings.harmony.quality);
        case SwitchTarget::inversion: return settings.voicing.inversion;
        case SwitchTarget::spread: return settings.voicing.spread;
        case SwitchTarget::smooth: return settings.voicing.smooth;
        case SwitchTarget::bass: return settings.voicing.autoBass;
        case SwitchTarget::count: break;
    }
    return 0;
}

void apply(Settings& settings, const Mapping& mapping) noexcept
{
    switch (mapping.target)
    {
        case SwitchTarget::quality: settings.harmony.quality = static_cast<Quality>(mapping.value); break;
        case SwitchTarget::inversion: settings.voicing.inversion = mapping.value; break;
        case SwitchTarget::spread: settings.voicing.spread = mapping.value != 0; break;
        case SwitchTarget::smooth: settings.voicing.smooth = mapping.value != 0; break;
        case SwitchTarget::bass: settings.voicing.autoBass = mapping.value != 0; break;
        case SwitchTarget::count: break;
    }
}
}

int targetValues(SwitchTarget target) noexcept
{
    switch (target)
    {
        case SwitchTarget::quality: return static_cast<int>(Quality::count);
        case SwitchTarget::inversion: return 7;
        case SwitchTarget::spread:
        case SwitchTarget::smooth:
        case SwitchTarget::bass: return 2;
        case SwitchTarget::count: break;
    }
    return 0;
}

bool operator==(const Mappings& a, const Mappings& b) noexcept
{
    if (a.count != b.count || a.defaultMode != b.defaultMode) return false;
    for (std::size_t i = 0; i < a.count; ++i)
    {
        const auto& x = a.entries[i];
        const auto& y = b.entries[i];
        if (x.note != y.note || x.target != y.target || x.value != y.value || x.mode != y.mode)
            return false;
    }
    return true;
}

Mappings defaultOctaveMappings() noexcept
{
    Mappings mappings;
    mappings.defaultMode = SwitchMode::latch;
    const auto qualities = targetValues(SwitchTarget::quality);
    for (int i = 0; i < qualities; ++i)
        mappings.entries[mappings.count++] = {qualitySwitchStart + i, SwitchTarget::quality, i};
    for (int i = 0; i < targetValues(SwitchTarget::inversion); ++i)
        mappings.entries[mappings.count++] = {inversionSwitchStart + i, SwitchTarget::inversion, i};
    return mappings;
}

static bool validMappings(const Mappings& mappings, bool reservePlayableOctave) noexcept
{
    if (mappings.count > Mappings::capacity
        || (mappings.defaultMode != SwitchMode::latch && mappings.defaultMode != SwitchMode::momentary))
        return false;

    std::array<bool, 128> assigned {};
    for (std::size_t i = 0; i < mappings.count; ++i)
    {
        const auto& m = mappings.entries[i];
        if (m.note < 0 || m.note > 127 || (reservePlayableOctave && inPlayableOctave(m.note)) || assigned[m.note]
            || m.value < 0 || m.value >= targetValues(m.target)
            || m.mode < SwitchMode::inherit || m.mode > SwitchMode::momentary)
            return false;
        assigned[m.note] = true;
    }
    return true;
}

bool valid(const Settings& settings) noexcept
{
    return valid(settings.harmony) && valid(settings.voicing) && valid(settings.performance)
        && valid(settings.progression)
        && valid(settings.midiBindings)
        && settings.inputChannel >= 0 && settings.inputChannel <= 16
        && settings.outputChannel >= 1 && settings.outputChannel <= 16
        && (settings.keyboardMode == KeyboardMode::full || settings.singleOctave())
        && settings.transposeOctaves >= minTransposeOctaves && settings.transposeOctaves <= maxTransposeOctaves
        && validMappings(settings.mappings, false) && validMappings(settings.octaveMappings, true);
}

Keyswitches::Keyswitches() noexcept { clear(); }

void Keyswitches::configure(const Settings& next) noexcept
{
    if (!(next.activeMappings() == settings.activeMappings()) || next.keyboardMode != settings.keyboardMode
        || next.freePlay() != settings.freePlay() || next.inputChannel != settings.inputChannel) clear();
    for (std::size_t i = 0; i < targets; ++i)
    {
        const auto target = static_cast<SwitchTarget>(i);
        if (valueOf(next, target) != valueOf(settings, target)) latched[i] = -1;
    }
    settings = next;
}

void Keyswitches::releaseUi() noexcept
{
    const auto& mappings = settings.activeMappings();
    for (std::size_t i = 0; i < mappings.count; ++i)
        if (held[i] & (1u << 16)) consume(mappings.entries[i].note, 17, false);
}

void Keyswitches::clearHeld() noexcept
{
    held.fill(0);
    moments = 0;
}

void Keyswitches::clear() noexcept
{
    clearHeld();
    latched.fill(-1);
}

void Keyswitches::remove(std::size_t index) noexcept
{
    for (std::size_t i = 0; i < moments; ++i)
    {
        if (order[i] != index) continue;
        for (auto j = i + 1; j < moments; ++j) order[j - 1] = order[j];
        --moments;
        break;
    }
}

bool Keyswitches::consume(int note, int channel, bool pressed) noexcept
{
    const auto& mappings = settings.activeMappings();
    for (std::size_t i = 0; i < mappings.count; ++i)
    {
        const auto& m = mappings.entries[i];
        if (m.note != note) continue;
        const auto mode = m.mode == SwitchMode::inherit ? mappings.defaultMode : m.mode;
        if (mode == SwitchMode::latch)
        {
            if (pressed) latched[static_cast<std::size_t>(m.target)] = static_cast<int>(i);
            return true;
        }
        const auto mask = static_cast<std::uint32_t>(1u << (channel - 1));
        if (pressed && !(held[i] & mask))
        {
            held[i] |= mask;
            remove(i);
            order[moments++] = static_cast<std::uint8_t>(i);
        }
        else if (!pressed)
        {
            held[i] &= static_cast<std::uint32_t>(~mask);
            if (held[i] == 0) remove(i);
        }
        return true;
    }
    return false;
}

std::array<int, Keyswitches::targets> Keyswitches::selected() const noexcept
{
    auto result = latched;
    const auto& mappings = settings.activeMappings();
    for (std::size_t i = 0; i < moments; ++i)
    {
        const auto index = order[i];
        result[static_cast<std::size_t>(mappings.entries[index].target)] = index;
    }
    return result;
}

Settings Keyswitches::effective() const noexcept
{
    auto result = settings;
    for (const auto index : selected())
        if (index >= 0) apply(result, settings.activeMappings().entries[static_cast<std::size_t>(index)]);
    return result;
}

std::array<std::uint8_t, 128> Keyswitches::indicators() const noexcept
{
    std::array<std::uint8_t, 128> result {};
    if (settings.freePlay() && !settings.singleOctave()) return result;
    const auto& mappings = settings.activeMappings();
    for (std::size_t i = 0; i < mappings.count; ++i)
        result[mappings.entries[i].note] = 1;
    for (const auto index : selected())
        if (index >= 0) result[mappings.entries[static_cast<std::size_t>(index)].note] = 2;
    return result;
}
}
