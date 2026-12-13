#include "Keyswitches.h"

namespace khord
{
bool valid(const MidiSource& source) noexcept
{
    if (source.channel < 1 || source.channel > midiChannels || source.number < 0 || source.number > 127) return false;
    if (source.type == MidiSourceType::note) return true;
    // Channel-mode All Sound Off and All Notes Off retain their panic behavior.
    return source.type == MidiSourceType::controller && source.number != 120 && source.number != 123;
}

bool valid(const MidiBindings& bindings) noexcept
{
    for (std::size_t i = 0; i < bindings.size(); ++i)
    {
        const auto& source = bindings[i];
        if (source.type == MidiSourceType::none)
        {
            if (source.channel != 0 || source.number != 0) return false;
            continue;
        }
        if (!valid(source)) return false;
        for (std::size_t j = 0; j < i; ++j)
            if (source == bindings[j]) return false;
    }
    return true;
}

int midiValue(const Settings& s, MidiTarget target) noexcept
{
    switch (target)
    {
        case MidiTarget::harmonyMode: return static_cast<int>(s.harmony.mode);
        case MidiTarget::tonic: return s.harmony.tonic;
        case MidiTarget::scale: return static_cast<int>(s.harmony.scale);
        case MidiTarget::quality: return static_cast<int>(s.harmony.quality);
        case MidiTarget::inversion: return s.voicing.inversion;
        case MidiTarget::spread: return s.voicing.spread;
        case MidiTarget::smooth: return s.voicing.smooth;
        case MidiTarget::bass: return s.voicing.autoBass;
        case MidiTarget::sustain: return s.sustain;
        case MidiTarget::divisi: return s.divisi;
        case MidiTarget::keyboard: return static_cast<int>(s.keyboardMode);
        case MidiTarget::playStyle: return static_cast<int>(s.performance.mode);
        case MidiTarget::interval: return s.performance.intervalMs;
        case MidiTarget::gate: return s.performance.gatePercent;
        case MidiTarget::velocity: return s.performance.velocityPercent;
        case MidiTarget::humanTime: return s.performance.humanTimeMs;
        case MidiTarget::humanVelocity: return s.performance.humanVelocity;
        case MidiTarget::mood: return static_cast<int>(s.harmony.mood);
        case MidiTarget::bassRegister: return s.voicing.bassOctave / 12;
        case MidiTarget::outputChannel: return s.outputChannel;
        case MidiTarget::progression: return s.progression.enabled;
        case MidiTarget::ending: return static_cast<int>(s.progression.ending);
        case MidiTarget::length: return s.progression.length;
        case MidiTarget::resetProgression:
        case MidiTarget::count: return 0;
    }
    return 0;
}

void setMidiValue(Settings& s, MidiTarget target, int value) noexcept
{
    switch (target)
    {
        case MidiTarget::harmonyMode: s.harmony.mode = static_cast<Mode>(value); break;
        case MidiTarget::tonic: s.harmony.tonic = value; break;
        case MidiTarget::scale: s.harmony.scale = static_cast<Scale>(value); break;
        case MidiTarget::quality: s.harmony.quality = static_cast<Quality>(value); break;
        case MidiTarget::inversion: s.voicing.inversion = value; break;
        case MidiTarget::spread: s.voicing.spread = value != 0; break;
        case MidiTarget::smooth: s.voicing.smooth = value != 0; break;
        case MidiTarget::bass: s.voicing.autoBass = value != 0; break;
        case MidiTarget::sustain: s.sustain = value != 0; break;
        case MidiTarget::divisi: s.divisi = value != 0; break;
        case MidiTarget::keyboard: s.keyboardMode = static_cast<KeyboardMode>(value); break;
        case MidiTarget::playStyle: s.performance.mode = static_cast<PerformanceMode>(value); break;
        case MidiTarget::interval: s.performance.intervalMs = value; break;
        case MidiTarget::gate: s.performance.gatePercent = value; break;
        case MidiTarget::velocity: s.performance.velocityPercent = value; break;
        case MidiTarget::humanTime: s.performance.humanTimeMs = value; break;
        case MidiTarget::humanVelocity: s.performance.humanVelocity = value; break;
        case MidiTarget::mood: s.harmony.mood = static_cast<Mood>(value); break;
        case MidiTarget::bassRegister: s.voicing.bassOctave = 12 * value; break;
        case MidiTarget::outputChannel: s.outputChannel = value; break;
        case MidiTarget::progression: s.progression.enabled = value != 0; break;
        case MidiTarget::ending: s.progression.ending = static_cast<Cadence>(value); break;
        case MidiTarget::length: s.progression.length = value; break;
        case MidiTarget::resetProgression:
        case MidiTarget::count: break;
    }
}

int mappedMidiValue(MidiTarget target, int oldValue, bool note, int velocity) noexcept
{
    const auto& control = midiControls[static_cast<std::size_t>(target)];
    if (note) return oldValue >= control.last ? control.first : oldValue + 1;
    return control.first + ((control.last - control.first) * velocity + 63) / 127;
}
}
