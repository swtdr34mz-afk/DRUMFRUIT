# DRUMFRUIT INSECT

A 10-voice analog-style drum machine in the manner of the Arturia **DrumBrute Impact**, as a **VST3** for Windows, the
Mac and Linux, an **AU** for the Mac, an **LV2** for Linux and a **standalone app**. By **swtdr34mz**.

Unofficial: not made, endorsed or supported by Arturia. Its own sounds and patterns.

![DRUMFRUIT INSECT](docs/panel.png)

## Download

[Releases](https://github.com/swtdr34mz-afk/DRUMFRUIT/releases/latest): `DRUMFRUIT-INSECT-<version>-Windows.zip` (the VST3),
`DRUMFRUIT-INSECT-<version>-macOS.zip` (VST3, AU, app), `DRUMFRUIT-INSECT-<version>-Linux.tar.gz` (VST3, LV2, app).

**Windows:** the folder `DRUMFRUIT INSECT.vst3` into `C:\\Program Files\\Common Files\\VST3\\`.
**Mac:** `DRUMFRUIT INSECT.vst3` into `~/Library/Audio/Plug-Ins/VST3/`, the `.component` into `~/Library/Audio/Plug-Ins/Components/`, then once in Terminal: `xattr -cr ~/Library/Audio/Plug-Ins/VST3/"DRUMFRUIT INSECT.vst3" ~/Library/Audio/Plug-Ins/Components/"DRUMFRUIT INSECT.component"`.
**Linux:** the `.vst3` into `~/.vst3/`, the `.lv2` into `~/.lv2/`.

Join the Discord for bugs and wishes. Support: [ko-fi.com/swtdr34mz](https://ko-fi.com/swtdr34mz)

## The instruments

| Instrument | Knobs | Color |
|---|---|---|
| Kick | Decay, Pitch, Level | Drive |
| Snare 1 | Decay, Tone/Snap, Level | Body |
| Snare 2 | Decay, Tone, Level | Clap |
| Tom Hi / Low | Pitch, Level (both) | Decay |
| Cymbal | Cym Decay, Level | Cym Tone |
| Cowbell | Level | - |
| Closed Hat | Hats Tone (both hats), Level | CH Decay |
| Open Hat | Open Hat Decay, Level | Harmonics |
| FM Drum | Mod Pitch, FM Amt, Decay, Carrier Pitch, Level | Pitch Env |

Output circuit: **Distortion** (with On) and **Master Volume**. The closed hat chokes the open hat, as on the Impact.

## ORIGINAL | VIBE

Under the orange strip, a plate screwed on (not on the Impact). **ORIGINAL**: the Impact as it is, the plate dimmed
and silent. **VIBE**: a reverb with a send for each pad (Decay, Return) and a master filter over everything, reverb
included (Cutoff, Reso, LP 24 dB / BP / HP 24 dB). MIDI CC 74 moves the cutoff around its knob (64 = where the knob
is), CC 121 sets it back.

## MIDI

**MIDI: GM** (the key in the kit bar, the default): the General MIDI drum map, what pad controllers and drum racks send -
Kick 36 (35), Snare 1 38 (40), Snare 2 39, Tom Hi 50 (47, 48), Tom Low 45 (41, 43), Cymbal 49 (51, 52, 55, 57, 59),
Cowbell 56, Closed Hat 42 (44), Open Hat 46, FM Drum 37. Color: from 60 up (Kick 60 ... FM Drum 69; the cowbell has none).
**MIDI: CLASSIC** (projects from before 1.7): the Impact's own map - Kick 36, Snare 1 37, Snare 2 38, Tom Hi 39, Tom Low
40, Cymbal 41, Cowbell 42, Closed Hat 43, Open Hat 44, FM Drum 45; Color 12 higher (48 ... 57).

**Outputs:** besides the main output every drum has its own stereo output (off until you switch it on in the DAW - in
Ableton: the track's "Audio From" set to DRUMFRUIT INSECT and the drum). **OUTS: MIX** (default): every drum plays in the main mix, the own outputs stay silent.
**OUTS: SPLIT**: a drum whose output is on goes there dry, at the master level, and leaves the main mix (and the
distortion and VIBE). In Logic: expand the multi-output channel, then set SPLIT. Velocity 100 and
up plays the accent. The pads send their notes out (velocity 127 accented, 96 not), so a DAW can record them.

## The sequencer

64 patterns (banks A ... D), up to 64 steps, each step with accent, Color, repeats (1 ... 4) and a timing shift.
Polyrhythm (each track its own length), swing 50 ... 75 % (the pattern's, or a track's own), randomness, time
division 1/8, 1/8T, 1/16, 1/16T, 1/32. It runs on the DAW's transport (bars and loops in sync); with the DAW stopped,
and in the standalone app, on its own clock (PLAY on the panel). Bank A has 16 factory patterns.

## The panel

Mostly as on the Impact. One difference: there is one mouse, so **Shift** and **Last Step** latch (click, then
the second button; they let go by themselves), **Erase** and **Copy** arm (they blink until done or clicked again).

| | |
|---|---|
| Pads | play (Color held: the Color sound; ACCNT mode: accented). Shift + pad: select without playing |
| TYPE | the tom and cymbal/cowbell pads (and which level the Cym/Cow knob sets) |
| STEP mode | the steps of the selected instrument; Color held: Color events. Click a lit step to choose it (it blinks), again to clear it. A chosen step: the strip sets its repeats (1..4), Shift + Swing its timing |
| ACCNT mode | the selected instrument's accents |
| PTRN / BANK | the steps choose the pattern / the bank (A..D) |
| SONG | each step adds that pattern to the chain; it plays one after the other. Erase in SONG: a new chain |
| Erase + pad / step | that instrument's track / that step cleared |
| Erase + Ptrn (Bank) + step | that pattern (bank) cleared |
| Copy + pad + pad | the first instrument's track onto the second |
| Copy + Ptrn (Bank) + step | this pattern (bank) copied there |
| Save / Shift + Save | the pattern / the bank remembered; **Shift + Song (Revert)**: the pattern back as saved |
| Last Step + step | the pattern's length (with polyrhythm: the selected track's) |
| << >> | the pages of a longer pattern; Shift + <<: the view follows the playing page; Shift + >> (Extend): doubled |
| Shift + step 1..5 | time division 1/8, 1/8T, 1/16, 1/16T, 1/32 |
| Shift + 9 / 14 / 16 | strip as roller or looper / a new pattern at the end of the playing one or at once / polyrhythm |
| Touch strip | roller: the selected instrument (and held MIDI notes) rolled at 1/4 .. 1/32; looper: the pattern looped there |
| Current Track | swing and random for the selected track alone |
| Rec / Shift + Rec | record pads and MIDI into the pattern (rolls too) / unquantized (blue) |
| Sync | SYNC: the sequencer follows the DAW's transport; FREE: its own clock (Play/Stop); PADS: no sequencer, the pads and MIDI just play the drums |
| Mute / Solo | lit: the group is on and the pads put instruments in or out (they glow). Shift + Mute/Solo: group cleared |
| Tap Tempo | tap the tempo (it blinks with the beat) |

Right-click a knob: the DAW's own menu for it (MIDI learn, automation). Shift key + drag: fine. Double-click: its

- **Tooltips:** hold the mouse over a control: its name and one line on what it does. The **?** opens the manual and switches the tooltips off and on (for all swtdr34mz plugins).
default. The project keeps everything: sounds, the 64 patterns, the song.

## Kits

The bar over the panel holds the **kit**: the sound of all ten drums - every instrument's knobs, Color, accent, the
distortion and the VIBE mode with its filter, reverb and sends. Tempo, patterns, song and the master level are not
in a kit, so a kit can be switched while the beat plays.

- ◀ ▶ step through the kits; a click on the name lists them all (factory kits, your kits, the kits folder).
- **SAVE** keeps the sound as your own kit, a file in `Documents/DRUMFRUIT INSECT/Kits` (`.dfkit`) - share it,
  or drop kits from others into that folder.
- A `*` after the name: the kit was changed since it was loaded.
- In the DAW the kits are the plugin's programs; the project remembers the kit.

12 factory kits: INSECT CLASSIC, DUSTY BOOM BAP, TECHNO BEETLE, ACID ANT, INDUSTRIAL MOTH, TRAP CRICKET, DUB WASP,
LOFI LARVA, GABBER FLY, HOUSE MANTIS, METAL SWARM, TOM SWARM.

## Drag the pattern into your DAW

Under Sync are two keys, **WAV** and **MIDI**. Grab one and drop it on a track (or the desktop): WAV is the chosen
pattern as you hear it - your sounds, knobs, mutes and the tempo - exactly one pattern long and seamless when it
loops (the tails at its end ring on into its start); MIDI is its notes, with the pads' note map. Each drag is a new
file in your Music folder, under DRUMFRUIT INSECT/Drags.

## Phone remote

**PHONE** (the small key above Erase): switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets
PLAY, the pattern, the four repeats of the touch strip (held), Roller / Looper, Swing and Random, a mute for every
instrument, the levels and the mix (filter, reverb, distortion, accent, master). No pads to play on the phone: the
Wi-Fi is not tight enough for that. Nothing to install; *New link* makes old codes stop working.
**EDIT** on the phone makes it your own page: hide controls, add any other control of the plugin, move and rename them, pick knob / fader / list and make your own tabs (saved on this computer; **DEFAULT** brings the original back).

## Building

```
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests   # the engine's tests
build-tests/render_demo demo.wav                                                         # the demo
```

## License

MPL-2.0. JUCE under its own license (AGPLv3 / commercial).
