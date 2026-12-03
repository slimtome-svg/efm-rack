# EFM Rack slider coverage

This coverage was verified in 2.1.28 and carried forward in 2.1.29 and 2.1.30.

The two emulator sweeps covered 57 exact firmware versions. Drag editing
was verified across 30 firmware versions. The other reviewed views comprised
26 versions where no independent slider was identified and Bubba Machine,
where the six identified rails remain disabled. A panel navigation
sweep produced 3,575 distinct frames within its run. A separate track and
held-button sweep produced 1,800 distinct frames within its run. The counts
include LCD changes from native animation and values. The gesture tests
targeted editable ranges using actual Rack widget mouse events and native
firmware encoder input. For relevant controls they checked direction, reversals,
endpoints, selection, and that neighboring or inactive controls stayed passive.

The coverage below is for the firmware releases and reachable views exercised
by those sweeps, source inspection where available, and targeted regression
cases. A snapshot comparison cannot establish every possible user patch,
preset variation or display state.

In 2.1.31, Bubba Machine's six Home Mixer Level rails gained drag editing.
The native playback meters directly below them remain display-only.

## Exceptions and native behavior

- **Bubba Machine 0.10.0-beta in 2.1.28 and 2.1.29.** Its six Home Mixer Level rails were disabled. In 2.1.31 the exact native mixer state identifies the row and the native encoder handler applies Level edits.
- **Prism and Nebula 0.5.** Ring can be dragged while the native lower row
  is locked. Unlock the lower row to edit the other four Mixer faders.
- **sloopDX 4.0.2.** The Algorithm row opens the routing diagram on its first
  native turn. Its visible range retains that native workflow. Editing a
  factory voice through the other rails can create or use a user slot,
  as when editing with the hardware knobs.
- **Grouped organ drawbars.** Several engines draw individual harmonic levels
  derived from a registration and shared group controls. Those displays
  keep their grouped knob workflow.
- **Native modes.** An inactive bank, an empty drum lane with only a trough,
  a meter or a readout stays passive. Some native lists and mixers move
  their selection to the rail being edited.

## Regression checks

- All 57 firmware shortcut profiles passed, with 165 native button actions,
  six Rack actions, saved mappings and knob press behavior.
- All 56 available Effects entries opened and responded to a native knob turn.
- The seven imported firmware browsers passed across 734 entries, including
  the check that browsing preserves the active audio.
- Targeted checks passed for Baud Girl's seven effect switches, ChoralRoot's
  idle preset readout and native held-chord view, April OS sample selection,
  sloopDX drum routing, and zp12's two home mixer banks.
- The five Rack dials passed the endless encoder regression.

These checks used the local Rack SDK and the emulated firmware. The private
build is intended for live Rack testing on Apple silicon.

## Firmware inventory

