#pragma once

#include "MidiLearn.h"

namespace khord
{
enum class SwitchTarget { quality, inversion, spread, smooth, bass, count };
enum class SwitchMode { inherit, latch, momentary };

inline constexpr std::array<const char*, 5> switchTargets
    { "Quality", "Inversion", "Spread", "Voice leading", "Auto bass" };
inline constexpr std::array<const char*, 3> switchModes { "Default", "Latch", "Momentary" };

struct Mapping
{
    int note = 0;
    SwitchTarget target = SwitchTarget::quality;
    int value = 0;
    SwitchMode mode = SwitchMode::inherit;
};

struct Mappings
{
    static constexpr std::size_t capacity = 32;
    std::array<Mapping, capacity> entries {};
    std::size_t count = 0;
    SwitchMode defaultMode = SwitchMode::momentary;
};

enum class KeyboardMode { full, singleOctave };
inline constexpr std::array<const char*, 2> keyboardModeNames { "Full keyboard", "C5 Only" };
inline constexpr int playableOctaveStart = 72;
inline constexpr int qualitySwitchStart = 36;
inline constexpr int inversionSwitchStart = 60;
inline constexpr int minTransposeOctaves = -playableOctaveStart / 12;
inline constexpr int maxTransposeOctaves = (127 - (playableOctaveStart + 11)) / 12;

inline bool inPlayableOctave(int note) noexcept { return note >= playableOctaveStart && note < playableOctaveStart + 12; }
Mappings defaultOctaveMappings() noexcept;

struct Settings
{
    Harmony harmony;
    Voicing voicing;
    Mappings mappings;
    Performance performance;
    bool sustain = false;
    bool divisi = false;
    int inputChannel = 0;
    int outputChannel = 1;
    KeyboardMode keyboardMode = KeyboardMode::full;
    int transposeOctaves = 0;
    Mappings octaveMappings = defaultOctaveMappings();
    Progression progression;
    MidiBindings midiBindings {};

    bool singleOctave() const noexcept { return keyboardMode == KeyboardMode::singleOctave; }
    bool freePlay() const noexcept { return performance.mode == PerformanceMode::freePlay; }
    int transpose() const noexcept { return singleOctave() ? transposeOctaves * 12 : 0; }
    Mappings& activeMappings() noexcept { return singleOctave() ? octaveMappings : mappings; }
    const Mappings& activeMappings() const noexcept { return singleOctave() ? octaveMappings : mappings; }
};

bool operator==(const Mappings&, const Mappings&) noexcept;
bool valid(const Settings&) noexcept;
int targetValues(SwitchTarget) noexcept;

class Keyswitches
{
public:
    Keyswitches() noexcept;
    void configure(const Settings&) noexcept;
    void releaseUi() noexcept;
    void clearHeld() noexcept;
    void clear() noexcept;
    bool consume(int note, int channel, bool pressed) noexcept;
    Settings effective() const noexcept;
    std::array<std::uint8_t, 128> indicators() const noexcept;

private:
    static constexpr auto targets = static_cast<std::size_t>(SwitchTarget::count);
    void remove(std::size_t index) noexcept;
    std::array<int, targets> selected() const noexcept;
    Settings settings;
    std::array<std::uint32_t, Mappings::capacity> held {};
    std::array<std::uint8_t, Mappings::capacity> order {};
    std::size_t moments = 0;
    std::array<int, targets> latched;
};
}
