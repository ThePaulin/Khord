#include "plugin/PluginProcessor.h"
#include "TestSupport.h"

struct PlayHead final : juce::AudioPlayHead
{
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying(playing);
        return p;
    }
};

int main()
{
    KhordProcessor processor;
    CHECK(processor.acceptsMidi() && processor.producesMidi());
    CHECK(!processor.isMidiEffect() && !processor.hasEditor());
    CHECK(processor.getTotalNumInputChannels() == 0);
    CHECK(processor.getTotalNumOutputChannels() == 2);
    processor.prepareToPlay(48000, 512);
    juce::MidiBuffer midi;
    // Match the pinned VST3 wrapper's preparePlugin allocation contract.
    midi.ensureSize(2048);
    const auto* storage = midi.data.getRawDataPointer();
    juce::AudioBuffer<float> audio(2, 512);
    PlayHead playhead;
    processor.setPlayHead(&playhead);
    auto process = [&] {
        for (int c = 0; c < 2; ++c)
            juce::FloatVectorOperations::fill(audio.getWritePointer(c), 1.0f, audio.getNumSamples());
        processor.processBlock(audio, midi);
        CHECK(midi.data.getRawDataPointer() == storage);
        for (int c = 0; c < 2; ++c)
            CHECK(audio.getMagnitude(c, 0, audio.getNumSamples()) == 0.0f);
    };
    midi.addEvent(juce::MidiMessage::noteOn(9, 60, (juce::uint8) 101), 23);
    process();
    CHECK(midi.getNumEvents() == 3);
    int index = 0;
    for (auto e : midi)
    {
        const int notes[] {60, 64, 67};
        CHECK(e.samplePosition == 23 && e.data[0] == 0x90 && e.data[1] == notes[index++]);
        CHECK(e.data[2] == 101);
    }
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(9, 60, (juce::uint8) 0), 100);
    process();
    CHECK(midi.getNumEvents() == 3);
    for (auto e : midi) CHECK(e.data[0] == 0x80 && e.samplePosition == 100);

    for (int block : {1, 17, 64, 257, 512})
    {
        audio.setSize(2, block);
        midi.clear();
        midi.addEvent(juce::MidiMessage::noteOn(1, 127, (juce::uint8) 80), block - 1);
        process();
        CHECK(midi.getNumEvents() == 3);
        for (auto e : midi) CHECK(e.samplePosition == block - 1 && e.data[1] <= 127);
        midi.clear();
        midi.addEvent(juce::MidiMessage::allSoundOff(1), 0);
        process();
        CHECK(midi.getNumEvents() == 3);
    }
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 80), 0);
    playhead.playing = true;
    process();
    midi.clear();
    playhead.playing = false;
    process();
    CHECK(midi.getNumEvents() == 3);

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 80), 0);
    process();
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    CHECK(state.getSize() == 4);
    processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    midi.clear();
    process();
    CHECK(midi.getNumEvents() == 3);
    midi.clear();
    process();
    CHECK(midi.isEmpty());

    // A long SysEx is consumed using metadata, with no message copy/passthrough.
    std::array<juce::uint8, 1000> sysex {};
    midi.addEvent(juce::MidiMessage::createSysExMessage(sysex.data(), (int)sysex.size()), 0);
    process();
    CHECK(midi.isEmpty());
    for (int i = 0; i < 33; ++i)
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 80), 0);
    process();
    CHECK(midi.isEmpty()); // Entire overloaded block rejected before ownership changes.

    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 80), 0);
    process();
    midi.clear();
    audio.setSize(2, 0);
    processor.reset();
    process();
    CHECK(midi.isEmpty());
    audio.setSize(2, 64);
    process();
    CHECK(midi.getNumEvents() == 3);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 80), 0);
    process();
    midi.clear();
    processor.processBlockBypassed(audio, midi);
    CHECK(midi.getNumEvents() == 3);
    midi.clear();
    processor.processBlockBypassed(audio, midi);
    CHECK(midi.isEmpty());

    // Dense blocks repeatedly hit maximum expansion without growing wrapper storage.
    for (int block = 0; block < 500; ++block)
    {
        midi.clear();
        for (int i = 0; i < 32; ++i)
            midi.addEvent(juce::MidiMessage::noteOn((i % 16) + 1, (i + block) % 128,
                                                  (juce::uint8) 80), i);
        process();
        CHECK(midi.getNumEvents() == (block == 0 ? 189 : 192));
    }
    midi.clear();
    for (int i = 0; i < 33; ++i)
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 80), 0);
    process();
    CHECK(midi.getNumEvents() == 3); // Overload flushes previously owned notes.
    midi.clear();
    process();
    CHECK(midi.isEmpty());
    processor.setPlayHead(nullptr);
    std::cout << "Processor: silent buses, MIDI, offsets, variable/zero blocks, stop, panic, "
                 "state, bypass, SysEx, overload and stable MIDI storage passed\n";
}
