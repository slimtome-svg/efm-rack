# EFM Rack 2.1.89

On fresh loads, 41 engines use the direct host path and 59 use emulation. Twelve additional host engines are available for audition. Named preset recall and edited-patch restoration on these twelve are still under test.

## Install

Quit Rack, then place the **unopened** Apple silicon beta .vcvplugin file in the plugins-mac-arm64 folder inside your Rack user folder. Rack's Help menu can open the user folder. Reopen your working patch.

## Keep your engines in one patch

Press **A** to open the normal chooser. A fresh module lists 100 bundled engines. A lowercase **e** beside an engine means it uses chip emulation. An unmarked engine uses its host build. Saved hardware patches can retain emulation to preserve their sound. Click any engine to load it. Use **+ Folder** to add your own packages. The rack reads all .fwsc packages in that folder in one operation. Add another folder the same way to extend the collection. Save the patch. The saved patch embeds the engine bank and can reopen it if the original files move. The patch will grow by the size of the imported collection plus encoding overhead.

With the engine picker open, click a name to switch. You can also turn knob 5 to highlight an engine and press it to load. Scroll long lists. Press A again to dismiss the picker. The active engine keeps playing as you browse. Switching starts the selected engine; its firmware's saved flash data is retained when you return. Use the firmware's Save command for edits you want retained. Patch cables and the external Audio module stay in place.

In the two-slot overview, right-click either display and choose **Unload engine A** or **Unload engine B** to stop that engine. Click the empty display to choose another engine. Rack’s Undo restores the unloaded engine and its saved edits.

## Panel shortcuts

**A** opens the engine picker. **B–D** open useful firmware pages or Rack views
for the active engine. Controls → Shortcuts lists their current assignments.
Knobs 1–4 turn the parameters shown on the native display. Knob 5 keeps its
navigation mode and confirms the engine picker. All five dials turn
continuously in either direction. The values shown by the firmware retain
their native limits. The native button lists are
under Sound, Play and System. To replace a shortcut, right-click the module and
choose Button B, C or D. Choose Engine default to return to the profile.

## Effects

Click **Effects** at the top of the panel, including while browsing presets.
The right display shows the firmware's effects page. Use the controls shown
there. On most engines, clicking Effects again follows the native FX button's
page cycle. In Clipper, Effects opens Sends and another click advances to Filter. The Filter header displays Notes as a native navigation option. This shortcut is separate from the B–D assignments.

Baud Girl opens its native Effects list. Click a row to toggle it or press B
to edit the highlighted effect with knobs 1–3. ChoralRoot opens the native FX
section of its sound editor, using the current part if the editor is already
open. Bubba Machine shows **FX Sends** for the mixer, where knobs 3 and 4
control delay and reverb for the channel under the cursor.

FMLarynx and MAKU use held layers. Click Effects to enter, then click **FX Held**
to release. On FMLarynx, knobs 1–4 edit delay and drive. On MAKU, the native
SELECT, PRESETS and ALGORITHM encoders edit SINK timing. Chipbox's punch-in
effects use the native keybed, so it has no dedicated Effects entry. FM1 AMY
opens its editable EQ page. The firmware's Echo page is display-only.

### Native slider editing

Drag a supported rail on the native display in the direction it runs.
Horizontal rails increase to the right and vertical faders increase upward.
Physical knob editing remains available. On the standard Effects sends pages
that show a percentage, click the percent readout to enter a whole value from
0 to 100 when the entry field opens.

For Skiff, Felucca, Dungeon Tracker and GHOULBOX, the **Large** display mode
places track Level rails in the Mixer. On zp12 3.0, tap native **SEL** to switch
the active Home Mixer bank. On Prism and Nebula, unlock the lower row to
return the upper four Mixer faders to their native controls.

The included slider coverage report lists the tested pages and exceptions
from the original 57-engine test roster.

The A-button engine picker lists bundled and imported firmware names in
case-insensitive alphabetical order.

## Presets on the other engines

