# Khord

Khord is a MIDI chord generator in VST3 format. Play chords from a physical
MIDI keyboard or the editor, choose scale and voicing, and route the generated
notes to a separate instrument. Khord itself produces silent audio.

The harmony engine, performance editor, strum and arpeggiation, chord history,
suggestions, and preset library are implemented. Windows Cubase routing,
generated-MIDI recording, and host project verification remain pending.

- [Milestone status and evidence](docs/IMPLEMENTATION_PLAN.md)
- [Build instructions and dependency pins](docs/BUILDING.md)
- [Release candidates](release/README.md)
- [Installation instructions](docs/INSTALLING.md)
- [Windows Cubase verification protocol](docs/CUBASE_ROUTING_TEST.md)

Run the independent engine tests with CMake 3.31.10 and Ninja.

```sh
cmake --preset engine
cmake --build --preset engine
ctest --preset engine
```

Khord is licensed under the [GNU Affero General Public License, version 3](LICENSE).
