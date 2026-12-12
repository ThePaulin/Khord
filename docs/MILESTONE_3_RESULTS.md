# Milestone 3 results

Khord now builds as an instrument-class MIDI-output VST3 with a separate
identity from the routing probe. The resizable performance editor includes
the scrollable keyboard, harmony controls, voicing, line-level note readout,
panic and separate mapping and routing settings. Colors and letter markers
identify simultaneous keyboard roles. MIDI learn captures one physical note
for the mapping editor, and duplicate assignments are rejected.

The audio callback consumes bounded UI commands and takes settings from a
fixed-storage mailbox. It publishes snapshots through a separate mailbox.
The editor has its own held-note source so losing editor focus can release
its notes and restore a remaining physical-MIDI trigger. MIDI routing and
visual scaling are available in Settings.

On Apple Silicon, the Debug VST3 built and generated its manifest successfully.
All four CTest suites passed. The processor test exercised an actual editor key
button and compared its generated MIDI edges with physical MIDI at the same
velocity. It also checked editor release with a physical key still held, MIDI
learn, silent audio, overflow and stable MIDI storage. Screenshots of the main
view at 1100 × 700 and settings at 840 × 555 were inspected. Windows desktop
DPI and host resize negotiation remain part of the integration checks.

## C5 Only labels and section controls

The macOS Debug VST3 built with the pinned JUCE checkout and passed code
signature verification. All five plug-in build test suites and all four
engine-only suites passed. The regression checks cover independent section
controls, label spacing, custom mappings at the end of the keyboard, and
simultaneous latched quality and momentary inversion indicators.

The 840 × 680 editor snapshots were inspected with every section open and
with the keyboard and its labels in focus. All default switch names fit in
both layouts and the active switch's line and label were visible in neon lime.
Windows rendering, host resizing and Cubase were not tested for this change.

The expanded C5 Only layout uses as much as 360 logical pixels for labels
and scales their type from 11.5 to 20.5 logical pixels as space becomes
available. At 840 × 680, the all-open and focused snapshots were inspected
again, along with a long custom label scrolled to MIDI 127. All five macOS
Debug test suites passed.

## Suggested chord highlights

The macOS Debug VST3 built and passed code signature verification. All five
plug-in build suites and all four engine-only suites passed. The editor
regression test checks the four green transparency levels on natural and
accidental keys, updates after a harmony change, and clearing when suggestions
are collapsed or disabled or when Free Play is selected. Full keyboard and
C5 Only snapshots were inspected, including suggested keys with switch
markers. The automated editor tests also passed on Windows x64 and both
Linux architectures. A Cubase session for this change remains pending.
