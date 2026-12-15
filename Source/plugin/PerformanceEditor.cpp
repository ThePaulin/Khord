#include "PerformanceEditor.h"
#include "OrchestrationPanel.h"
#include "PalettePanel.h"
#include "PresetPanel.h"

#include <cmath>
#include <functional>
#include <type_traits>

namespace
{
const juce::Colour ivory(0xffe6d9bd), charcoal(0xff292a2b), panel(0xff353637), amber(0xffffb340);
const juce::Colour teal(0xff49c5b1), orange(0xffe77735), violet(0xffbba0e8), blue(0xff9bc6fb);
const juce::Colour activeSwitch(0xffcfff56), suggestionGreen(0xff6ddd66);
constexpr std::array suggestionOpacities {1.0f, 0.9f, 0.8f, 0.7f};
using Suggestions = std::array<khord::Suggestion, suggestionOpacities.size()>;
constexpr std::array inversionNames {"Root position", "First", "Second", "Third", "Fourth", "Fifth", "Sixth"};

juce::Font face(float size, bool bold = false)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}

juce::String noteName(int note)
{
    return juce::String(khord::pitchNames[static_cast<std::size_t>(note % 12)]) + juce::String(note / 12 - 1);
}

juce::String switchName(const khord::Mapping& mapping)
{
    const auto value = static_cast<std::size_t>(mapping.value);
    if (mapping.target == khord::SwitchTarget::quality) return khord::qualityNames[value];
    if (mapping.target == khord::SwitchTarget::inversion)
        return value == 0 ? inversionNames[0] : juce::String(inversionNames[value]) + " inversion";
    return juce::String(khord::switchTargets[static_cast<std::size_t>(mapping.target)])
        + (mapping.value != 0 ? " on" : " off");
}

void caption(juce::Label& label, const juce::String& text)
{
    label.setText(text, juce::dontSendNotification);
    label.setColour(juce::Label::textColourId, ivory);
    label.setFont(face(13.0f, true));
    label.setBorderSize({0, 0, 0, 0});
}

void identify(juce::Component& control, const juce::String& name, const juce::String& tooltip)
{
    control.setName(name);
    control.setTitle(name);
    control.setDescription(tooltip);
    if (auto* client = dynamic_cast<juce::SettableTooltipClient*>(&control)) client->setTooltip(tooltip);
}

template <typename Names>
void populate(juce::ComboBox& box, const Names& names)
{
    int id = 1;
    for (const auto* name : names) box.addItem(name, id++);
}

template <typename Widget>
class Learnable final : public Widget
{
public:
    std::function<void(juce::Component&)> learnMenu;

    void mouseDown(const juce::MouseEvent& event) override
    {
        menuClick = learnMenu && event.mods.isPopupMenu();
        if (menuClick) learnMenu(*this);
        else Widget::mouseDown(event);
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (!menuClick) Widget::mouseDrag(event);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        if (!menuClick) Widget::mouseUp(event);
        menuClick = false;
    }

private:
    bool menuClick = false;
};

void drawPanel(juce::Graphics& g, juce::Rectangle<int> bounds)
{
    g.setColour(panel);
    g.fillRoundedRectangle(bounds.toFloat(), 6.0f);
    g.setColour(ivory.withAlpha(0.17f));
    g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 6.0f, 1.0f);
}

class HardwareLook final : public juce::LookAndFeel_V4
{
public:
    HardwareLook()
    {
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1e2021));
        setColour(juce::ComboBox::outlineColourId, ivory.withAlpha(0.45f));
        setColour(juce::ComboBox::textColourId, ivory);
        setColour(juce::ComboBox::arrowColourId, amber);
        setColour(juce::PopupMenu::backgroundColourId, charcoal);
        setColour(juce::PopupMenu::textColourId, ivory);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, teal);
        setColour(juce::PopupMenu::highlightedTextColourId, charcoal);
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff414243));
        setColour(juce::TextButton::buttonOnColourId, teal);
        setColour(juce::TextButton::textColourOffId, ivory);
        setColour(juce::TextButton::textColourOnId, charcoal);
        setColour(juce::ToggleButton::textColourId, ivory);
        setColour(juce::ToggleButton::tickColourId, teal);
        setColour(juce::ToggleButton::tickDisabledColourId, ivory.withAlpha(0.5f));
        setColour(juce::ScrollBar::thumbColourId, ivory.withAlpha(0.55f));
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        LookAndFeel_V4::positionComboBoxText(box, label);
        if (box.getProperties().contains("compactMidiChannel"))
        {
            label.setBorderSize({0, 2, 0, 0});
            label.setFont(face(13.0f));
        }
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& colour,
                              bool hover, bool down) override
    {
        const auto bounds = button.getLocalBounds().toFloat().reduced(1);
        auto background = down ? colour.darker(0.2f) : colour;
        if (hover && !down) background = background.brighter(0.12f);
        g.setColour(background);
        g.fillRoundedRectangle(bounds, 4);
        g.setColour(button.hasKeyboardFocus(false) ? amber : ivory.withAlpha(0.32f));
        g.drawRoundedRectangle(bounds, 4, button.hasKeyboardFocus(false) ? 2.0f : 1.0f);
        g.setColour(juce::Colours::black.withAlpha(0.25f));
        g.fillRect(bounds.withTrimmedTop(bounds.getHeight() - 4).reduced(3, 0));
    }
};

class Key final : public juce::TextButton
{
public:
    Key(PerformanceProcessor& processor, int noteNumber, bool accidental)
        : juce::TextButton(noteName(noteNumber)), midi(noteNumber), black(accidental)
    {
        identify(*this, noteName(midi) + " MIDI " + juce::String(midi), "Hold to play or activate a keyswitch.");
        setExplicitFocusOrder(midi + 1);
        setTriggeredOnMouseDown(true);
        onStateChange = [this, &processor]
        {
            const auto pressed = isDown();
            if (pressed == sounding) return;
            sounding = pressed;
            processor.uiNote(midi, pressed);
        };
    }

    void showRole(int currentRole, bool inKey, bool enabled, const juce::String& assignment, bool highlightSwitch,
                  int rank)
    {
        if (role == currentRole && guided == inKey && isEnabled() == enabled
            && switchAssignment == assignment && neonSwitch == highlightSwitch && suggestionRank == rank) return;
        setEnabled(enabled);
        role = currentRole;
        guided = inKey;
        switchAssignment = assignment;
        neonSwitch = highlightSwitch;
        suggestionRank = rank;
        juce::String description = enabled ? "Hold to play." : "Outside the playable C5 octave.";
        if (role & 1) description = "Keyswitch: " + assignment + ".";
        if (role & 2) description += " Switch active.";
        if (role & 4) description += " Active trigger.";
        if (role & 8) description += " Generated note.";
        if (role & 16) description += " Outside the selected scale or voicing range.";
        if (guided) description += " In scale.";
        if (suggestionRank > 0) description += " Chord suggestion " + juce::String(suggestionRank) + ".";
        setTooltip(description);
        setDescription(description);
        repaint();
    }

    void release() { if (isDown()) setState(buttonNormal); }

    void focusLost(FocusChangeType cause) override
    {
        juce::TextButton::focusLost(cause);
        release();
    }

    void paintButton(juce::Graphics& g, bool hover, bool pressed) override
    {
        auto fill = black ? juce::Colour(0xff16191a) : ivory;
        const auto bounds = getLocalBounds().reduced(1);
        if (suggestionRank > 0)
            fill = fill.overlaidWith(suggestionGreen.withAlpha(suggestionOpacities[suggestionRank - 1]));
        g.setColour(pressed || hover ? fill.interpolatedWith(teal, pressed ? 0.35f : 0.16f) : fill);
        g.fillRoundedRectangle(bounds.toFloat(), 3);
        g.setColour(hasKeyboardFocus(false) ? amber : juce::Colours::black.withAlpha(0.65f));
        g.drawRoundedRectangle(bounds.toFloat().reduced(0.5f), 3, hasKeyboardFocus(false) ? 2.0f : 1.0f);
        auto markers = bounds.reduced(2, 3);
        const auto mark = [&](juce::Colour colour, const char* letter)
        {
            const auto row = markers.removeFromTop(13);
            g.setColour(colour);
            g.fillRect(row.reduced(1, 0));
            g.setColour(charcoal);
            g.setFont(face(10, true));
            g.drawText(letter, row, juce::Justification::centred);
        };
        if (role & 1) mark(neonSwitch ? activeSwitch : violet, role & 2 ? "S*" : "S");
        if (role & 4) mark(teal, "T");
        if (role & 8) mark(blue, "O");
        if (role & 16) mark(orange, "!");
        if (guided)
        {
            g.setColour(black ? teal : teal.darker(0.45f));
            g.fillEllipse(bounds.getCentreX() - 2.5f, bounds.getBottom() - 25.0f, 5, 5);
        }
        g.setColour(black && suggestionRank == 0 ? ivory : charcoal);
        g.setFont(face(black ? 9 : 11, true));
        g.drawFittedText(getButtonText(), bounds.withTrimmedTop(bounds.getHeight() - 17), juce::Justification::centred, 1, 0.65f);
        if (!isEnabled() && role == 0 && suggestionRank == 0)
        {
            g.setColour(charcoal.withAlpha(0.48f));
            g.fillRoundedRectangle(bounds.toFloat(), 3);
        }
    }

private:
    int midi, role = 0, suggestionRank = 0;
    juce::String switchAssignment;
    bool black, sounding = false, guided = false, neonSwitch = false;
};

class Keyboard final : public juce::Component
{
public:
    static constexpr int compactHeight = 100, normalHeight = 112;
    static constexpr int maxLabelHeight = 360;