| Firmware | Panel frames | Context frames | Slider coverage | Native screens |
| --- | ---: | ---: | --- | --- |
| AMB-1 1.3.2 | 197 | 58 | No separate slider found in reviewed views | Garden’s four layer meters confirmed by upstream renderer. |
| April OS Beta 1.1 | 20 | 16 | Drags verified | 11 ranges across Sends, Delay, Reverb and Chorus. Delay Time and Reverb Type display enum labels. Mixer presents dials. |
| Baud Girl FM-1+VA 102 | 79 | 10 | Drags verified | Two-pixel range rails in Settings lists. Preset Feedback and Delay Feedback, Rate and Mix included in gesture tests. On/Off uses the existing single-click effect action. |
| ChoralRoot 0.46 | 127 | 28 | No separate slider found in reviewed views | Tempo/patch status ladders and CPU meters. Audited engine edit views keep values in the native lists. |
| Clipper 1.3.1 | 49 | 26 | Drags verified | Effects 1/9 Distortion, Chorus, Delay and Reverb, including the Drone preset route. Later EQ and compression graphs show response or metering. |
| FMini-1 2.6.0 | 65 | 17 | No separate slider found in reviewed views | Knob faces, switches and envelope graphs. |
| Felucca 1.8.3 | 29 | 30 | Drags verified | Four Effects 1/7 sends in standard view. Large display Mixer has four horizontal Levels. Peak meter stays passive. |
| GHOULBOX 2.4 | 50 | 49 | Drags verified | Four Effects 1/6 sends on each track in standard view. Large Mixer has four horizontal track Levels. Peak meter stays passive. |
| GR!MM 2.0.2 | 55 | 28 | No separate slider found in reviewed views | Exact source describes the Mixer’s segmented numeric tiles, level meter, level tick and discrete pan markers. Other effects screens show graphs and tiles. |
| JIANT FM V10.8.42 | 164 | 44 | No separate slider found in reviewed views | Reviewed Mixer renderer documents level dial and output meter. |
| Jangada 1.0.1 | 64 | 24 | Drags verified | Four Effects 1/8 sends. The released Tracks screen is the compact view with a Level dial and track status bars. |
| Melodee 1.6.1 | 47 | 40 | Drags verified | Four Mixer Levels, four Track FX, four Shared FX and four MOD Amount rails. Inactive returns are skipped when the firmware omits their range. |
| Mutable Dreams 2.4 | 113 | 49 | Drags verified | Atlas and numeric leaf rails, six Tracks Levels and 24 Global Mixer Level/Send controls in synth mode. Kit tests covered four Tracks Levels, 16 Global Mixer rails and four Pad Colour rails. |
| Nebula 0.5 | 56 | 35 | Drags with native lock exception | Five Mixer faders passed. Ring keeps working when native LOWER ROW is locked. The upper four need the top row active. USB and output meter passive. |
| OberVave 3.5.4 | 48 | 45 | Drags verified | Four track Level rails on the Mixer Level page. Other rows repeat those levels as readouts while the native onscreen knobs address other parameters. |
| Prism 0.5 | 56 | 38 | Drags with native lock exception | Five Mixer faders passed. Ring keeps working when native LOWER ROW is locked. The upper four need the top row active. USB and output meter passive. |
| Protector 0.3.5 | 101 | 49 | No separate slider found in reviewed views | Tracker steps, numeric cards and animated stage. |
| SLOOP 2.8.5 | 53 | 26 | Drags verified | Four first-page Effects sends. The Slicer graph visualizes gate timing and the Tracks dashboard has dials. |
| Skiff 2.7.1 | 52 | 52 | Drags verified | Four first-page Effects sends, six normal Mixer faders, six Large Mixer Levels, eight Drum Lane Levels, and eight Level and eight Pan controls on Lane Mix. SKIFF, CRYPT, NEON and QUARK exercised. Empty lanes and replaced mute badges stay passive. |
| Wave Eight 0.6 | 29 | 27 | No separate slider found in reviewed views | Exact app renderer shows ordinary knob value fills, destination modulation meters and USB readouts. No Mixer fader plate as in Prism/Nebula. |
| X0X 1.3 | 29 | 39 | Drags verified | PARTS five Levels, 909 and 808 each have eleven Levels and eleven Pan controls. Sends on the overview are readouts. |
| adrift-0.4.0 | 66 | 14 | No separate slider found in reviewed views | Native code identifies 1x4 numeric parameter cards and pane visualizers. Gain reduction and scope displays are meters. |
| after-images-3.1 | 197 | 58 | No separate slider found in reviewed views | Numeric rows with small fills and animated visualization. |
| atek303-1.4 | 89 | 40 | No separate slider found in reviewed views | Synth panel uses knob value bars within numeric cards. Sequence rows and lower strip show steps and pattern data. |
| baile-0.3 | 30 | 36 | Drags verified | Six strips with Level, Pan, Echo Send and Reverb Send plus Master Mix. Master peak meter stays passive. |
| bgirl-fm1-v0.0.2 | 32 | 46 | Drags verified | FX, Delay, Reverb, Chorus and other LAB ranges. Delay Time follows the drawn order. STAGE Mixer has 18 Level, Pan and Reverb Send rails in two banks. CUT has eight Drum Lane Levels across two active banks. The same native ranges are recognized in Large mode. |
| bubba-machine-0.10.0-beta | 65 | 17 | Exception | Six confirmed native Home Mixer Level rails remain a documented exception. Firmware track selection and Level turn could not be verified reliably through the current host runtime. Peak level stays a passive meter. |
| chipbox-1.7.0-signatureshowcase | 117 | 33 | No separate slider found in reviewed views | Sequencer strips and effect switches. |
| choppah-1.6 | 55 | 51 | Drags verified | LFO Levels Break and FX faders and LFO Groove Swing passed. Adjacent meter and inactive column passive. |
| clatter-pocket-1.0.0-4d661dae | 103 | 40 | Drags verified | Four Sound rails and selected Mixer Level and Pan rails per channel. Channel overview bars are compact readouts. |
| coqui-1.1.2 | 57 | 33 | No separate slider found in reviewed views | Exact source describes Mixer’s segmented numeric tiles and independent level meter. The Pan grid uses a discrete marker readout. |
| cord-1.0.3 | 82 | 13 | No separate slider found in reviewed views | Ordinary numeric parameters and sequencing. |
| dungeon-tracker-1.5 | 29 | 36 | Drags verified | Four first-page Effects sends in standard view and four track Level rails on the Large Mixer. |
| fm-kick-0.5.1 | 35 | 14 | No separate slider found in reviewed views | Final FX strips are effect selection/on-off rows (native Algorithm / key actions). Numeric parameter controls and effect previews are separate. |
| fm1-amy-0.1.0 | 11 | 9 | Drags verified | 36 value rails across ten pages. ECHO is display-only and rejected |
| fm106 | 17 | 26 | Drags verified | 32 synth and sequencer faders tested, including clamped Step and menu guards |
| fmlarynx-0.4.2 | 28 | 14 | No separate slider found in reviewed views | Native parameter numeric editing and vocal graphic. |
| freitakt-1.0.1 | 35 | 23 | No separate slider found in reviewed views | Fixed row dividers, numeric values and graphs. |
| fumi-1.1.1 | 17 | 23 | No separate slider found in reviewed views | The native voice strip shows the preset family and current voice. It is a discrete PRESETS indicator. |
| gabberkix-1.1.0 | 58 | 43 | No separate slider found in reviewed views | Spectra, EQ curves, envelopes and numeric cards. |
| grainpiano-1.4 | 24 | 13 | No separate slider found in reviewed views | Numeric control value fills and separate gesture/grain visualization. |
| hera-1.1 | 30 | 31 | Drags verified | Delay Level, Reverb Level and Reverb Time all passed. Delay Time is a numeric readout |
| hortator-1.0.1 | 45 | 24 | Drags verified | Eight TRACKS level rails passed with direction, reversal and target isolation. Mute badge and step area remain passive. |
| maku-1.0 | 197 | 58 | Drags verified | Four Home volumes, three macros and 27 rails across the nine held views tested. Other layouts in source are web-only previews. Root stops at drawn endpoints. |
| manifold-1.0.7 | 57 | 38 | Drags verified | 238 rails across 69 native pages in the targeted group tests. Categorical separators and CPU meters passive. Theme uses native cycling. |
| mini-grain | 22 | 26 | No separate slider found in reviewed views | Knobs, numeric cards and signal/pattern graphics. |
| mini-ju08-1.00 | 45 | 35 | Drags verified | 38 vertical Edit/Performance rails. FX ordinary value fills have no trough or handle. |
| monk-0.10 | 38 | 29 | No separate slider found in reviewed views | Ordinary bottom numeric cards. |
| omni-0.5 | 30 | 8 | No separate slider found in reviewed views | Ordinary bottom numeric cards and rhythm map. |
| opn1-2.0.1 | 21 | 11 | No separate slider found in reviewed views | Knob faces and numeric panels. |
| polly-0.6.4 | 29 | 26 | Drags verified | Ten Mixer Levels and ten Pan controls. Mixer Tone has ten Brightness and ten Resonance controls. Send overviews are readouts. |
| sidou-2.0.0 | 36 | 19 | No separate slider found in reviewed views | Tracker tables, macro value fills, envelope graphs and numerical knobs. |
| sloopDX 4.0.2 | 66 | 27 | Drags verified | DX7 Voice editor Feedback, Transpose, operator and scrolled envelopes have slider targets. Algorithm opens a diagram on the first native turn. The current Tracks and Sends displays use dials. |
| tekstuur-2.0 | 193 | 58 | No separate slider found in reviewed views | Native numeric control fills and waveform/brush visuals. |
| tribe-0.3-beta | 11 | 12 | Drags verified | Ten Mixer Levels. Thin send accents have no independent trough. |
| zp12 3.0 | 77 | 42 | Drags verified | Eight Home Mixer faders across two native SEL banks. Only the active bank accepts a drag. |
