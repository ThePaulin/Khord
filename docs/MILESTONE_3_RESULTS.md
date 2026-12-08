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