    explicit Keyboard(PerformanceProcessor& processor)
    {
        for (int note = 0; note < 128; ++note)
        {
            const auto black = isAccidental(note);
            auto key = std::make_unique<Key>(processor, note, black);
            addAndMakeVisible(*key);
            if (!black) key->toBack();
            keys[note] = std::move(key);
        }
        layoutKeys();
    }

    void setOctaveLayout(bool singleOctave)
    {
        compact = singleOctave;
        layoutKeys();
    }

    void setLabelHeight(int height)
    {
        if (labelHeight == height) return;
        const bool keyHeightChanged = (labelHeight == 0) != (height == 0);
        labelHeight = height;
        if (keyHeightChanged) layoutKeys();
        else fitLabels();
        repaint();
    }

    void layoutKeys()
    {
        // Fit C2–B5 at the minimum editor width so all default switches are visible.
        const int width = compact ? 27 : 30;
        keysHeight = compact && labelHeight > 0 ? compactHeight : normalHeight;
        int x = 0;
        for (int note = 0; note < 128; ++note)
        {
            positions[note] = x;
            if (isAccidental(note))
                keys[note]->setBounds(x - width / 3, 0, 2 * width / 3, keysHeight * 9 / 14);
            else
            {
                keys[note]->setBounds(x, 0, width, keysHeight);
                x += width;
            }
        }
        pianoWidth = x;
        fitLabels();
    }

    void show(const khord::ChordSnapshot& snapshot, const khord::Settings& config, const Suggestions& suggestions)
    {
        const auto& mappings = config.activeMappings();
        if (!(namedMappings == mappings))
        {
            namedMappings = mappings;
            names.fill({});
            for (std::size_t i = 0; i < mappings.count; ++i)
                names[mappings.entries[i].note] = switchName(mappings.entries[i]);
            fitLabels();
            repaint();
        }
        if (switchIndicators != snapshot.switches)
        {
            switchIndicators = snapshot.switches;
            repaint();
        }
        std::array<int, 128> roles {};
        if (!config.freePlay() || config.singleOctave())
        {
            for (std::size_t i = 0; i < mappings.count; ++i)
            {
                const auto note = mappings.entries[i].note;
                roles[note] = snapshot.switches[note] == 2 ? 3 : 1;
            }
        }
        if (snapshot.trigger >= 0) roles[snapshot.trigger] |= 4;
        if (snapshot.rejected >= 0) roles[snapshot.rejected] |= 16;
        for (std::size_t i = 0; i < snapshot.generated.size; ++i) roles[snapshot.generated.notes[i]] |= 8;
        std::array<int, 128> suggestionRanks {};
        for (std::size_t i = 0; i < suggestions.size(); ++i)
        {
            const auto root = suggestions[i].root;
            if (root >= 0 && root < static_cast<int>(suggestionRanks.size()))
                suggestionRanks[root] = static_cast<int>(i) + 1;
        }
        for (int note = 0; note < 128; ++note)
        {
            const bool enabled = !config.singleOctave() || khord::inPlayableOctave(note) || (roles[note] & 1);
            if (snapshot.manualInputs[note]) roles[note] |= 4;
            if (snapshot.manualOutputs[note]) roles[note] |= 8;
            keys[note]->showRole(roles[note], enabled && !config.freePlay()
                && config.harmony.mode != khord::Mode::free && khord::inScale(note, config.harmony), enabled,
                names[note], config.singleOctave() && (roles[note] & 2) != 0, suggestionRanks[note]);
        }
    }

    void paint(juce::Graphics& g) override
    {
        if (labelHeight == 0) return;
        g.setColour(juce::Colour(0xff222324));
        g.fillRect(0, keysHeight, getWidth(), labelHeight);
        const auto style = labelStyle();
        const auto regular = face(style.fontSize);
        const auto bold = face(style.fontSize, true);
        for (std::size_t i = 0; i < namedMappings.count; ++i)
        {
            const auto note = namedMappings.entries[i].note;
            const auto active = switchIndicators[note] == 2;
            const auto x = static_cast<float>(keys[note]->getBounds().getCentreX());
            const auto y = static_cast<float>(keysHeight);
            const auto lead = style.leadFor(note);
            const auto labelOrigin = juce::Point<float>{x + lead * style.run, y + 5.0f + lead * style.rise};
            juce::Path connector;
            connector.startNewSubPath(x, y);
            connector.lineTo(x, y + 5.0f);
            connector.lineTo(labelOrigin);
            g.setColour(active ? activeSwitch : violet.withAlpha(0.72f));
            g.strokePath(connector, juce::PathStrokeType(active ? 2.0f : 1.0f));

            const juce::Graphics::ScopedSaveState state(g);
            g.addTransform(juce::AffineTransform::rotation(style.angle).translated(labelOrigin));
            g.setColour(active ? activeSwitch : violet);
            g.setFont(active ? bold : regular);
            g.drawText(names[note], LabelStyle::textGap, -style.textHeight / 2, style.textWidth, style.textHeight,
                       juce::Justification::centredLeft, false);
        }
    }

    void releaseAll() { for (auto& key : keys) key->release(); }
    int positionOf(int note) const { return positions[note]; }
    int noteAt(int x) const
    {
        for (int note = 127; note >= 0; --note)
            if (positions[note] <= x) return note;
        return 0;
    }

private:
    struct LabelStyle
    {
        static constexpr float angle = juce::degreesToRadians(62.0f);
        static constexpr int textGap = 3;
        float fontSize, stagger;
        int textWidth, textHeight;
        float run = std::cos(angle), rise = std::sin(angle);

        float leadFor(int note) const { return 4.0f + (note % 2 != 0 ? stagger : 0.0f); }
    };

    LabelStyle labelStyle() const
    {
        constexpr float minHeight = 96.0f;
        const auto height = std::max(minHeight, static_cast<float>(labelHeight));
        const auto scale = (height - minHeight) / (maxLabelHeight - minHeight);
        const auto fontSize = juce::jmap(scale, 11.5f, 20.5f);
        // Stagger adjacent labels further along their lines as the type grows.
        return {fontSize, juce::jmap(scale, 8.0f, 160.0f),
                juce::roundToInt(fontSize * 9.6f), juce::roundToInt(fontSize) + 3};
    }

    void fitLabels()
    {
        int width = pianoWidth;
        if (labelHeight > 0)
        {
            const auto style = labelStyle();
            // Keep the longest label scrollable even at the right edge of the piano.
            for (std::size_t i = 0; i < namedMappings.count; ++i)
            {
                const auto note = namedMappings.entries[i].note;
                const auto reach = (style.leadFor(note) + LabelStyle::textGap + style.textWidth) * style.run
                    + style.textHeight * 0.5f * style.rise;
                width = std::max(width, keys[note]->getBounds().getCentreX() + static_cast<int>(std::ceil(reach)));
            }
        }
        setSize(width, keysHeight + labelHeight);
    }

    static bool isAccidental(int note)
    {
        const auto pitch = note % 12;
        return pitch == 1 || pitch == 3 || pitch == 6 || pitch == 8 || pitch == 10;
    }
    std::array<std::unique_ptr<Key>, 128> keys;
    std::array<int, 128> positions {};
    std::array<juce::String, 128> names;
    std::array<std::uint8_t, 128> switchIndicators {};
    khord::Mappings namedMappings;
    int labelHeight = 0, keysHeight = normalHeight, pianoWidth = 0;
    bool compact = false;
};
}

