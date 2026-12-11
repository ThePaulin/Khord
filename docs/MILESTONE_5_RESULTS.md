# Milestone 5 results

The preset manager supports search, save and save as, recall, rename,
validated import and export, and confirmed deletion. Recall asks before
discarding unsaved edits. Preset files include mappings, performance settings
and MIDI routing. UI scaling and history/suggestion preferences use a
separate per-user file. Preset and preference writes use atomic replacement.

The host project state restores the current musical settings and preset
identity, even when the preset file is missing or the current edits were
unsaved. Recall cancels pending performance events and releases owned notes
on the next callback. Active notes and history are excluded from serialized
project state.

On Apple Silicon, all five Debug CTest suites passed. The processor suite
exercised preset and host-state round trips, duplicate name and invalid
field rejection, schema migration, note release on state recall and the
preset manager layout. Cubase save and reopen remain pending.

The performance section layout is saved in the per-user preferences file.
All five macOS Debug suites passed after adding persistence checks for
editor reopen, a new instance, legacy preference defaults, and independent
updates from two editors. The processor test also verified that toggles
leave serialized project state unchanged.

Editor dimensions and the last keyboard mode selected in the editor now
persist in the same preferences file. All five macOS Debug suites and all
four engine-only suites passed. Tests covered a settled resize, closing
immediately after resizing, a new instance starting in C5 Only, precedence
for saved project and preset modes, and defaults for older preferences.
Host window negotiation and Cubase reopening were not tested.
