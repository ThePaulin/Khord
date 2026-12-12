# UI specification
See references/ui-concept.png and the three cropped views. These are illustrative mockups, not pixel-perfect requirements or usable component assets. Working title and palette are provisional. Warm ivory #E6D9BD, charcoal #292A2B, amber #FFB340, teal #49C5B1, orange #E77735; keyswitch violet, trigger teal, generated notes blue. Use text/shape indicators as well as color. Tactile buttons, restrained hardware detailing, legible typography; no copied logos.

Main: header with preset name, settings, preset manager, panic; harmony and chord quality sections around central chord/note readout; voicing and performance controls; bass and sustain toggles; optional four clickable suggestions; collapsible history; keyboard at bottom. Mouse down/up mirrors MIDI note lifecycle; release on focus loss. Highlight assigned switches, active switches, input trigger and output notes distinctly, including overlapping roles. Keyboard range scrollable, mapping labels visible. Controls have tooltips and accessible names.

When Suggestions is open, each available chord colors its exact root key
green at 0%, 10%, 20%, or 30% transparency in suggestion order. Key markers
stay visible over the fill, and the key description gives the suggestion's
rank. The highlights clear when Suggestions is collapsed or disabled, or
when Free Play is selected.

The Suggestions row contains a Mood menu and up to four hold-to-play chord
buttons. An asterisk marks a chromatic mood choice, and a slash followed by a
note identifies a tonic pedal below a different chord root. After playing a
marked chord, the first button offers **Home** with the tonic note. Suspense
can offer a different marked choice alongside **Home**. The Mood menu is
disabled in Free Play and follows the Suggestions row's visibility.

The performance toolbar independently toggles Harmony, Chord readout, Play
controls, Suggestions, History, and C5 Only keyswitch labels. The keyboard and
its mode selector stay available. The **Divisi** toggle is in Play controls and
is available in every play style. While Divisi is on, the MIDI output channel
selector in Settings is disabled. In C5 Only, the current mapping names sit below
the keyboard, connected by lines that scroll with their keys. Active switches
use a thicker neon lime line, a matching label and the `S*` key marker.
Collapsing other sections increases the label text size and the spacing
between staggered labels. The rail uses the freed space under the keyboard.
Khord saves each section's expanded or collapsed state and the editor size
as per-user preferences, then restores them when the editor opens. New
instances start with the last keyboard mode selected in the editor. Projects
and presets restore the keyboard mode they contain.

Settings: keyswitch table with function, MIDI note, learn, behavior; global default plus per-switch override. History enable/timing toggle and capacity. MIDI channel/routing settings; UI scale preferences. Presets: list, search, save/save as, rename, import/export, delete with confirmation. Preserve unsaved-change warning. Resizable layout, proposed default 1100x700 logical pixels; minimum determined by usability testing, reflow or scroll rather than clip. Support Windows DPI scaling and host resize negotiation. No audio controls. Written spec overrides any inconsistent mockup text.