class PerformanceEditor::Interface final : public juce::Component, private juce::TableListBoxModel,
                                           private juce::FocusChangeListener
{
    using Sections = khord::presets::PerformanceSections;
    enum class Page { performance, settings, presets, orchestration, palette };

public:
    explicit Interface(PerformanceProcessor& p)
        : processor(p), keyboard(p), presetPanel(p), orchestrationPanel(p), palettePanel(p)
    {
        setLookAndFeel(&look);
        caption(brand, "Khord");
        brand.setFont(face(33, true));
        caption(subtitle, "MIDI CHORD GENERATOR");
        addAndMakeVisible(brand);
        addAndMakeVisible(subtitle);
        setupButton(settingsButton, "Settings", "Open MIDI, keyswitch and display settings.", [&] { showPage(Page::settings); });
        setupButton(back, "Performance", "Return to the keyboard.", [&] { showPage(Page::performance); });
        setupButton(presetsButton, "Presets", "Open the preset library.", [&] { showPage(Page::presets); });
        setupButton(orchestrationButton, "Orchestration", "Arrange a MIDI sketch for orchestral instruments.",
                    [&] { showPage(Page::orchestration); });
        setupButton(paletteButton, "Palette", "Create and export variations of a MIDI melody.",
                    [&] { showPage(Page::palette); });
        addAndMakeVisible(presetPanel);
        orchestrationView.setViewedComponent(&orchestrationPanel, false);
        paletteView.setViewedComponent(&palettePanel, false);
        for (auto* view : {&orchestrationView, &paletteView})
        {
            view->setScrollBarsShown(true, false);
            addAndMakeVisible(*view);
        }
        orchestrationPanel.layoutChanged = [this] { resized(); };
        palettePanel.layoutChanged = [this] { resized(); };
        setupButton(panic, "Panic", "Send note-offs and clear held triggers.", [&] { processor.panic(); keyboard.releaseAll(); });
        panic.setColour(juce::TextButton::buttonColourId, orange.darker(0.55f));
        caption(mainDisplay, "Ready");
        mainDisplay.setFont(face(48, true));
        mainDisplay.setColour(juce::Label::textColourId, amber);
        caption(noteDisplay, {});
        noteDisplay.setFont(face(18));
        caption(legend, "S  Switch   S*  Active switch   T  Trigger   O  Output   !  Rejected");
        caption(mappingStatus, {});
        mappingStatus.setFont(face(13));
        caption(mappingHeader, "KEYSWITCH MAPPING");
        caption(mappingHint, "Assigned notes are reserved for switches and will not trigger chords.");
        mappingHint.setFont(face(13));

        control(mode, "Harmony mode", "Free, Guided, or scale-derived Diatonic chords.", khord::modeNames,
                [&](int i) { modify([&](auto& s) { s.harmony.mode = static_cast<khord::Mode>(i); }); });
        control(tonic, "Key", "Tonic of the selected scale.", khord::pitchNames,
                [&](int i) { modify([&](auto& s) { s.harmony.tonic = i; }); });
        control(scale, "Scale", "Scale used by Guided and Diatonic modes.", khord::scaleNames,
                [&](int i) { modify([&](auto& s) { s.harmony.scale = static_cast<khord::Scale>(i); }); });
        control(quality, "Chord quality", "Chord formula, or chord depth in Diatonic mode.", khord::qualityNames,
                [&](int i) { modify([&](auto& s) { s.harmony.quality = static_cast<khord::Quality>(i); }); });
        control(inversion, "Inversion", "Select which chord tone is lowest above the auto bass.",
                inversionNames,
                [&](int i) { modify([&](auto& s) { s.voicing.inversion = i; }); });

        toggle(spread, "Spread", "Move alternating upper voices up an octave.", [&](bool b) { modify([&](auto& s) { s.voicing.spread = b; }); });
        toggle(smooth, "Voice leading", "Minimize pitch movement from the last voicing.", [&](bool b) { modify([&](auto& s) { s.voicing.smooth = b; }); });
        toggle(bass, "Auto bass", "Add the root in the bass register.", [&](bool b) { modify([&](auto& s) { s.voicing.autoBass = b; }); });
        toggle(sustain, "Sustain", "Hold the current chord after the trigger is released.", [&](bool b) { modify([&](auto& s) { s.sustain = b; }); });
        toggle(divisi, "Divisi", "Send the highest pitch to MIDI channel 1, then one channel per lower pitch. Send CCs to all 16 channels.",
               [&](bool b) { modify([&](auto& s) { s.divisi = b; }); });

        control(keyboardMode, "Keyboard", "Choose the full keyboard or play only C5-B5, with separate keyswitches.",
                khord::keyboardModeNames, [&](int i)
        {
            processor.setKeyboardMode(static_cast<khord::KeyboardMode>(i));
            poll();
        });
        control(performanceMode, "Play style", "Choose how Khord plays chords, or play your own notes with Free Play.",
                khord::performanceNames, [&](int i)
        {
            modify([&](auto& s) { s.performance.mode = static_cast<khord::PerformanceMode>(i); });
            poll();
        });
        numeric(interval, "Step time", "Time between strummed notes or arpeggio steps.", 5, 1000, " ms",
                [&](int i) { modify([&](auto& s) { s.performance.intervalMs = i; }); });
        numeric(gate, "Arp gate", "Duration as a percentage of each arpeggio step.", 10, 100, "%",
                [&](int i) { modify([&](auto& s) { s.performance.gatePercent = i; }); });
        numeric(velocity, "Velocity", "Scale incoming velocity.", 1, 150, "%",
                [&](int i) { modify([&](auto& s) { s.performance.velocityPercent = i; }); });
        numeric(humanTime, "Timing variation", "Maximum timing randomization.", 0, 50, " ms",
                [&](int i) { modify([&](auto& s) { s.performance.humanTimeMs = i; }); });
        numeric(humanVelocity, "Velocity variation", "Maximum velocity randomization.", 0, 30, "",
                [&](int i) { modify([&](auto& s) { s.performance.humanVelocity = i; }); });

        toggle(showSuggestions, "Show suggestions", "Show four chord suggestions in the performance view.",
               [&](bool enabled) { processor.setSuggestionsEnabled(enabled); layoutVisibility(); });
        toggle(captureHistory, "Capture history", "Add played chords to history.",
               [&](bool enabled) { modifyHistory([&](auto& h) { h.enabled = enabled; }); });
        toggle(captureTiming, "Capture timing", "Capture chord onsets and lengths for replay.",
               [&](bool enabled) { modifyHistory([&](auto& h) { h.timing = enabled; }); });
        numeric(historyCapacity, "History capacity", "Maximum number of chords kept in history.", 1, 64, " chords",
                [&](int i) { modifyHistory([&](auto& h) { h.capacity = i; }); });
        control(mood, "Mood", "Shape chord suggestions around the selected key and scale. An asterisk marks a chromatic choice.",
                khord::moodNames, [&](int i)
        {
            modify([&](auto& s) { s.harmony.mood = static_cast<khord::Mood>(i); });
            poll();
        });
        toggle(progression, "Progression", "Guide suggestions toward an ending after a set number of chords.",
               [&](bool enabled) { modify([&](auto& s) { s.progression.enabled = enabled; }); poll(); });
        control(cadence, "Ending", "Cadence suggested at the end of the progression.", khord::cadenceNames,
                [&](int i) { modify([&](auto& s) { s.progression.ending = static_cast<khord::Cadence>(i); }); poll(); });
        control(progressionLength, "Chords", "Total chords, including the first and last.",
                std::array<const char*, 0>{}, [&](int i) { modify([&](auto& s) { s.progression.length = i + 1; }); poll(); });
        for (int length = 1; length <= khord::Progression::maxLength; ++length)
            progressionLength.value.addItem(juce::String(length), length);
        setupButton(resetProgression, "Reset count", "Restart suggestions at chord one.", [&] { processor.resetProgression(); });
        setupButton(cancelMidi, "Cancel learn", "Stop waiting for a MIDI source.", [&] { stopSettingLearn(); });
        caption(progressionCount, {});
        progressionCount.setTitle("Progression count");
        addAndMakeVisible(progressionCount);
        for (std::size_t i = 0; i < suggestionButtons.size(); ++i)
        {
            auto& button = suggestionButtons[i];
            button.setTriggeredOnMouseDown(true);
            button.setColour(juce::TextButton::buttonColourId, teal.darker(0.56f));
            identify(button, "Chord suggestion " + juce::String(static_cast<int>(i + 1)), "Hold to play this suggestion.");
            button.onStateChange = [this, i]
            {
                const bool down = suggestionButtons[i].isDown();
                if (down == suggestionHeld[i]) return;
                if (down) playingSuggestions[i] = suggested[i];
                suggestionHeld[i] = down;
                processor.triggerSuggestion(playingSuggestions[i], down);
                if (!down && suggested[i].root < 0) suggestionsInitialized = false;
            };
            addAndMakeVisible(button);
        }
        const auto sections = processor.readSections();
        section(harmonySection, "Harmony", "Show or collapse harmony, key, scale, chord quality and inversion.",
                sections, &Sections::harmony);
        section(readoutSection, "Chord readout", "Show or collapse the current chord and notes.",
                sections, &Sections::readout);
        section(playSection, "Play controls", "Show or collapse the voicing and play style controls.",
                sections, &Sections::playControls);
        section(suggestionsSection, "Suggestions", "Show or collapse the chord suggestions.",
                sections, &Sections::suggestions);
        section(historySection, "History", "Show or collapse the chord history.",
                sections, &Sections::history);
        section(labelsSection, "Keyswitch labels", "Show or collapse C5 Only keyswitch labels.",
                sections, &Sections::keyswitchLabels);
        setupButton(replayAll, "Replay all", "Replay the captured sequence.", [&] { processor.toggleHistoryPlayback(); });
        setupButton(clearHistory, "Clear", "Clear captured chords.", [&] { processor.clearHistory(); });
        historyView.setViewedComponent(&historyRow, false);
        historyView.setScrollBarsShown(false, true);
        historyView.setScrollBarThickness(10);
        addAndMakeVisible(historyView);
        caption(historyHint, "No chords captured yet.");
        historyRow.addAndMakeVisible(historyHint);


        control(inputChannel, "MIDI input", "Filter physical MIDI by channel.", std::array{"Omni"},
                [&](int i) { modify([&](auto& s) { s.inputChannel = i; }); });
        control(outputChannel, "MIDI output", "Channel for editor notes, generated chords and chord-mode CCs when Divisi is off.", std::array<const char*, 0>{},
                [&](int i) { modify([&](auto& s) { s.outputChannel = i + 1; }); });
        for (int i = 1; i <= 16; ++i)
        {
            inputChannel.value.addItem("Channel " + juce::String(i), i + 1);
            outputChannel.value.addItem("Channel " + juce::String(i), i);
        }
        control(bassRegister, "Bass register", "Octave used by auto bass and tonic pedals.", std::array<const char*, 0>{},
                [&](int i) { modify([&](auto& s) { s.voicing.bassOctave = i * 12; }); });
        for (int i = 0; i <= 9; ++i)
            bassRegister.value.addItem(noteName(i * 12) + " to " + noteName(i * 12 + 11), i + 1);
        control(displayScale, "UI scale", "Scale the editor controls.", std::array{"75%", "100%", "125%", "150%"},
                [&](int i) { processor.setUiScale(75 + i * 25); if (auto* owner = getParentComponent()) owner->resized(); });
        control(globalSwitch, "Switch default", "Behavior for mappings set to Default.", std::array{"Latch", "Momentary"},
                [&](int i) { modify([&](auto& s) { s.activeMappings().defaultMode = static_cast<khord::SwitchMode>(i + 1); }); });

        identify(mappingTable, "Keyswitch mapping table", "Select a row to edit its MIDI note, function, value and behavior.");
        mappingTable.setModel(this);
        mappingTable.getHeader().addColumn("MIDI note", 1, 135);
        mappingTable.getHeader().addColumn("Function", 2, 190);
        mappingTable.getHeader().addColumn("Value", 3, 170);
        mappingTable.getHeader().addColumn("Behavior", 4, 150);
        mappingTable.setColour(juce::ListBox::backgroundColourId, charcoal);
        addAndMakeVisible(mappingTable);
        setupButton(addMapping, "New mapping", "Create a keyswitch assignment.", [&]
        {
            const auto config = processor.readSettings();
            selected = static_cast<int>(config.activeMappings().count);
            refreshMapping(config);
        });
        control(mappingFunction, "Function", "Setting controlled by this keyswitch.", khord::switchTargets,
                [&](int) { fillMappingValues(0); });
        control(mappingValue, "Value", "Value applied by this keyswitch.", std::array<const char*, 0>{}, [](int) {});
        control(mappingMode, "Behavior", "Override the global default for this keyswitch.", khord::switchModes, [](int) {});
        control(mappingNote, "MIDI note", "Numeric trigger, from MIDI 0 to 127.", std::array<const char*, 0>{}, [](int) {});
        for (int note = 0; note < 128; ++note)
            mappingNote.value.addItem(juce::String(note) + "  " + noteName(note), note + 1);

        setupButton(apply, "Apply", "Apply changes to this mapping.", [&] { saveMapping(); });
        setupButton(remove, "Remove", "Remove the selected mapping.", [&]
        {
            auto s = processor.readSettings();
            auto& mappings = s.activeMappings();
            if (selected < 0 || static_cast<std::size_t>(selected) >= mappings.count) return;
            for (auto i = static_cast<std::size_t>(selected + 1); i < mappings.count; ++i)
                mappings.entries[i - 1] = mappings.entries[i];
            --mappings.count;
            selected = 0;
            processor.updateSettings(s);
            refreshMapping(s);
            mappingStatus.setText("Mapping removed.", juce::dontSendNotification);
        });
        setupButton(learn, "Learn note", "Capture the next physical MIDI note.", [&]
        {
            stopSettingLearn();
            processor.armLearn(true);
            mappingStatus.setText("Play a MIDI note, then apply the mapping.", juce::dontSendNotification);
        });

        using Target = khord::MidiTarget;
        enableLearn(mode.value, Target::harmonyMode);
        enableLearn(tonic.value, Target::tonic);
        enableLearn(scale.value, Target::scale);
        enableLearn(quality.value, Target::quality);
        enableLearn(inversion.value, Target::inversion);
        enableLearn(spread, Target::spread);
        enableLearn(smooth, Target::smooth);
        enableLearn(bass, Target::bass);
        enableLearn(sustain, Target::sustain);
        enableLearn(divisi, Target::divisi);
        enableLearn(keyboardMode.value, Target::keyboard);
        enableLearn(performanceMode.value, Target::playStyle);
        enableLearn(interval.value, Target::interval);
        enableLearn(gate.value, Target::gate);
        enableLearn(velocity.value, Target::velocity);
        enableLearn(humanTime.value, Target::humanTime);
        enableLearn(humanVelocity.value, Target::humanVelocity);
        enableLearn(mood.value, Target::mood);
        enableLearn(bassRegister.value, Target::bassRegister);
        enableLearn(outputChannel.value, Target::outputChannel);
        enableLearn(progression, Target::progression);
        enableLearn(cadence.value, Target::ending);
        enableLearn(progressionLength.value, Target::length);
        enableLearn(resetProgression, Target::resetProgression);

        keyboardView.setViewedComponent(&keyboard, false);
        keyboardView.setScrollBarsShown(false, true);
        keyboardView.setScrollBarThickness(12);
        addAndMakeVisible(keyboardView);
        setupButton(lo, "Octave -", "Scroll down by an octave.", [&] { changeOctave(-1); });
        setupButton(hi, "Octave +", "Scroll up by an octave.", [&] { changeOctave(1); });

        for (auto* item : {&mainDisplay, &noteDisplay, &legend, &transposeLabel, &mappingStatus, &mappingHeader, &mappingHint})
            addAndMakeVisible(*item);
        caption(transposeLabel, "Transpose 0");
        refreshMapping(processor.readSettings());
        refreshHistory();
        keyboardView.setViewPosition(keyboard.positionOf(48), 0);
        showPage(p.readPalette().pageOpen ? Page::palette
                 : p.orchestrationSession().pageOpen ? Page::orchestration : Page::performance, false);
        juce::Desktop::getInstance().addFocusChangeListener(this);
    }

    ~Interface() override
    {
        juce::Desktop::getInstance().removeFocusChangeListener(this);
        release();
        processor.armLearn(false);
        mappingTable.setModel(nullptr);
        setLookAndFeel(nullptr);
    }

    void poll()
    {
        const auto palette = processor.readPalette();
        if (palette.pageOpen != (page == Page::palette))
        {
            showPage(palette.pageOpen ? Page::palette : Page::performance, false);
            return;
        }
        const auto preview = processor.midiPreview().read();
        if (page == Page::palette)
        {
            palettePanel.refresh(palette);
            palettePanel.updatePlayback(preview);
        }
        if (page == Page::orchestration) orchestrationPanel.updatePlayback(preview);
        pollSettingLearn();
        const auto state = processor.presetState();
        const auto& config = state.preset.settings;
        const auto presetTitle = "Presets  |  " + state.preset.name + (state.dirty ? "  *" : "");
        if (presetsButton.getButtonText() != presetTitle)
        {
            presetsButton.setButtonText(presetTitle);
            presetsButton.setTitle(presetTitle);
        }
        const int learned = processor.takeLearnedNote();
        if (learned >= 0)
        {
            mappingNote.value.setSelectedId(learned + 1, juce::dontSendNotification);
            mappingStatus.setText("Captured MIDI " + juce::String(learned) + ". Apply to save.", juce::dontSendNotification);
        }

        select(mode, static_cast<int>(config.harmony.mode));
        select(keyboardMode, static_cast<int>(config.keyboardMode));
        select(tonic, config.harmony.tonic);
        select(scale, static_cast<int>(config.harmony.scale));
        select(mood, static_cast<int>(config.harmony.mood));
        mood.value.setEnabled(!config.freePlay());
        const bool showProgressionControls = config.progression.enabled && !config.freePlay();
        if (progressionControlsVisible != showProgressionControls)
        {
            progressionControlsVisible = showProgressionControls;
            layoutVisibility();
        }
        progression.setEnabled(!config.freePlay());
        progression.setToggleState(config.progression.enabled, juce::dontSendNotification);
        select(cadence, static_cast<int>(config.progression.ending));
        select(progressionLength, config.progression.length - 1);
        select(quality, static_cast<int>(config.harmony.quality));
        select(inversion, config.voicing.inversion);
        select(inputChannel, config.inputChannel);
        select(outputChannel, config.outputChannel - 1);
        outputChannel.value.setEnabled(!config.divisi);
        select(bassRegister, config.voicing.bassOctave / 12);
        select(globalSwitch, static_cast<int>(config.activeMappings().defaultMode) - 1);
        select(displayScale, (processor.getUiScale() - 75) / 25);
        spread.setToggleState(config.voicing.spread, juce::dontSendNotification);
        smooth.setToggleState(config.voicing.smooth, juce::dontSendNotification);
        bass.setToggleState(config.voicing.autoBass, juce::dontSendNotification);
        sustain.setToggleState(config.sustain, juce::dontSendNotification);
        divisi.setToggleState(config.divisi, juce::dontSendNotification);
        if (config.keyboardMode != shownKeyboardMode)
        {
            shownKeyboardMode = config.keyboardMode;
            selected = 0;
            keyboard.setOctaveLayout(config.singleOctave());
            keyboardView.setViewPosition(keyboard.positionOf(config.singleOctave() ? khord::qualitySwitchStart : 48), 0);
            identify(lo, "Octave -", config.singleOctave() ? "Transpose C5 down an octave." : "Scroll down by an octave.");
            identify(hi, "Octave +", config.singleOctave() ? "Transpose C5 up an octave." : "Scroll up by an octave.");
            refreshMapping(config);
            layoutVisibility();
        }
        else if (!(config.activeMappings() == shownMappings)) refreshMapping(config);
        const auto octaves = config.transposeOctaves;
        transposeLabel.setText("Transpose " + juce::String(octaves > 0 ? "+" : "") + juce::String(octaves), juce::dontSendNotification);
        lo.setEnabled(!config.singleOctave() || octaves > khord::minTransposeOctaves);
        hi.setEnabled(!config.singleOctave() || octaves < khord::maxTransposeOctaves);
        select(performanceMode, static_cast<int>(config.performance.mode));
        setNumber(interval, config.performance.intervalMs);
        setNumber(gate, config.performance.gatePercent);
        setNumber(velocity, config.performance.velocityPercent);
        setNumber(humanTime, config.performance.humanTimeMs);
        setNumber(humanVelocity, config.performance.humanVelocity);
        const auto preferences = processor.readHistoryOptions();
        captureHistory.setToggleState(preferences.enabled, juce::dontSendNotification);
        captureTiming.setToggleState(preferences.timing, juce::dontSendNotification);
        showSuggestions.setToggleState(processor.getSuggestionsEnabled(), juce::dontSendNotification);
        setNumber(historyCapacity, preferences.capacity);
        if (processor.takeHistory(history))
        {
            refreshHistory();
            orchestrationPanel.setHistory(history);
        }
        const bool updated = processor.takeSnapshot(snapshot);
        const auto playback = snapshot.historyPlayback;
        const auto* replayLabel = playback == khord::HistoryPlayback::playing ? "Pause"
            : playback == khord::HistoryPlayback::paused ? "Resume" : "Replay all";
        if (replayAll.getButtonText() != replayLabel)
        {
            replayAll.setButtonText(replayLabel);
            identify(replayAll, replayLabel, playback == khord::HistoryPlayback::playing ? "Pause history playback."
                : playback == khord::HistoryPlayback::paused ? "Resume history playback." : "Replay the captured sequence.");
        }
        replayAll.setEnabled(!config.freePlay() && (history.count != 0 || playback != khord::HistoryPlayback::idle));
        for (auto& button : historyButtons) button->setEnabled(!config.freePlay());
        const int played = config.progression == snapshot.progression ? snapshot.progressionPlayed : 0;
        progressionCount.setText(juce::String(played) + " / " + juce::String(config.progression.length) + " played",
                                 juce::dontSendNotification);
        updateSuggestions(config, updated);
        const bool showSuggestionKeys = mood.value.isVisible() && processor.getSuggestionsEnabled() && !config.freePlay();
        keyboard.show(snapshot, config, showSuggestionKeys ? suggested : Suggestions{});
        juce::String title = config.freePlay() ? "Free Play" : "Ready";
        juce::String notes;
        if (!config.freePlay() && snapshot.trigger >= 0)
        {
            title = noteName(snapshot.trigger) + "  "
                + (snapshot.diatonic ? "Diatonic" : khord::qualityNames[static_cast<std::size_t>(snapshot.quality)]);
            for (std::size_t i = 0; i < snapshot.pitches.size; ++i)
                notes << (i == 0 ? "" : "   ") << noteName(snapshot.pitches.notes[i]);
            if (snapshot.sustained) notes << "   |   Sustained";
        }
        if (snapshot.rejected >= 0) notes << (notes.isEmpty() ? "" : "   |   ") << noteName(snapshot.rejected) << " unavailable";
        mainDisplay.setText(title, juce::dontSendNotification);
        noteDisplay.setText(notes, juce::dontSendNotification);
    }

    int scaledPercent() const { return processor.getUiScale(); }
    void release()
    {
        keyboard.releaseAll();
        for (auto& button : suggestionButtons)
            if (button.isDown()) button.setState(juce::Button::buttonNormal);
        processor.releaseUi();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(charcoal);
        g.setColour(ivory);
        g.fillRect(0, 0, getWidth(), 4);
        g.setColour(teal);
        g.fillRect(18, 18, 4, 40);
        drawPanel(g, surface);
        if (page == Page::performance && readoutSection.getToggleState())
        {
            g.setColour(juce::Colour(0xff1a1b1b));
            g.fillRoundedRectangle(display.toFloat(), 5);
            g.setColour(amber.withAlpha(0.26f));
            g.drawRoundedRectangle(display.toFloat().reduced(0.5f), 5, 1);
        }
    }

    void resized() override
    {
        auto body = getLocalBounds().reduced(20, 14);
        auto header = body.removeFromTop(64);
        auto headerButtons = header.removeFromRight(632).reduced(0, 13);
        auto wordmark = header.withTrimmedLeft(14);
        brand.setBounds(wordmark.removeFromTop(34));
        subtitle.setBounds(wordmark.removeFromTop(19));
        panic.setBounds(headerButtons.removeFromRight(92));
        headerButtons.removeFromRight(8);
        settingsButton.setBounds(headerButtons.removeFromRight(101));
        headerButtons.removeFromRight(8);
        orchestrationButton.setBounds(headerButtons.removeFromRight(121));
        headerButtons.removeFromRight(8);
        paletteButton.setBounds(headerButtons.removeFromRight(72));
        headerButtons.removeFromRight(8);
        presetsButton.setBounds(headerButtons);
        cancelMidi.setBounds(headerButtons.removeFromRight(105));
        body.removeFromTop(8);
        surface = body;
        body.reduce(15, 14);
        if (page != Page::performance)
            back.setBounds(orchestrationButton.getBounds().withLeft(orchestrationButton.getX() - 24));
        if (page == Page::presets) presetPanel.setBounds(body);
        else if (page == Page::settings) layoutSettings(body);
        else if (page == Page::orchestration) sizeNotePage(orchestrationView, orchestrationPanel, body,
                                                          orchestrationPanel.contentHeight());
        else if (page == Page::palette) sizeNotePage(paletteView, palettePanel, body, palettePanel.contentHeight());
        else layoutPerformance(body);
    }

private:
    static void sizeNotePage(juce::Viewport& viewport, juce::Component& panel, juce::Rectangle<int> bounds, int minimum)
    {
        viewport.setBounds(bounds);
        const int height = std::max(bounds.getHeight(), minimum);
        const int width = bounds.getWidth() - (height > bounds.getHeight() ? viewport.getScrollBarThickness() : 0);
        panel.setSize(std::max(0, width), height);
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        // A slider's editable value label is a child with its own mouse handler.
        if (!event.mods.isPopupMenu() || !dynamic_cast<juce::Label*>(event.eventComponent)) return;
        if (auto* slider = dynamic_cast<Learnable<juce::Slider>*>(event.eventComponent->getParentComponent()))
            if (slider->learnMenu) slider->learnMenu(*slider);
    }

    void globalFocusChanged(juce::Component* focus) override
    {
        const bool inside = focus != nullptr && (focus == this || isParentOf(focus));
        if (focused && !inside) release();
        focused = inside;
    }

    struct Field
    {
        juce::Label label;
        Learnable<juce::ComboBox> value;
        void place(juce::Rectangle<int> bounds)
        {
            label.setBounds(bounds.removeFromTop(20));
            value.setBounds(bounds.removeFromTop(32));
        }
        void visible(bool on) { label.setVisible(on); value.setVisible(on); }
    };

    struct Number
    {
        juce::Label label;
        Learnable<juce::Slider> value;
        void place(juce::Rectangle<int> bounds)
        {
            label.setBounds(bounds.removeFromTop(18));
            value.setBounds(bounds.removeFromTop(32));
        }
        void visible(bool on) { label.setVisible(on); value.setVisible(on); }
    };

    static juce::String midiSourceName(khord::MidiSource source)
    {
        auto name = source.type == khord::MidiSourceType::note
            ? noteName(source.number) + " (MIDI " + juce::String(source.number) + ")"
            : "CC " + juce::String(source.number);
        return name + " on channel " + juce::String(source.channel);
    }

    template <typename Widget>
    void enableLearn(Learnable<Widget>& widget, khord::MidiTarget target)
    {
        widget.setTooltip(widget.getTooltip() + " Right-click for MIDI Learn.");
        if constexpr (std::is_same_v<Widget, juce::Slider>) widget.addMouseListener(this, true);
        widget.learnMenu = [this, target](juce::Component& control) { showMidiLearnMenu(control, target); };
    }

    void showMidiLearnMenu(juce::Component& control, khord::MidiTarget target)
    {
        const auto source = processor.readSettings().midiBindings[static_cast<std::size_t>(target)];
        juce::PopupMenu menu;
        menu.setLookAndFeel(&look);
        if (khord::valid(source)) menu.addSectionHeader(midiSourceName(source));
        menu.addItem(1, "Learn");
        menu.addItem(2, "Unset", khord::valid(source));
        if (learningTarget != khord::MidiTarget::count) menu.addItem(3, "Cancel learn");
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(control),
            [safe = juce::Component::SafePointer<Interface>(this), target](int picked)
            {
                if (safe == nullptr || picked == 0) return;
                safe->stopSettingLearn();
                if (picked == 1) safe->startSettingLearn(target);
                else if (picked == 2) safe->processor.unsetMidiBinding(target);
            });
    }

    void updateSubtitle()
    {
        juce::String text = page == Page::orchestration ? "MIDI ORCHESTRATION" : "MIDI CHORD GENERATOR";
        if (page == Page::palette) text = "MELODY VARIATIONS";
        if (learningTarget != khord::MidiTarget::count)
            text = "Move a control or play a note";
        subtitle.setText(text, juce::dontSendNotification);
    }

    void startSettingLearn(khord::MidiTarget target)
    {
        learningTarget = target;
        processor.armSettingLearn(true);
        cancelMidi.setVisible(true);
        presetsButton.setVisible(false);
        updateSubtitle();
        resized();
    }

    void stopSettingLearn()
    {
        ++learnSession;
        learningTarget = khord::MidiTarget::count;
        confirmingLearn = false;
        processor.armSettingLearn(false);
        cancelMidi.setVisible(false);
        presetsButton.setVisible(page == Page::performance);
        updateSubtitle();
        resized();
    }

    void pollSettingLearn()
    {
        if (learningTarget == khord::MidiTarget::count) return;
        if (!processor.settingLearnActive())
        {
            stopSettingLearn();
            return;
        }
        if (confirmingLearn) return;
        const auto source = processor.learnedSettingSource();
        if (!khord::valid(source)) return;
        const auto result = processor.assignMidiBinding(learningTarget, source);
        if (result.assigned)
        {
            stopSettingLearn();
            return;
        }
        juce::StringArray conflicts;
        if (result.other != khord::MidiTarget::count)
            conflicts.add(khord::midiControls[static_cast<std::size_t>(result.other)].name);
        if (result.keyswitch) conflicts.add("a keyswitch");
        if (result.playable) conflicts.add("a playable key");
        if (result.controller) conflicts.add("a controller forwarded to the destination instrument");
        const auto target = learningTarget;
        const juce::String setting = khord::midiControls[static_cast<std::size_t>(target)].name;
        const auto message = midiSourceName(source) + " already controls " + conflicts.joinIntoString(", ")
            + ". Proceed to give " + setting + " priority for that MIDI input.";
        confirmingLearn = true;
        juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::WarningIcon)
            .withTitle("MIDI Learn conflict").withMessage(message).withButton("Proceed").withButton("Cancel")
            .withAssociatedComponent(this),
            [safe = juce::Component::SafePointer<Interface>(this), target, source, session = learnSession](int picked)
            {
                if (safe == nullptr || safe->learnSession != session) return;
                if (picked == 1 && safe->processor.learnedSettingSource() == source)
                    safe->processor.assignMidiBinding(target, source, true);
                safe->stopSettingLearn();
            });
    }

    void numeric(Number& field, const char* name, const char* description, int low, int high,
                 const char* unit, std::function<void(int)> action)
    {
        caption(field.label, name);
        identify(field.value, name, description);
        field.value.setSliderStyle(juce::Slider::LinearHorizontal);
        field.value.setRange(low, high, 1);
        field.value.setTextValueSuffix(unit);
        field.value.setTextBoxStyle(juce::Slider::TextBoxRight, false, 61, 25);
        field.value.setColour(juce::Slider::textBoxTextColourId, ivory);
        field.value.setColour(juce::Slider::trackColourId, teal.darker(0.35f));
        field.value.onValueChange = [&field, action = std::move(action)]
            { action(static_cast<int>(field.value.getValue())); };
        addAndMakeVisible(field.label);
        addAndMakeVisible(field.value);
    }

    static void setNumber(Number& field, int value)
    {
        if (!field.value.isMouseButtonDown())
            field.value.setValue(value, juce::dontSendNotification);
    }

    template <typename Update>
    void modifyHistory(Update update)
    {
        auto options = processor.readHistoryOptions();
        update(options);
        processor.updateHistoryOptions(options);
    }

    void refreshHistory()
    {
        const bool hasEntries = history.count != 0;
        historyHint.setVisible(!hasEntries);
        replayAll.setEnabled(hasEntries);
        clearHistory.setEnabled(hasEntries);
        historyButtons.clear();
        for (std::size_t i = 0; i < history.count; ++i)
        {
            const auto& entry = history.entries[i];
            const auto title = noteName(entry.root) + "  " + (entry.diatonic ? "Diatonic"
                                        : khord::qualityNames[static_cast<std::size_t>(entry.quality)]);
            auto button = std::make_unique<juce::TextButton>(title);
            identify(*button, "Replay " + title, "Replay the captured chord voicing.");
            button->onClick = [this, id = entry.id] { processor.replayHistory(id); };
            button->setBounds(static_cast<int>(i) * 130, 3, 125, 28);
            historyRow.addAndMakeVisible(*button);
            historyButtons.emplace_back(std::move(button));
        }
        historyHint.setBounds(1, 0, 260, 32);
        historyRow.setSize(std::max(260, static_cast<int>(history.count) * 130), 33);
    }

    void updateSuggestions(const khord::Settings& config, bool updated)
    {
        if (page != Page::performance || !processor.getSuggestionsEnabled()) return;
        if (config.freePlay())
        {
            for (auto& button : suggestionButtons) button.setEnabled(false);
            suggestionsInitialized = false;
            return;
        }
        const auto& h = config.harmony;
        const auto& v = config.voicing;
        const bool moodActive = h.mood != khord::Mood::off;
        const bool guidedProgression = config.progression.enabled;
        if (moodActive && !guidedProgression
            && std::any_of(suggestionHeld.begin(), suggestionHeld.end(), [](bool held) { return held; })) return;
        const bool sameHome = khord::sameSuggestionHome(h, suggestedHarmony);
        const auto root = moodActive || guidedProgression ? snapshot.lastPlayedRoot
            : snapshot.trigger >= 0 ? snapshot.trigger : lastSuggestionRoot;
        const auto departure = moodActive && khord::sameSuggestionHome(h, snapshot.suggestionHome)
            ? snapshot.departure : khord::SuggestionKind::standard;
        const auto& previous = moodActive || guidedProgression ? snapshot.previousHarmony : snapshot.pitches;
        const int played = config.progression == snapshot.progression ? snapshot.progressionPlayed : 0;
        if (suggestionsInitialized && root == lastSuggestionRoot && sameHome && h.quality == suggestedHarmony.quality
            && departure == suggestedDeparture
            && config.progression == suggestedProgression && played == suggestedPosition
            && v.inversion == suggestedVoicing.inversion && v.spread == suggestedVoicing.spread
            && v.autoBass == suggestedVoicing.autoBass && v.smooth == suggestedVoicing.smooth
            && v.bassOctave == suggestedVoicing.bassOctave
            && ((!moodActive && !guidedProgression && (!updated || previous.size == 0))
                || (previous.size == suggestedFrom.size && previous.notes == suggestedFrom.notes)))
            return;
        suggestionsInitialized = true;
        lastSuggestionRoot = root;
        suggestedHarmony = h;
        suggestedVoicing = v;
        if (moodActive || guidedProgression || previous.size > 0) suggestedFrom = previous;
        suggestedDeparture = departure;
        suggestedProgression = config.progression;
        suggestedPosition = played;
        suggested = khord::suggest(h, v, root, suggestedFrom, departure, config.progression, played);
        for (std::size_t i = 0; i < suggested.size(); ++i)
        {
            const auto& next = suggested[i];
            auto& button = suggestionButtons[i];
            if (next.root < 0)
            {
                if (suggestionHeld[i]) continue;
                button.setEnabled(false);
                button.setVisible(!guidedProgression && mood.value.isVisible());
                button.setButtonText("Unavailable");
                continue;
            }
            button.setEnabled(true);
            button.setVisible(mood.value.isVisible());
            const auto kind = next.kind;
            const bool chromatic = kind == khord::SuggestionKind::standardBorrowed || khord::leavesHome(kind);
            const bool home = kind == khord::SuggestionKind::home;
            const auto chord = khord::suggestionChord(h, next);
            const char* qualityName = khord::qualityNames[static_cast<std::size_t>(next.quality)];
            if (kind == khord::SuggestionKind::addedNinth)
                qualityName = chord.intervals.notes[1] == 3 ? "Minor add9" : "Add9";
            else if (khord::scaleDerived(kind))
            {
                const auto& intervals = chord.intervals;
                qualityName = "Diatonic";
                for (std::size_t j = 0; j < khord::qualityNames.size(); ++j)
                {
                    const auto formula = khord::formula(static_cast<khord::Quality>(j));
                    if (formula.size == intervals.size && formula.notes == intervals.notes)
                    {
                        qualityName = khord::qualityNames[j];
                        break;
                    }
                }
            }
            auto name = noteName(next.root) + "  " + qualityName;
            if (chord.pedalPitchClass >= 0 && chord.pedalPitchClass != next.root % 12)
                name += juce::String("/") + khord::pitchNames[static_cast<std::size_t>(chord.pedalPitchClass)];
            button.setButtonText(home ? "Home  " + noteName(next.root) : name + (chromatic ? "  *" : ""));
            const juce::String tooltip = home ? "Return to " + name + " in the selected scale. Hold to play."
                : kind == khord::SuggestionKind::secondaryDominant ? "Secondary dominant. Leads to the home scale's fifth. Hold to play."
                : kind == khord::SuggestionKind::cinematicDeparture ? "Chromatic chord. Hold to play."
                : chromatic ? "Borrowed chord. Hold to play." : "In the selected scale. Hold to play.";
            button.setTooltip(tooltip);
            button.setDescription(tooltip);
        }
    }

    template <typename Names>
    void control(Field& field, const char* name, const char* description, const Names& choices,
                 std::function<void(int)> onChange)
    {
        caption(field.label, name);
        identify(field.value, name, description);
        populate(field.value, choices);
        field.value.onChange = [&field, onChange = std::move(onChange)]
        { if (field.value.getSelectedId() != 0) onChange(field.value.getSelectedId() - 1); };
        addAndMakeVisible(field.label);
        addAndMakeVisible(field.value);
    }

    void setupButton(juce::TextButton& button, const char* name, const char* description, std::function<void()> onClick)
    {
        button.setButtonText(name);
        identify(button, name, description);
        button.onClick = std::move(onClick);
        addAndMakeVisible(button);
    }

    void section(juce::TextButton& button, const char* name, const char* description,
                 const Sections& sections, bool Sections::* field)
    {
        const auto setOpen = [&button](bool expanded)
        {
            button.setToggleState(expanded, juce::dontSendNotification);
            button.setButtonText((expanded ? "-  " : "+  ") + button.getName());
        };
        setupButton(button, name, description, [this, &button, setOpen, field]
        {
            const auto expanded = !button.getToggleState();
            setOpen(expanded);
            processor.setSectionOpen(field, expanded);
            layoutVisibility();
        });
        button.setToggleable(true);
        button.setColour(juce::TextButton::buttonOnColourId, teal.darker(0.68f));
        button.setColour(juce::TextButton::textColourOnId, ivory);
        setOpen(sections.*field);
    }

    void toggle(juce::ToggleButton& button, const char* name, const char* description, std::function<void(bool)> action)
    {
        button.setButtonText(name);
        identify(button, name, description);
        button.onClick = [&button, action = std::move(action)] { action(button.getToggleState()); };
        addAndMakeVisible(button);
    }

    template <typename Update>
    void modify(Update update)
    {
        processor.modifySettings(std::move(update));
    }

    static void select(Field& field, int value)
    {
        field.value.setSelectedId(value + 1, juce::dontSendNotification);
    }

    void refreshMapping(const khord::Settings& config)
    {
        shownMappings = config.activeMappings();
        const int count = static_cast<int>(shownMappings.count);
        selected = juce::jlimit(0, count, selected);
        refreshingTable = true;
        mappingTable.updateContent();
        if (selected < count) mappingTable.selectRow(selected);
        else mappingTable.deselectAllRows();
        refreshingTable = false;
        const auto item = selected < count ? shownMappings.entries[static_cast<std::size_t>(selected)]
                                            : khord::Mapping {24, khord::SwitchTarget::quality, 0, khord::SwitchMode::inherit};
        select(mappingFunction, static_cast<int>(item.target));
        select(mappingNote, item.note);
        select(mappingMode, static_cast<int>(item.mode));
        fillMappingValues(item.value);
        remove.setEnabled(selected < count);
    }

    int getNumRows() override { return static_cast<int>(shownMappings.count); }

    void selectedRowsChanged(int row) override
    {
        if (!refreshingTable && row >= 0)
        {
            selected = row;
            refreshMapping(processor.readSettings());
        }
    }

    void paintRowBackground(juce::Graphics& g, int row, int, int, bool highlighted) override
    {
        g.fillAll(highlighted ? teal.darker(0.7f) : row % 2 == 0 ? panel : charcoal);
    }

    void paintCell(juce::Graphics& g, int row, int column, int width, int height, bool) override
    {
        if (row < 0 || row >= getNumRows()) return;
        const auto& entry = shownMappings.entries[static_cast<std::size_t>(row)];
        juce::String value;
        switch (column)
        {
            case 1: value = juce::String(entry.note) + "   " + noteName(entry.note); break;
            case 2: value = khord::switchTargets[static_cast<std::size_t>(entry.target)]; break;
            case 3:
                if (entry.target == khord::SwitchTarget::quality)
                    value = khord::qualityNames[static_cast<std::size_t>(entry.value)];
                else if (entry.target == khord::SwitchTarget::inversion)
                    value = entry.value == 0 ? "Root position" : juce::String(entry.value);
                else value = entry.value ? "On" : "Off";
                break;
            case 4: value = khord::switchModes[static_cast<std::size_t>(entry.mode)]; break;
            default: break;
        }
        g.setColour(ivory);
        g.setFont(face(14));
        g.drawText(value, 8, 0, width - 12, height, juce::Justification::centredLeft);
    }

    void fillMappingValues(int selectedValue)
    {
        mappingValue.value.clear(juce::dontSendNotification);
        const auto target = static_cast<khord::SwitchTarget>(mappingFunction.value.getSelectedId() - 1);
        if (target == khord::SwitchTarget::quality) populate(mappingValue.value, khord::qualityNames);
        else if (target == khord::SwitchTarget::inversion)
            populate(mappingValue.value, inversionNames);
        else populate(mappingValue.value, std::array{"Off", "On"});
        select(mappingValue, selectedValue);
    }

    void saveMapping()
    {
        auto s = processor.readSettings();
        auto& mappings = s.activeMappings();
        const auto index = static_cast<std::size_t>(selected);
        if (index > mappings.count || index >= khord::Mappings::capacity)
        {
            mappingStatus.setText("Mapping limit reached.", juce::dontSendNotification);
            return;
        }
        const int note = mappingNote.value.getSelectedId() - 1;
        if (s.singleOctave() && khord::inPlayableOctave(note))
        {
            mappingStatus.setText("C5-B5 is reserved for playing.", juce::dontSendNotification);
            return;
        }
        mappings.entries[index] = {note,
            static_cast<khord::SwitchTarget>(mappingFunction.value.getSelectedId() - 1),
            mappingValue.value.getSelectedId() - 1,
            static_cast<khord::SwitchMode>(mappingMode.value.getSelectedId() - 1)};
        if (index == mappings.count) ++mappings.count;
        if (!processor.updateSettings(s))
        {
            mappingStatus.setText("Choose a MIDI note that is not assigned to another switch.", juce::dontSendNotification);
            return;
        }
        refreshMapping(s);
        mappingStatus.setText("Mapping saved.", juce::dontSendNotification);
    }

    void showPage(Page next, bool rememberPalettePage = true)
    {
        stopSettingLearn();
        if (next != Page::performance) release();
        if (next != Page::settings) processor.armLearn(false);
        const bool palettePage = next == Page::palette;
        auto saved = juce::Result::ok();
        if (rememberPalettePage && palettePage != (page == Page::palette))
            saved = processor.changePalette([palettePage](auto& state) { state.pageOpen = palettePage; });
        page = next;
        processor.orchestrationSession().pageOpen = page == Page::orchestration;
        updateSubtitle();
        if (page == Page::presets) presetPanel.refresh();
        layoutVisibility();
        poll();
        if (saved.failed() && palettePage) palettePanel.report(saved.getErrorMessage(), true);
    }

    void layoutVisibility()
    {
        const bool performance = page == Page::performance;
        const bool editing = page == Page::settings;
        settingsButton.setVisible(performance);
        presetsButton.setVisible(performance && learningTarget == khord::MidiTarget::count);
        orchestrationButton.setVisible(performance);
        paletteButton.setVisible(performance);
        back.setVisible(!performance);
        presetPanel.setVisible(page == Page::presets);
        orchestrationView.setVisible(page == Page::orchestration);
        paletteView.setVisible(page == Page::palette);
        orchestrationPanel.setVisible(page == Page::orchestration);
        palettePanel.setVisible(page == Page::palette);
        const bool showHarmony = performance && harmonySection.getToggleState();
        const bool showReadout = performance && readoutSection.getToggleState();
        const bool showPlay = performance && playSection.getToggleState();
        keyboardMode.label.setVisible(false);
        keyboardMode.value.setVisible(performance);
        for (auto* field : {&mode, &tonic, &scale, &quality, &inversion}) field->visible(showHarmony);
        performanceMode.visible(showPlay);
        for (auto* field : {&inputChannel, &outputChannel, &bassRegister, &displayScale, &globalSwitch,
                            &mappingFunction, &mappingValue, &mappingNote, &mappingMode}) field->visible(editing);
        for (auto* item : {&spread, &smooth, &bass, &sustain, &divisi}) item->setVisible(showPlay);
        mainDisplay.setVisible(showReadout);
        noteDisplay.setVisible(showReadout);
        legend.setVisible(performance);
        for (auto* item : {&mappingStatus, &mappingHeader, &mappingHint}) item->setVisible(editing);
        for (auto* item : {&apply, &remove, &learn, &addMapping}) item->setVisible(editing);
        mappingTable.setVisible(editing);
        for (auto* number : {&interval, &gate, &velocity, &humanTime, &humanVelocity}) number->visible(showPlay);
        for (auto* item : {&showSuggestions, &captureHistory, &captureTiming}) item->setVisible(editing);
        historyCapacity.visible(editing);
        for (auto* item : {&harmonySection, &readoutSection, &playSection, &historySection}) item->setVisible(performance);
        suggestionsSection.setVisible(performance && processor.getSuggestionsEnabled());
        labelsSection.setVisible(performance && shownKeyboardMode == khord::KeyboardMode::singleOctave);
        const bool showChords = suggestionsSection.isVisible() && suggestionsSection.getToggleState();
        progression.setVisible(showChords);
        const bool showProgression = showChords && progressionControlsVisible;
        cadence.visible(showProgression);
        progressionLength.visible(showProgression);
        progressionCount.setVisible(showProgression);
        resetProgression.setVisible(showProgression);
        mood.visible(showChords);
        for (std::size_t i = 0; i < suggestionButtons.size(); ++i)
        {
            auto& button = suggestionButtons[i];
            if (!showChords && button.isDown()) button.setState(juce::Button::buttonNormal);
            button.setVisible(showChords && (!progressionControlsVisible || suggested[i].root >= 0 || suggestionHeld[i]));
        }
        const bool showHistory = performance && historySection.getToggleState();
        replayAll.setVisible(showHistory);
        clearHistory.setVisible(showHistory);
        historyView.setVisible(showHistory);
        keyboardView.setVisible(performance);
        lo.setVisible(performance);
        hi.setVisible(performance);
        transposeLabel.setVisible(performance && shownKeyboardMode == khord::KeyboardMode::singleOctave);
        resized();
        repaint();
    }

    void changeOctave(int octaves)
    {
        auto config = processor.readSettings();
        if (config.singleOctave())
        {
            modify([octaves](auto& settings)
            {
                if (settings.singleOctave())
                    settings.transposeOctaves = std::clamp(settings.transposeOctaves + octaves,
                                                           khord::minTransposeOctaves, khord::maxTransposeOctaves);
            });
            poll();
            return;
        }
        const auto note = keyboard.noteAt(keyboardView.getViewPositionX());
        keyboardView.setViewPosition(keyboard.positionOf(juce::jlimit(0, 127, note + 12 * octaves)), 0);
    }

    template <std::size_t N>
    static void fields(juce::Rectangle<int> row, const std::array<Field*, N>& controls)
    {
        const auto width = row.getWidth() / static_cast<int>(N);
        for (auto* field : controls) field->place(row.removeFromLeft(width).withTrimmedRight(12));
    }

    void layoutPerformance(juce::Rectangle<int> content)
    {
        auto toolbar = content.removeFromTop(32);
        keyboardMode.value.setBounds(toolbar.removeFromLeft(130).withTrimmedRight(8));
        const std::array sections {&harmonySection, &readoutSection, &playSection,
                                   &suggestionsSection, &historySection, &labelsSection};
        int visibleSections = 0;
        for (const auto* item : sections)
            if (item->isVisible()) ++visibleSections;
        const int labelButtonExtra = labelsSection.isVisible() ? 18 : 0;
        const auto sectionWidth = juce::jlimit(0, 132, (toolbar.getWidth() - labelButtonExtra) / std::max(1, visibleSections));
        for (auto* item : sections)
        {
            if (!item->isVisible()) continue;
            const auto width = sectionWidth + (item == &labelsSection ? labelButtonExtra : 0);
            item->setBounds(toolbar.removeFromLeft(width).withTrimmedRight(4));
        }
        content.removeFromTop(4);

        const bool showLabels = labelsSection.isVisible() && labelsSection.getToggleState();
        if (harmonySection.getToggleState())
            fields(content.removeFromTop(53), std::array{&mode, &tonic, &scale, &quality, &inversion});
        if (readoutSection.getToggleState())
        {
            display = content.removeFromTop(showLabels ? 62 : 94);
            auto readout = display.reduced(16, showLabels ? 3 : 7);
            mainDisplay.setFont(face(showLabels ? 36.0f : 48.0f, true));
            mainDisplay.setBounds(readout.removeFromTop(showLabels ? 36 : 56));
            noteDisplay.setBounds(readout);
            content.removeFromTop(5);
        }
        if (playSection.getToggleState())
        {
            auto toggles = content.removeFromTop(25);
            for (auto* item : {&spread, &smooth, &bass, &sustain, &divisi}) item->setBounds(toggles.removeFromLeft(144));
            auto controls = content.removeFromTop(52);
            const auto width = controls.getWidth() / 6;
            performanceMode.place(controls.removeFromLeft(width).withTrimmedRight(9));
            for (auto* item : {&interval, &gate, &velocity, &humanTime, &humanVelocity})
                item->place(controls.removeFromLeft(width).withTrimmedRight(7));
        }

        if (progression.isVisible())
        {
            auto row = content.removeFromTop(30);
            progression.setBounds(row.removeFromLeft(124));
            if (cadence.value.isVisible())
            {
                cadence.label.setBounds(row.removeFromLeft(58));
                cadence.value.setBounds(row.removeFromLeft(170).withTrimmedRight(10));
                progressionLength.label.setBounds(row.removeFromLeft(56));
                progressionLength.value.setBounds(row.removeFromLeft(58).withTrimmedRight(8));
                progressionCount.setBounds(row.removeFromLeft(110));
                resetProgression.setBounds(row.removeFromLeft(106).withTrimmedRight(6));
            }
        }
        if (mood.value.isVisible())
        {
            auto row = content.removeFromTop(30);
            mood.label.setBounds(row.removeFromLeft(41));
            mood.value.setBounds(row.removeFromLeft(116).withTrimmedRight(8));
            const auto chordWidth = row.getWidth() / 4;
            for (auto& button : suggestionButtons)
                button.setBounds(row.removeFromLeft(chordWidth).withTrimmedRight(6));
            content.removeFromTop(3);
        }
        if (historySection.getToggleState())
        {
            auto row = content.removeFromTop(43);
            replayAll.setBounds(row.removeFromLeft(100).withTrimmedRight(5).withHeight(32));
            clearHistory.setBounds(row.removeFromLeft(75).withTrimmedRight(6).withHeight(32));
            historyView.setBounds(row);
        }

        constexpr int noteGuideHeight = 30, gap = 5;
        const int keyboardHeight = (showLabels ? Keyboard::compactHeight : Keyboard::normalHeight)
            + noteGuideHeight + gap + keyboardView.getScrollBarThickness();
        const auto labelHeight = showLabels ? juce::jlimit(0, Keyboard::maxLabelHeight, content.getHeight() - keyboardHeight) : 0;
        keyboard.setLabelHeight(labelHeight);
        auto keyboardArea = content.removeFromBottom(keyboardHeight + labelHeight);
        auto noteGuide = keyboardArea.removeFromTop(noteGuideHeight);
        hi.setBounds(noteGuide.removeFromRight(86));
        lo.setBounds(noteGuide.removeFromRight(86).withTrimmedRight(6));
        if (transposeLabel.isVisible()) transposeLabel.setBounds(noteGuide.removeFromRight(102));
        legend.setBounds(noteGuide);
        keyboardView.setBounds(keyboardArea.withTrimmedTop(gap));
    }

    void layoutSettings(juce::Rectangle<int> content)
    {
        fields(content.removeFromTop(59), std::array{&inputChannel, &outputChannel, &bassRegister, &displayScale, &globalSwitch});
        auto preferences = content.removeFromTop(56);
        historyCapacity.place(preferences.removeFromRight(190));
        for (auto* item : {&showSuggestions, &captureHistory, &captureTiming})
            item->setBounds(preferences.removeFromLeft(145).withTrimmedTop(18).withTrimmedBottom(6));
        auto mappingBar = content.removeFromTop(31);
        addMapping.setBounds(mappingBar.removeFromRight(128));
        mappingHeader.setBounds(mappingBar);
        mappingHint.setBounds(content.removeFromTop(23));
        mappingTable.setBounds(content.removeFromTop(juce::jlimit(96, 220, content.getHeight() - 144)));
        content.removeFromTop(8);
        fields(content.removeFromTop(59), std::array{&mappingFunction, &mappingValue, &mappingNote, &mappingMode});
        auto buttons = content.removeFromTop(34);
        for (auto* item : {&learn, &apply, &remove})
            item->setBounds(buttons.removeFromLeft(120).withTrimmedRight(8));
        mappingStatus.setBounds(content.removeFromTop(28));
    }

    PerformanceProcessor& processor;
    HardwareLook look;
    juce::TextButton settingsButton, presetsButton, orchestrationButton, paletteButton, back, panic, lo, hi, apply, remove, learn, addMapping;
    juce::Label brand, subtitle, mainDisplay, noteDisplay, legend, transposeLabel, mappingHeader, mappingStatus, mappingHint;
    Field keyboardMode, mode, tonic, scale, quality, inversion, inputChannel, outputChannel, bassRegister, displayScale, globalSwitch;
    juce::TableListBox mappingTable;
    Field mappingFunction, mappingValue, mappingNote, mappingMode;
    Learnable<juce::ToggleButton> spread, smooth, bass, sustain, divisi;
    juce::ToggleButton showSuggestions, captureHistory, captureTiming;
    Field performanceMode;
    Number interval, gate, velocity, humanTime, humanVelocity, historyCapacity;
    Field mood, cadence, progressionLength;
    Learnable<juce::ToggleButton> progression;
    Learnable<juce::TextButton> resetProgression;
    juce::TextButton cancelMidi;
    juce::Label historyHint, progressionCount;
    std::array<juce::TextButton, suggestionOpacities.size()> suggestionButtons;
    juce::TextButton harmonySection, readoutSection, playSection, suggestionsSection, historySection, labelsSection;
    juce::TextButton replayAll, clearHistory;
    juce::Component historyRow;
    juce::Viewport historyView;
    std::vector<std::unique_ptr<juce::TextButton>> historyButtons;
    khord::HistorySnapshot history;
    khord::Harmony suggestedHarmony;
    khord::Voicing suggestedVoicing;
    khord::Progression suggestedProgression;
    khord::Pitches suggestedFrom;
    khord::SuggestionKind suggestedDeparture = khord::SuggestionKind::standard;
    Suggestions suggested, playingSuggestions;
    std::array<bool, suggestionOpacities.size()> suggestionHeld {};
    int lastSuggestionRoot = -1;
    int suggestedPosition = 0;
    bool progressionControlsVisible = false;
    bool suggestionsInitialized = false;
    Keyboard keyboard;
    juce::Viewport keyboardView;
    PresetPanel presetPanel;
    OrchestrationPanel orchestrationPanel;
    PalettePanel palettePanel;
    juce::Viewport orchestrationView, paletteView;
    juce::TooltipWindow tooltips { this, 650 };
    juce::Rectangle<int> surface, display;
    khord::ChordSnapshot snapshot;
    khord::Mappings shownMappings;
    khord::KeyboardMode shownKeyboardMode = khord::KeyboardMode::full;
    int selected = 0;
    Page page = Page::performance;
    khord::MidiTarget learningTarget = khord::MidiTarget::count;
    unsigned learnSession = 0;
    bool confirmingLearn = false;
    bool refreshingTable = false, focused = false;
};

