# VVitches

Super dark, experimental techno with a witch in it, for the M-VAVE FM-1, in F phrygian. Ten tracks (KICK, SNARE,
CLAP, HAT, OPEN HAT, RIDE, BASS, ACID, RAVE, and a VOICE chanting three songs), three versions of each sound, two
patterns played in an order, a RANDOMIZE, ten SAVES, reverb, delay, echo, glitch, a DJ filter, pump, rumble, drive,
sends for each part, and a witch in red-and-white line art on a black screen (her hat, her cloak, a crescent moon) who sings with the voice, her eyes
burning, and now and then is possessed. Only red, white and black.

Built on [Dinghy](https://github.com/zvenson/dinghy) (zvenson), on Felucca's platform (Hügelton Instruments) and
SLOOP's (isod89). GPL-3.0-only, as they are. Dinghy's own README is in `DINGHY.md`.

## The menu

The three lines in the top-left corner are the menu. **HOME** opens it, **SELECT** moves through it, **HOME** (or
**SEL**) opens the page:

| Page | What it shows | What the four knobs do |
| --- | --- | --- |
| PLAY | her, centred: she jolts on the kick and opens her mouth with the singer, and the effects are drawn on her | REVERB, DELAY, ECHO, GLITCH |
| VOICES | the ten tracks (MUTE, or ~N if its pitch wanders) and the selected one's settings; with SING selected, SEL picks the song | LEVEL, TUNE, RAND, CHANCE of the selected track; with ACID selected, CUTOFF, RESO, ENV, SWEEP |
| SEQ | every track of the pattern you EDIT, a row each (KK SN CL HH OH RD BS AC PN SG), the playhead under them when that pattern plays, and "EDIT A  PLAYS B  AAAB" under that. Red tops: accents (ACID) or rolls; joins: slides; holes: 50 % steps | ORDER, EDIT, SWING, ROLL |
| FX | the four effect knobs as bars; FX: TO MIX and REC: SOLO light up | REVERB, DELAY, ECHO, GLITCH |
| MIX | the DJ filter, the pump, the rumble and the drive as bars; whether the filter is low-pass, open or high-pass; the duck, moving | FILTER, PUMP, RUMBLE, DRIVE |
| SENDS | each track's four sends as bars | the selected track's REVERB, DELAY, ECHO and FX sends |
| SAVES | the ten saved songs (key, tempo, order) and the cursor (SELECT); ARP gets you here | REVERB, DELAY, ECHO, GLITCH |

## Play

| | |
| --- | --- |
| keys | the voice (track 10): the middle F (F4) sings her line at her own pitch, the keys around it higher and lower. Each note is the next line of the song |
| **SEQ** | mute mode on / off (SEQ lit): the eleven black keys mute and unmute tracks 1 to 10 (lit: playing); the last one shuffles tracks 2 to 5 (snare, clap, hat, open hat): two or three of them play, the others mute; the white keys go on singing |
| **OCT− / OCT+** | the voice's pitch, a semitone a press, -12..+12 (the keys and the sequencer); the status line says VOX+n |
| **PLAY** | start / stop |
| **GLO** | tap: a random new song: the patterns, the key, a version of every track's sound, and the voice's song and where it sings; hold a second: the one before, all of it |
| **SAVE** | keeps the song: back into its own save (the one it was loaded from or first saved to), or, a new song, into the first empty slot of ten under a made-up four-letter name |
| **ARP** | the SAVES page, and back |
| **HOME** | the menu (PLAY, VOICES, SEQ, FX, MIX, SENDS, SAVES, MIDI) |
| **SELECT** | the track (or, in the menu, the page; on SAVES, the slot) |
| **ENV** | mute / unmute the selected track |
| **SEL** | on VOICES: the selected track's next sound (three each; SING: the next song); on SAVES: load the slot; recording: delete the note |
| **EDIT** | recording on / off |
| **LFO** | recording: a note at the cursor; again on it: a roll (an accent on ACID), again: a maybe (a slide on ACID), again: plain |
| **ALGORITHM** | recording: the cursor along the steps; else the length |
| **PRESETS** | the tempo |
| KNOB1..4 | what the page says (below) |
| **FX** | the knobs between the effects (REVERB, DELAY, ECHO, GLITCH) and the mix (FILTER, PUMP, RUMBLE, DRIVE); on the FX or MIX page, the other page. The main screen's bottom line says which, with their values (red: effects, white: mix) |
| **REC** | solo hat: every track muted but the hat (track 4), whichever track is selected; again, the mutes as they were |
| MASTER | the volume |

## MIDI and sync (the MIDI page)

The FM-1 has USB-MIDI (in and out), a TRS MIDI IN jack, and audio out; no CV or gate jacks. The MIDI page (HOME,
then SELECT to MIDI) sets what VVitches does with them: SELECT to a setting, SEL or KNOB1 to change it.

| Setting | | |
| --- | --- | --- |
| CLOCK | AUTO | follows a MIDI clock (and its start / stop) while one comes in, its own tempo otherwise |
| | INTERNAL | its own tempo; incoming clock and start / stop ignored |
| | EXTERNAL | follows the clock only; without one the sequencer waits |
| CLOCK OUT | OFF / USB | sends MIDI clock (24 a beat, straight, swing or not), start and stop over USB at its own tempo |
| NOTES OUT | OFF / USB | every note the sequencer plays goes out over USB, track n on channel n (1 kick .. 10 voice), with its note-off |
| MIDI IN CH | OMNI / 1..16 | the channel incoming notes are taken from; they play the voice, C4 her own pitch |
| SYNC OUT | OFF / 1/4 / 1/8 / 1/16 | a 10 ms click on the audio out's right channel on every beat (eighth, sixteenth), the mix mono on the left: Pocket Operator / Volca style sync |

Under them: the tempo of a clock coming in, if one is.

With a Eurorack: to have the rack lead, send MIDI clock from its MIDI module into the TRS MIDI IN (CLOCK on AUTO or
EXTERNAL). To have VVitches lead, either CLOCK OUT over USB to a USB-host MIDI-to-CV module (or a USB-MIDI host box
and a MIDI-to-CV module), or SYNC OUT: the right channel into a clock input that takes audio sync, with MASTER up
(the click's level follows it); some inputs want a hotter pulse, through a sync or trigger converter. The click
lands within a few milliseconds of the beat.

## The saves

Ten slots in the flash, empty to start (the SAVES page: ARP, or the menu), each song under a four-letter name made
up when it is first saved (LECI, HISU). **SAVE** keeps the song you are playing in its own slot (marked < on the
SAVES page): the one you loaded, or the one it went to the first time; a new song (after GLO) goes (both patterns,
the key, the swing, the order, the length, the tempo, each track's sound and the voice's song and pitch) to the first empty slot; with all ten full, on the SAVES page it goes over the slot under the cursor. **SEL** on the SAVES page
brings the slot back with only the hat playing (track 4) and the rest muted, every save the same way, so moving from
one to the next is smooth: unmute the rest as it plays (SEQ, the black keys), and the
track builds. A save stops the sound for a moment while the flash is written.

## Three of each sound

| Track | 1 | 2 | 3 |
| --- | --- | --- | --- |
| KICK | industrial, tuned to F1 | BOOM: long, deep, saturated | PUNCH: short, clipped hard |
| SNARE | metal, torn noise, a gated room | CRACK: tight, bright wires | STATIC: torn white noise |
| CLAP | in a dark room | SLAP: tight, dry | CAVE: a cave answering |
| HAT | dark metal | TICK: a tiny click | CRUSH: bit-crushed metal |
| OHAT | dark metal, hissing | HISS: long noise | WASH: a classic open hat, ringing |
| RIDE | a sheet of metal | BELL: a dark bell | DARK: a real ride, a dense wash |
| BASS | a distorted sub | REESE: detuned saws | 808: a long booming sub |
| ACID | the saw | SQUARE: hollower, meaner | GRIT: the saw, a square an octave under, driven harder |
| RAVE | a rave stab: a big minor chord of detuned saws, driven, the filter snapping shut | HOOVER: detuned saws bending down, an octave under them | SIREN: a dark siren rising an octave, a half step grinding against it, a sub under it |
| VOICE | BURN: a demonic chant | SALT: a whisper | BONE: a growl |

On the VOICES page each track shows its sound and its version (2/3); select the track and press **SEL** for the next: you hear it at once, and its name flashes in the title. **GLO** picks a version of each at random, and the voice's song. The sounds are kept as IMA ADPCM (four bits a sample) where
that stays clean, 8-bit PCM where it does not (the noisy ones: hats, snares), and the firmware decodes them as they
play.

## Her

She opens her mouth with the voice's syllables, her eyes burn red and her head shakes while it sings, and every
five to twelve seconds while it plays she is possessed: upside down, negative, a moment. She jolts on the kick. Turning a knob shows its own animation on her, the look only (the sound is the knob's), its name
in the title: REVERB her ghosts either side, DELAY copies of her trailing off, ECHO blood running, GLITCH rows torn,
FILTER the dark closing in, PUMP a harder jolt on the kick, RUMBLE the screen shaking, DRIVE fire rising; each as
strong as the knob is turned up.

## Each voice: level, tune, random pitch

On the VOICES page the knobs belong to the selected voice:

- **LEVEL** (KNOB1): how loud it plays, 0..127.
- **TUNE** (KNOB2): moves it up or down, -12..+12 semitones.
- **RAND** (KNOB3): random pitch. Each time it plays (a key, a step, MIDI) it may land up to RAND semitones above
  or below where it should, 0..12.
- **CHANCE** (KNOB4): how often RAND moves it, 0..100 %. At 100 % every note lands somewhere new; at 30 % most
  play true and some wander.

Everything starts playing true. Random pitch on the hat, the acid line or the singer is worth a try. All of it, the
pattern and the mutes are kept in flash.

## The sounds

| # | Track | |
| --- | --- | --- |
| 1 | KICK | industrial: a deep sine tuned to F1, hit hard and driven, a dirty tail (22 kHz) |
| 2 | SNARE | a low thud, ringing metal, torn noise, a gated room (22 kHz) |
| 3 | CLAP | hands in a dark room, the walls answering (22 kHz) |
| 4 | HAT | a closed hat, dark: lower metal, grit (22 kHz). It chokes the open hat |
| 5 | OHAT | an open hat: the same metal, left to hiss (22 kHz) |
| 6 | RIDE | a sheet of metal struck in a warehouse: clang, rattle, a long wash (22 kHz) |
| 7 | BASS | a distorted sub drone: F1 on the F3 key (C2 on C4) |
| 8 | ACID | a 303-style synth: a saw through a four-pole filter with the resonance near the edge, swept down on every note and driven. Accents open it further, and accents in a row further still; a slide glides into the next note. Its knobs (VOICES page): CUTOFF, RESO, ENV, SWEEP (how far it rides up and back by itself over about half a minute; 0: you ride CUTOFF yourself). C2 on the C4 key |
| 9 | RAVE | rave sounds in the song's key: a stab, a hoover, a siren (22 kHz). C minor on the C4 key: the song's root plays them in its key |
| 10 | SING | three songs, three voices: one line of the song each SING note, in turn (PLAY starts the song again at its first line). Each line is one bar at 132 BPM (11 kHz). On the VOICES page, with SING selected, **SEL** picks the song |

## The sends (SENDS page): the effects on each part

The effects are for everything, and for each part on its own: each track has four sends, 0..127, that say how much
of it goes to the **REVERB**, the **DELAY**, the **ECHO**, and the **FX** (the glitch; what does not go to FX plays past it,
untouched). The REVERB, DELAY, ECHO and GLITCH
knobs set the effects themselves; the sends set who is in them. Select a track (SELECT) and turn the four knobs.
Reverb only on the rave stabs, the delay only on the singer, the glitch chopping only the hats: like that. It starts with
everything sent to everything, but the kick and the sub kept dry of the reverb, delay and echo.

## The mix (MIX page)

| Knob | |
| --- | --- |
| FILTER | a DJ filter on everything: left of the middle a low-pass closing down to 40 Hz, right of it a high-pass opening up to 4 kHz, the middle open. For build-ups, breakdowns and drops |
| PUMP | the kick ducks everything but the drums, which swells back over the beat: the techno pump |
| RUMBLE | the kick through a dark feedback, only its low end kept, ducked by the pump: dark techno's rumble. It is the low end of the starting pattern (the sub BASS track is written but muted) |
| DRIVE | the whole mix pushed into saturation, the level brought back down: denser, not louder |

## The songs

    1  BURN (a demonic chant)           2  SALT (a whisper at your ear)          3  BONE (a guttural growl)
    Burn the night, burn it slow        Salt on the floor, salt on the door      Bone to dust
    Hear her call from below            Count to nine and close your eyes        Dust to flame
    Ash and bone, moon and stone        Black as ink and cold as rain            Speak no more
    We are hers, we are home            She is here behind you now               Her secret name

Chanted low in F phrygian on the root, the flat second, the tritone and the half step under (a RANDOMIZE in
another key sings them in that key). Each line is three layers of the same words: the voice with its formants
dropped (a longer, inhuman throat), the octave under it (a growl) and a whisper (the words with no pitch), driven
into distortion; song 1 leans on the voice, song 2 on the whisper, song 3 on the growl. `tools/gen_vocals.py` makes them: each word is
spoken by a neural text-to-speech voice ([Piper](https://github.com/rhasspy/piper), MIT), then remade as singing
with the [WORLD](https://github.com/mmorise/World) vocoder (pyworld): the vowel held for the note, the consonants
quicker, the pitch set to the melody with vibrato, the formants moved, the layers stacked. The voices: song 1 Piper's "Kathleen", trained
on the [Kathleen dataset](https://github.com/rhasspy/dataset-voice-kathleen) (CC0); songs 2 and 3 Piper's LibriTTS
voice, speakers 396 and 539, trained on [LibriTTS](http://www.openslr.org/60/) by Heiga Zen et al. (CC BY 4.0).
Change the words or the melodies in `LINES`, `LINES2`, `LINES3` there and run it again (it says what it needs), then
`tools/gen_samples.py`. Or sing them yourself: `samples/sing_<song>_<line>.wav`, a bar each.

## The sequencer

A track for each of the ten, 16 steps each, in two patterns, A and B. A step keeps a note and the effects you held
while you wrote it, so a step can bleed, burn, reverse or stop the tape on its own. Each track plays one note at a
time; the tracks play together, and you mute the ones you don't want.

**RANDOMIZE**: tap **GLO** (when not recording) for a new song: both patterns, every track, in a new key (F, F#, G,
E, Eb or D phrygian: where dark techno lives) and a new swing. Not noise: four on the floor (now and then a kick more), snare and clap on the
backbeats in one of four ways, hats in one of three styles with a roll or two, open hats on the offbeats, a ride
or not, a sub bass on the offbeats, rolling or syncopated, an acid line on the root, the flat second and the tritone in the
gaps between the kicks with accents and slides, a rave stab or two, the singer in the key. B is A with a fill: the kick drops out
or rolls, the snare rolls up, the hats stutter, the acid climbs to the flat second and the tritone or changes, the rave answers a half step up. The mutes, the knobs,
the order and the tempo stay. **Hold GLO** a second to put the song before back (hold it again for this one).
While recording, GLO still clears the selected track.

On the SEQ page the knobs arrange it: **ORDER** (A, B, A B, or A A A B: three bars and a fill), **EDIT** (the
pattern you see, write and clear), **SWING** (every second 16th late, 50 % to 75 %) and **ROLL** (how many hits a
roll makes: 2, 3 or 4).

It starts at 132 BPM in F phrygian, A A A B. A: four on the floor tuned to F, a clap on 2 into the reverb, a snare
on 4, hats on the off-16ths, two open hats, an acid line on the root with the flat second and the tritone, a rave
stab, a line of the chant each bar; the ride and the sub bass written but muted (the rumble is the low end). B,
the fill: the kick drops the last beat, the snare rolls up, the hats stutter, the acid climbs to the tritone, the
rave answers a half step up.

On the drum tracks (and the rave and the singer), **LFO** on a note while recording makes it a roll, and again a step that
plays half the time.
On the ACID track the same presses give an accent, then a slide into the next note.
An acid note lasts a little over half a step unless it slides.

| | |
| --- | --- |
| SELECT | the voice, and its track: the step line shows it, recording writes into it |
| ENV | mute / unmute the selected track, its notes and its effects (ENV lit: muted) |
| PLAY | start / stop. A MIDI clock coming in drives it instead (6 clocks a step), START and STOP too |
| EDIT | recording on / off |
| keys (recording, stopped) | write the selected track's step under the cursor, then the cursor moves on |
| keys (recording, playing) | write the step under the playhead, or the next if you are late: live recording |
| hold FX / REC / ARP / SEQ while writing | the step keeps those effects |
| SEL (recording) | a rest; with an effect held, an effect-only step |
| GLO (recording) | clear the selected track |
| ALGORITHM | recording and stopped: the cursor; otherwise the length of all tracks, 1..16 |
| PRESETS | the tempo, 40..240 BPM |

Under the page, the track bar: a cell for each of the seven tracks, in SELECT's order. White: it plays; red: it just hit;
a red outline with a line through it: muted; a thin outline: nothing written on it. The bar under a cell marks the
selected track. The status line shows the voice on the left and the octave, or the tempo and length, on the right
(red while recording). The bottom line shows the selected track's steps: a filled square = a note, an outline =
a rest, red = it carries an effect (with a hole: REVERSE or TAPE STOP), a dot = past the pattern's end. A white
bar is the playhead, a red bar the cursor. Turning a knob shows the knob values for a moment.

## Try it in a browser

`web/build.sh` compiles the firmware, unchanged, to WebAssembly (it needs zig: `pip install ziglang`) and puts it in
one self-contained page, `build/vvitches-web.html`: the screen, the knobs, the buttons and the keys around it, the
computer keyboard and a MIDI keyboard to play it. `web/web_platform.c` stands in for the FM-1's hardware, as
`tests/host.c` does for the computer tests. It is the firmware's own code, not the hardware emulated: for that,
build the `.fwsc` and open it in fm1-emu.

## Build

As Dinghy (see `DINGHY.md`, steps 2 and 5): Linux x86-64 (or Docker / WSL), the JieLi toolchain and SDK, then

```sh
python3 tools/gen_samples.py                 # the voices -> firmware/src/vvitches_samples.h (already generated)
tests/run_host.sh tests/scripts/vvitches_demo.txt   # on your computer: build/host/vvitches.wav + screen PNGs
tests/run_host.sh tests/scripts/vvitches_seq.txt    # the sequencer, recorded and played
tests/run_host.sh tests/scripts/vvitches_fx.txt     # every knob up
tests/run_host.sh tests/scripts/vvitches_tracks.txt # the tracks, muted and unmuted
tests/run_host.sh tests/scripts/vvitches_menu.txt   # the menu and its pages
tests/run_host.sh tests/scripts/vvitches_techno.txt # the build-up, the acid sweep, the singer, the effects
tests/run_host.sh tests/scripts/vvitches_song.txt   # the song: her voice and the lyrics on screen
tests/run_host.sh tests/scripts/vvitches_full.txt   # the DJ filter, pump, rumble, drive, swing, the acid's knobs
tests/run_host.sh tests/scripts/vvitches_random.txt # randomize and undo, the three songs, the sends
tests/run_host.sh tests/scripts/vvitches_dark.txt   # the dark default, the three voices, randomize, a breakdown
tests/run_host.sh tests/scripts/vvitches_controls.txt # the voice keys, pitch, saves, mute keys, versions
./build.sh                                   # -> build/vvitches.fwsc
./fm1-live --fwsc build/vvitches.fwsc        # try it in fm1-emu before your FM-1
python3 tools/fm1_install.py build/vvitches.fwsc    # onto the FM-1 (hold OCT- at power-on for the USB rescue)
```

## Her picture

Two line drawings, `art/calm.png` and `art/scream.png`, become the screen's two faces with
`python3 tools/gen_art.py` (-> `firmware/src/vvitches_art.h`): red ink stays red, grey and yellow ink turn white,
on black. She shows the scream with the voice's syllables, while the ECHO or DRIVE animations run and when she is
possessed, the calm face otherwise. To change her, replace the two PNGs (2560 x 1440, the figure inside the box
`CROP` in the script) and run it again; the eyes and mouth positions for the blood are in `feats` there.

## Your own voices

The voices are synthesised by `tools/gen_samples.py`, no recordings, so nobody else owns them. To use your own,
put a WAV at `samples/<name>.wav`, the name in lower case (`samples/kick.wav`, `samples/rave.wav`,
`samples/sing_1.wav`, ...) and run the script again; it resamples to the sound's rate, 8-bit. (ACID is a synth, not
a sample.) Only use recordings you made or that are licensed for it (CC0 is easiest):
this firmware is GPL and whoever gets it gets everything in it. About 500 KB of flash is free for code and
voices together; the 37 sounds use 395 KB (the twelve sung lines are most of it). The real build (`./build.sh`) says
how much of the 568 KB the whole firmware takes, and stops if it does not fit. The names and order are in `main()` of `tools/gen_samples.py`.

## Before a release

- The package identity is `FM-1_95N` in `tools/build.py`. Check the FM-1 Firmware Hub that nobody uses 95N.
- `docs/MAKE-IT-YOURS.md` has the rest: releases, and getting into the hub.

## Files

- `firmware/src/vvitches.c`: the synth, the effects, the picture (all of it)
- `firmware/src/vvitches_samples.h`: the voices (generated)
- `tools/gen_samples.py`: makes the sounds; `build/samples/*.wav` to hear each one
- `tools/gen_vocals.py`, `samples/sing_*_*.wav`: the three songs
- `web/`: the browser version (`web/build.sh`)
- `art/`, `tools/gen_art.py`, `firmware/src/vvitches_art.h`: her two faces
- `tests/scripts/vvitches_demo.txt`, `vvitches_seq.txt`, `vvitches_fx.txt`: scripted performances for host mode
