# Manual Windows/Cubase milestone 1 gate

**MIDI routing verified by the project owner on December 8, 2026.** The owner
reported that Windows Cubase routing worked. The Cubase version, Khord build,
and routing settings were not supplied. Generated-MIDI recording and the other
host checks below still need evidence.

## Setup and route

1. Build Release on Windows using the `windows-routing-probe` preset in BUILDING.md. Record all tool versions, Windows
   version, Cubase edition/version/build, audio driver, sample rate and buffer
   size. Copy the full VST3 bundle to the VST3 folder, rescan in Cubase and record
   whether **Khord Routing Probe** appears and loads as an instrument. Capture
   any scan/load errors and screenshots of available MIDI buses.
2. Create an instrument track containing the probe. Select the physical MIDI
   keyboard as input and enable monitoring. The probe has zero audio inputs,
   silent stereo audio output, MIDI event input and MIDI event output. It has no
   custom editor; a blank/generic host panel is expected.
3. Create a second instrument track with an existing synth. Inspect its MIDI
   input list for the probe's event output and select it **if available**. Enable
   monitoring there. Avoid feeding the second track back into the first. Record
   the exact selectable bus names and routing screenshot. If the bus is absent,
   stop and record failure rather than claiming a working route.
4. Play MIDI note **60** at velocity 100. The destination should receive only
   **60, 64, 67**, channel 1, at matching velocity, and sound through the second
   synth. The probe's own audio remains silent. Release 60: all three notes stop.
   Numeric notes are authoritative if Cubase uses a different octave label.
5. Arm/record the destination as permitted by this Cubase edition. Inspect the
   resulting MIDI part/event list: did it record the generated three notes,
   rather than just the original trigger? Record the exact recording route and
   settings. If monitoring works but event recording does not, record both
   outcomes independently; the full routing/recordability gate remains open.

## Lifecycle and edge checks

- Hold 60, then 62: old triad stops before 62/66/69 starts. Release 62 while 60
  stays held: 60/64/67 returns. Release 60: silence. Repeat with shared chord tones
  and repeated triggers. Output is always channel 1, input is omni.
- Send note-on velocity zero to release. Try multiple input channels. Releasing
  an inactive trigger must not silence the current trigger. Repeated note-ons
  on one channel/note replace that held identity; one release retires it.
- Try MIDI 0, 120, 121 and 127. Upper roots octave-fit down 12 semitones so all
  three notes remain in 0–127. This is a probe boundary policy, not full voicing.
- Send CC120 or CC123 on any channel while holding notes: all owned notes stop
  and held state clears. CC64 is consumed and ignored by this probe; sustain is
  a later milestone. Other unhandled MIDI, including SysEx, does not pass through.
- Start transport, hold a note and stop transport. Verify note-offs reach the
  destination on the next callback. Also test host bypass, disable/re-enable,
  reset, project close and plugin removal; note any host that stops callbacks
  before delivery. Use the destination instrument's panic if required by the host.
- Save/reopen a project, including while notes sound. No active notes should be
  restored. The probe state stores only a version marker, not presets/settings.
- Repeat at 64, 256 and 1024 samples (or record available sizes), 44.1/48 kHz.
  Look for stuck notes, ordering errors, missing events and audible probe audio.
  A block with more than 32 input events intentionally clears held state and
  releases the current chord; test and record this overload behavior separately.

## Evidence form

| Field | Actual result |
| --- | --- |
| Date / tester | December 8, 2026 / project owner (reported) |
| Source revision or source archive hash | Pending |
| JUCE commit | e929d107f59a7d14d826236bbe66fcc4ee46fdc8 |
| Windows / CPU / VS / MSVC / SDK / CMake | Pending |
| Cubase edition/version/build | Pending |
| Driver / sample rates / buffer sizes | Pending |
| VST3 scan and load | Pending |
| Exposed MIDI input/output buses | Pending |
| Exact destination route / screenshot | Working routing reported. Route details and screenshots pending. |
| Triad heard only through second synth | Pending |
| Generated MIDI recorded / event-list evidence | Pending |
| Release/overlap/velocity zero/channels/boundaries | Pending |
| Stop/panic/bypass/reset/removal | Pending |
| Save/reopen without active notes | Pending |
| Overload | Pending |
| Overall gate / unresolved issues | Routing verified by owner. Recording and remaining host checks pending. |

If routing or recording is blocked, document the observed limitation and discuss
alternatives before changing the Cubase/VST3 target. Possibilities to investigate
include host-specific routing arrangements or an external MIDI route; none is
implemented or approved as a replacement. Keep the independent engine intact.

## MIDI controllers in Khord

Use the current **Khord** VST3 for this check. Route its event output to a
destination instrument that responds to mod wheel (CC1), sustain (CC64), and
an assignable CC. Send each controller while playing and verify the destination
responds. In Chord mode, use an output channel different from the controller's
input channel and verify the destination receives the CC on the output
channel. In Free Play, repeat on two input channels and check that CCs and
physical notes retain their channels. Check input filtering and send CC120
and CC123 during playback. If Cubase exposes a MIDI event monitor or recording
for this route, inspect the CC numbers, values, channel and event order there.

Cubase verification for MIDI controllers is pending.