PerformanceEditor::PerformanceEditor(PerformanceProcessor& p)
    : AudioProcessorEditor(p), khordProcessor(p), ui(std::make_unique<Interface>(p))
{
    using khord::presets::EditorSize;
    addAndMakeVisible(*ui);
    setResizable(true, true);
    setResizeLimits(EditorSize::minWidth, EditorSize::minHeight, EditorSize::maxWidth, EditorSize::maxHeight);
    const auto size = p.readEditorSize();
    lastSize = {size.width, size.height};
    setSize(size.width, size.height);
    startTimerHz(24);
}

PerformanceEditor::~PerformanceEditor()
{
    stopTimer();
    savePendingSize();
}

void PerformanceEditor::paint(juce::Graphics& g) { g.fillAll(charcoal); }

void PerformanceEditor::resized()
{
    if (!ui) return;
    const juce::Point<int> size {getWidth(), getHeight()};
    if (isTimerRunning() && size.x > 0 && size.y > 0 && size != lastSize)
    {
        lastSize = size;
        lastResizeTime = juce::Time::getMillisecondCounter();
    }
    using khord::presets::EditorSize;
    const auto preferred = ui->scaledPercent() / 100.0f;
    const auto scale = std::min({preferred, size.x / static_cast<float>(EditorSize::minWidth),
                                           size.y / static_cast<float>(EditorSize::minHeight)});
    if (scale <= 0) return;
    ui->setTransform(juce::AffineTransform::scale(scale));
    ui->setBounds(0, 0, static_cast<int>(getWidth() / scale), static_cast<int>(getHeight() / scale));
}

void PerformanceEditor::visibilityChanged()
{
    if (ui && !isShowing()) ui->release();
}

void PerformanceEditor::timerCallback()
{
    ui->poll();
    if (lastResizeTime && juce::Time::getMillisecondCounter() - *lastResizeTime >= 300)
        savePendingSize();
}

void PerformanceEditor::savePendingSize()
{
    if (!lastResizeTime) return;
    lastResizeTime.reset();
    khordProcessor.saveEditorSize({lastSize.x, lastSize.y});
}