Open Controls → Presets. Choose a category on the left, then click the item on the right. Category clicks change the list on screen. A patch click recalls that sound directly. Drum kits, scenes, rhythms, songs, breaks and clips use the engine's own names. Engines that time pattern changes to the next musical boundary keep that timing. Scroll each column independently.

On Baile, the FM track category addresses its single FM voice. On Bubba Machine, choose a machine's bank to load a sound on its track. On Melodee, select one of the four synth parts to load a synth sound. OPN-1, GABBERKIX and Mini-Grain show which user slots are empty. In Chipbox, use Controls → System → Home to close the native Quick Start. Open the native project browser, highlight a project, then choose Open project. Maku exposes macros for its focused part.

This private build includes 99 hardware packages under Firmwares and a separate ChoralRoot host build. ChoralRoot’s Casio and Prophet banks are excluded. Source.zip contains the Rack and emulator bridge sources, host changes and credits.

## Engine audio routing

Baile, Bubba Machine and Hera receive Rack pitch/gate and external MIDI through
their native USB MIDI inputs. Bubba listens on each native track's MIDI
channel. New modules follow Bubba's selected native track for pitch/gate.
Older saved patches keep their assigned channel. To opt in, use
**Pitch/gate MIDI channel → Follow Bubba track**. The first drum lane is
MIDI note 48 (−1 V at Rack pitch input); Bubba maps notes to lanes modulo 16.

For JIANT's Input presets, set the native USB Audio mode to **IN+OUT**
on the **USB** page of the firmware menu. Connect Rack Audio In and use
a Rack output pair set to **Synth** to hear JIANT's processing. A pair set to
**Thru** carries the direct input. Native presets in KEYS mode also need a
note on the selected track's channel. JIANT's startup Bluetooth warning
can be dismissed with a native key. Bluetooth hardware and SWARM are outside
the USB audio input path.

## Note Hold
In Controls, open Play and click Note Hold. For every engine, you can also right-click the module and choose Play > Note Hold. Release a note or chord to hold it. After all keys are up, play the next note or chord to replace it. Turn Hold off to release sustained notes. The setting is saved with the Rack patch. Sustained notes are cleared when you change engines. The control works on incoming MIDI and pitch/gate notes, independently of a firmware's arpeggiator or sequencer. A percussive envelope may decay while a note is held.

## Engine manuals

On Controls, choose Info below System. Scroll with the wheel or click Up and Down. Project / docs and Developer open the associated websites. Close returns to your previous selection. Each bundled firmware has its own guide.

### Working with the expanded engine bank

The bundled chooser includes Baud Girl FM-1+VA 102, April OS Beta 1.1,
ChoralRoot 0.46, GHOULBOX 2.4, Jangada 1.0.1, sloopDX 4.0.2 and zp12 3.0.
The module identifies them by content, including when their files are renamed.
Open **Controls → Presets** for the categorized browser or **Controls → Info**
for playing instructions and developer links. Opening the browser, scrolling
and selecting a category leave the engine running. Clicking an item sends its
native recall command or auditions the indicated zp12 pad. Empty project slots
are reported when clicked.

For imported hardware firmware, existing user projects and sound data travel with the emulated firmware state saved in each patch.

Baud Girl's four banks show names read from the firmware's preset storage in
slot order. Saved user names appear in the browser. A fresh emulated
install starts with the emulator's starter voices and initialized slots. April OS can select a populated sample on the current
track or recall a populated project. The supplied FLUTE is in sample slot 01
on a fresh install. ChoralRoot recalls the chord part. Once its native preset
popup expires, a blank native display shows the last Rack-recalled preset name
and slot. The firmware's own display takes over as soon as it draws again. GHOULBOX and Jangada
recall the current track. In sloopDX, choosing a Drum Kit recalls it on track 4
and sends subsequent Rack pitch/gate notes to its configured MIDI channel
(default 10). Try MIDI note 36 for the kick in the default GM map. Choosing a
DX7 Factory sound returns pitch/gate to the configured melodic channel.
To drive a fixed channel, right-click and choose Pitch/gate MIDI channel,
then select a number. Incoming MIDI keeps its original channel. zp12 plays
the kit from its imported firmware and selects loops at the native boundary.

