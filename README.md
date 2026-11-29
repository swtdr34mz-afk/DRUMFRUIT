# DRUMFRUIT INSECT

A 10-voice analog-style drum machine in the manner of the Arturia **DrumBrute Impact**, as a **VST3** for Windows, the
Mac and Linux, an **AU** for the Mac, an **LV2** for Linux and a **standalone app**. By **swtdr34mz**.

Unofficial: not made, endorsed or supported by Arturia. Its own sounds and patterns.

![DRUMFRUIT INSECT](docs/panel.png)

> Work in progress: the panel's preview (the look of the Impact's 1984 edition) is waiting for approval.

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

The Impact's own drum map: Kick 36, Snare 1 37, Snare 2 38, Tom Hi 39, Tom Low 40, Cymbal 41, Cowbell 42, Closed Hat 43,
Open Hat 44, FM Drum 45. The same instrument with Color: 12 higher (48 ... 57; the cowbell has none). Velocity 100 and
up plays the accent.

## The sequencer

64 patterns (banks A ... D), up to 64 steps, each step with accent, Color, repeats (1 ... 4) and a timing shift.
Polyrhythm (each track its own length), swing 50 ... 75 % (the pattern's, or a track's own), randomness, time
division 1/8, 1/8T, 1/16, 1/16T, 1/32. It runs on the DAW's transport (bars and loops in sync); with the DAW stopped,
and in the standalone app, on its own clock (PLAY on the panel). Bank A has 16 factory patterns.

## The panel

Pads play (Color held: the Color sound; ACCNT mode: accented). TYPE switches the tom and cymbal/cowbell pads (and
which level the Cym/Cow knob sets). The step buttons, by mode: STEP the selected instrument's events (Color held:
Color events), ACCNT its accents, PTRN the pattern, BANK the bank; << >> page through longer patterns. Right-click a
knob: the DAW's own menu for it (MIDI learn, automation). Shift + drag: fine. Double-click: back to its default.

## Building

```
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests   # the engine's tests
build-tests/render_demo demo.wav                                                         # the demo
```

## License

MPL-2.0. JUCE under its own license (AGPLv3 / commercial).