### Play two engines in one module

Click **Slots** under the display or hold **Select** for half a second and release it. Turn **Select** to highlight A or B and click the knob to enter, or click the slot row. The standard **A** button opens the firmware picker for the slot you are editing. When you return to the chooser, both firmware instances keep running.

With two engines loaded, the default pitch/gate wiring sends lane 1 to Slot A and lane 2 to Slot B. Lanes 3 and 4 also go to A. With default routing, connect outputs **1/2** for a stereo mix of both engines. To send A through a delay and B through a reverb, connect **1/2** to the delay and **3/4** to the reverb. Patching either jack of 3/4 separates B from the mix; unplugging both brings B back into 1/2. For a fixed split even when the second effect is unplugged, right-click the module and choose **Separate stereo outs: A → 1/2, B → 3/4**. The patch remembers this choice. Use **Slot routing** in the module context menu to change lane assignments and stereo output pairs. Both engines receive the clock, reset and audio input. The regular MIDI and editing controls apply to the slot shown under the display.

Save the Rack patch to keep both firmware packages, native saved data, supported browser selections and routing. For firmware that offers its own Save command, use it before saving the Rack patch to preserve in-engine edits. An existing single-engine patch opens as Slot A with its original routing.

### Load the original 128 Baud Girl factory presets

Baud Girl's Version 102 Device Manager offers M-VAVE's original FM-1 factory
bank as a [separate .syx download](https://baudgirl.com/fm1/presets/fm1-factory-presets.syx).
Keep that file on your computer. In Rack, load the exact Baud Girl FM-1+VA 102
firmware, then right-click the module and choose **Import Baud Girl preset bank…**.
Choose the downloaded .syx and confirm the firmware restart. Save the Rack patch
to retain the imported presets. **Controls → Presets** lists their stored names
in the original Bank A–D order.

Import fills slots whose voice and settings still match the emulator's starter
data. It preserves saved changes and unrelated flash data. On a fresh import,
all 128 slots are eligible. A complete 128-slot Baud Girl Device Manager preset
backup in the same .syx format can also be used. Save unsaved firmware edits
before importing. The factory presets are supplied separately by Baud Girl.

On Baud Girl's native **Effects** list, click a visible effect's name or On/Off
value to switch it. Use the native SELECT control to scroll to Chorus and Phaser.
Press B from the Effects list to open the highlighted effect. Turn knobs 1–3
to change its first three sound parameters. For Delay these are Feedback, Rate
and Mix. B returns to the Effects list. Outside Effects, B opens Effects, C
opens Edit and D opens the Sequencer. Controls → Shortcuts shows the current
button assignments. Native SEL and HOME remain available through the panel or
button mapping menu. The first four knobs no longer repeat panel button actions
when pressed.

Previously saved non-default B–D mappings continue to override the engine
defaults. Older patches stored the former defaults as ordinary numeric values,
so a former default value uses the new engine default until explicitly assigned
again. New patches distinguish a custom assignment from the engine default.

The bundled ChoralRoot 0.46 host uses the cleaned preset bank.
Play the chord sound on ChoralRoot's MIDI Perform channel (channel 1 by default).
The separate bass sound follows ChoralRoot's MIDI Bass channel.
The preset name appears in the firmware's temporary readout. The native Chord
view can be blank when no chord is held.

April OS sample rows show the active firmware's sample names and which slots
are empty. A fresh Beta 1.1 import creates FLUTE in slot 01 and has 31 empty
sample slots. Select a track on April's native display before choosing one of
its stored samples in Rack. Empty slots leave the previous sample assigned.
On April's native Home page, click **Sample** or **Tracks** to switch tabs.

For recording, connect a signal to Rack **Audio In** and press native
**Record** to open the monitor. Press **Record** again to capture, then
**Play** to preview on a Synth output pair. Turn knob 3 to open the sample
save page, use Algorithm to select an empty slot, then turn knob 1 and
confirm the sample name with **SEL**. Save the Rack patch to retain it.

