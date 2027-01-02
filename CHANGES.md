# DRUMFRUIT INSECT – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml): it
raises the version, renames "## Unreleased" to it, builds the downloads into the release, and the website and the
Discord post follow.

## Unreleased

## 3.1
- **STEMS**: one click and every drum is a WAV of its own, plus the whole mix, all the same length from the first beat on. They land in Documents/swtdr34mz/DRUMFRUIT INSECT/Stems <!-- no-announce -->

## 3.0
- SWING, RANDOM and RATE show their value now: a white line on the knob and a scale round it, like the other knobs. Before, you could not see where they stood. With CURRENT TRACK lit the knob shows that drum's own value

## 2.9
- Fixed: kick, snares, toms and FM drum could click when they are hit again while they still sound, louder or softer from hit to hit. The old hit now fades out under the new one, the attack stays the same. Your own files on SAMPLE too. <!-- no-announce -->
- SAMPLE: the closed hat chokes the open one in the same time at every sample rate. <!-- no-announce -->

## 2.8
- In D4WN: every clip in BEAT can get a pattern of its own now. The factory patterns counted as used, so there was hardly one left, and the last one could be written over. Those you changed, play or have in the song stay as they are <!-- no-announce -->

## 2.7
- UNDO and REDO in the top bar, for steps, song and kit (Ctrl/Cmd + Z, with Shift to go forward). <!-- no-announce -->
- DAWLESS | DAW in the top bar: who plays the pattern, this machine or your DAW's notes. <!-- no-announce -->
- In D4WN, BEAT shows the pattern and plays your song: the machine adds its accents, Color, repeats, locks, shift and swing. <!-- no-announce -->
- Fix: a note that came while the panel was writing a pattern is played, not lost. <!-- no-announce -->

## 2.6
- Fix: in SEQ, tempo and swing answer the right click with the DAW's menu (MIDI learn, automation), and every knob writes one clean automation move. <!-- no-announce -->
- The window opens a little smaller the first time, so it fits into small screens and FL Studio's frame. <!-- no-announce -->

## 2.5
- Fix: with a DAW's clock every step now plays exactly once - at some buffer sizes and tempos steps came twice or not at all, also when the DAW loops. <!-- no-announce -->
- Fix: SONG goes on while the DAW loops a bar - it got stuck on one pattern. <!-- no-announce -->
- Fix: editing a pattern while it plays no longer swallows a step or restarts the song. <!-- no-announce -->

## 2.4
- SEQ: the step you set shows in the STEP panel at the bottom right (drag a field up/down); right click still holds it for locks. <!-- no-announce -->
- A step switched off keeps its locks; switch it on again and they are back (CLEAR still wipes).
- SEQ: the tempo next to SWING (drag it, double click for 120); bigger type.

## 2.3
- SEQ: click a step and swipe sideways to paint the row - on, or off when the first step was set. A whole row is cleared in one move. <!-- no-announce -->

## 2.2
- The save window closes after SAVE: it no longer stays on screen

## 2.1
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 2.0
- Version numbers are now the same scheme across all plugins. <!-- no-announce -->
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.9.2
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.9.1
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.9.0
- New: SAMPLE, as in T000R!. The SAMPLE key in the SEQ view loads a sound file of yours (WAV, AIFF, FLAC, MP3, OGG) for the selected drum; it plays instead of the circuit. Its TUNE and DECAY knobs, level, accent, Color steps, distortion, VIBE and the own outputs work as before. Saved with the project and in your kits; a click on the key brings the analog circuit back.

## 1.8.7
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->

## 1.8.6
- The STUDIO button is now SEQ (the step sequencer view); the plugin opens again in the view it was left in

## 1.8.5
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 1.8.4
- SWTD Link: in the D4WN DAW the step rack names its lanes after the ten instruments and locks their own knobs per lane; it plays them with the sequencer on Pads only <!-- no-announce -->

## 1.8.3
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.8.2
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.8.1
- DARK key in the top bar: the case in graphite instead of its off-white paint - easier on the eyes in a dim studio. Kept with the project, and new instances start with the last choice

## 1.8.0
- New STUDIO view (the STUDIO key in the top bar), the same as in HERZRASEN: all ten tracks as rows of steps with accents, Color, repeats and micro timing, mute, solo and a meter per track, the length dragged at a track's end, the bank's patterns as tiles, the swing, and the ten pads below
- Parameter locks: right-click a step to hold it, then every knob of its voice in the strip - pitch, decay, tone, level, the reverb send - sets that step's own value, played by that hit only
- A lock lane under the grid draws one knob over the steps like automation; paint it with the mouse, right button to erase
- The held step's accent, Color, repeats and micro timing as fields; COPY / PASTE / CLEAR for the pattern
- Locks are saved with the project and go along when the pattern is dragged out as WAV

## 1.7.12
- Your own files (presets, settings) now live together in one main folder, Documents/swtdr34mz/<plugin>, instead of a folder per plugin directly in Documents. An existing folder moves in by itself on the first start. <!-- no-announce -->

## 1.7.11
- New: the manual is now inside the plugin. "?" → Manual opens it right on the panel, no internet needed (Esc or X closes it). The online manual with pictures is still one click away. <!-- no-announce -->

## 1.7.10
- Mac: the standalone app no longer crashes when you press "Bluetooth MIDI" in the Audio/MIDI settings - macOS now asks once for Bluetooth access and Bluetooth MIDI devices work <!-- no-announce -->

## 1.7.9
- Multi-out fixed: every drum's own output now carries its sound (Bitwig & co. showed silent outputs), the drum stays in the main mix too; OUTS: SPLIT takes it out of the mix
- Multi-out: no more noise bursts in hosts that share memory between outputs (Bitwig on Linux)

## 1.7.8
<!-- no-announce -->
- Mac installer: the VST3 now goes into /Library/Audio/Plug-Ins/VST3/SWTDR34MZ (same as P0RT4L); an older copy right in VST3 is removed, so the DAW does not list it twice.

## 1.7.7
- Fix: turning up the output DISTORTION no longer clicks: its drive glides over 15 ms, and the soft clipper computes in double precision (at a high drive it could crackle).
- Fix: in FREE mode the sequencer runs at the tempo the panel shows, not the DAW's (Logic and other hosts). (Thanks plugh!)
- Tests: a click test for the output distortion and the master. <!-- no-announce -->

## 1.7.6
- Type a value: Cmd-click (Ctrl-click on Windows/Linux) a knob or fader, type the number (units as shown: k, Hz, ms, s ...) or a switch's setting, Enter. Esc or a click elsewhere closes the box.

## 1.7.5
- Fix: in Mute and Solo mode the Tom and Cym/Cow pads now show the drum their TYPE picks. With Tom Low or Cowbell chosen, the pad stayed lit when the other drum was muted, so it looked like you could not mute it.

## 1.7.4
- Better: the instrument knobs (Kick to FM Drum) have a much clearer value line - wider, brighter and with a dark edge, readable at a glance. (Thanks plugh for the idea!)

## 1.7.3
- Fix: Phone remote times out on some Windows PCs. The QR code could carry the address of Windows' Mobile Hotspot instead of your Wi-Fi. The plugin now picks the Wi-Fi first, and a new Network button in the PHONE panel switches to the next address if your PC has several. (Thanks Mywpmusic for the report!)
- Fix: Fast swipes on the phone remote no longer make a knob jump back and forth on a busy Wi-Fi.

## 1.7.2
- Fix: no more volume jump in Logic's multi-output mode. With OUTS: MIX the drums' own outputs now stay silent instead of carrying a copy, which Logic added on top of the main mix. For separate drums, expand the channel and set OUTS to SPLIT. (Thanks plugh for spotting it!)

## 1.7.1
- Fix: no more silence when a DAW switches the drums' own outputs on by itself (mono, stereo and partly expanded multi-output modes). Every drum now stays in the main mix too; the new OUTS key in the kit bar switches to SPLIT, where a drum on its own output leaves the main mix. (Thanks plugh for the detailed report!)

## 1.7.0
- New: MIDI notes now follow the General MIDI drum map, like T000R!: pad controllers and drum racks play the right drums right away (Kick 36, Snare 38, Clap 39, Closed Hat 42, Open Hat 46, Crash 49 ...). Color sits from note 60 up. The MIDI key in the kit bar switches back to the old map; older projects keep it. (Thanks AA-7-7 for the idea!)
- New: individual outputs. Every drum has its own stereo output; switch it on in your DAW and the drum goes there dry instead of into the main mix. (Thanks mzmzmzqqqq for the idea!)
- Fix: with Polyrhythm on, the running light now follows the shown track's own length, so its last step lights up too. (Thanks mzmzmzqqqq for the report!)

## 1.6.1
- Fix: the window opens at the size you left it at again. The screen check from the last update shrank it too eagerly; now it only steps in when the window really would not fit on your screen. (Thanks Mywpmusic for the report!)

## 1.6.0
Kits: a new bar over the panel holds the sound of all ten drums - their knobs, Color, accent, the distortion and VIBE with its filter, reverb and sends. Switch kits while the beat plays: tempo, patterns, song and master level stay
12 factory kits: INSECT CLASSIC, DUSTY BOOM BAP, TECHNO BEETLE, ACID ANT, INDUSTRIAL MOTH, TRAP CRICKET, DUB WASP, LOFI LARVA, GABBER FLY, HOUSE MANTIS, METAL SWARM, TOM SWARM - levelled so that switching does not jump in volume
SAVE keeps your own kits as files in Documents/DRUMFRUIT INSECT/Kits - share them, drop new ones in. A * after the name shows the kit was changed
The kits are the plugin's programs in the DAW; the project remembers its kit

## 1.5.1
- Fix: the window no longer opens larger than your screen. A fresh install (or a size kept from a bigger screen) now opens at most about 86 % of the screen wide and 78 % high, so the title bar and the resize corner stay in reach - e.g. in Cubase. (Thanks jptoojptoo for the report!)

## 1.5.0
New look: the panel rearranged and redrawn as DRUMFRUIT INSECT's own. The sounds are on top (each instrument's knobs, then its pad), the sequencer in the middle, the display with the transport, the edit keys and the output circuit at the foot - the transport and the distortion closer to hand. Nothing works differently, every control is still there
New channel knobs: a knurled graphite skirt with a matte turned-aluminium cap and an engraved orange line
Light pads with a honeycomb moulded into the rubber, their names printed into them; dark step keys that make the lit steps stand out
The strip under the pads and the distortion's disc in graphite like the VIBE plate; the Color names in orange
The heads printed between fine rules instead of grey bars, a beetle beside the name in the display

## 1.4.2
- Larger print on the panel, the small blue second functions most of all: easier to read, also on a 1080p screen.

## 1.4.1
<!-- no-announce -->
- Fix: the phone remote connects at once - a phone browser's spare connections no longer hold it up, so no more scanning the QR code twice. The PHONE panel now says that Windows and the phone each ask once about network access.

## 1.4.0
New: TOOLTIPS. Hold the mouse over any knob, fader or button: its name and one line on what it does (the same words as in the new manual). New: the ? button: it opens the manual, and switches the tooltips off and on again (for all swtdr34mz plugins at once).

## 1.3.0
The engine is more analog now (the knobs and your patterns stay as they are):
- Each machine's parts are a little different, as on real hardware: every instrument has its own small tolerances in tune, level and length
- No two hits are exactly the same: each hit varies a touch in pitch, length and loudness
- The circuits drift: the tune wanders very slowly by itself, as an analog circuit warming up does
- Each instrument goes through a transistor VCA stage: a touch of the second harmonic, softer peaks on hard hits
- The summing bus: its top end rolls off gently, and a faint hiss comes with the playing (silence stays silence)

## 1.2.0
New: drag the pattern into your DAW. Under Sync are two keys, WAV and MIDI: grab one and drop it on a track. WAV is the pattern as you hear it (your sounds, knobs, mutes and tempo), exactly one pattern long and seamless when looped; MIDI is its notes (the same note map as the pads, accents at full velocity)
The dragged files are kept in your Music folder under DRUMFRUIT INSECT/Drags
The DAW shows the right version number again (it was stuck at 1.0.2)

## 1.1.1
- Resizing the window is smooth now: while the window moves, the panel's pictures are only stretched, and they are made sharp again the moment it rests - using all of the computer's cores (before, every frame of a resize redrew the whole panel pixel by pixel and the window stuttered)
- Closing FL Studio (or any host) with DRUMFRUIT INSECT loaded no longer hangs: the fonts are let go when the last window closes, not when the host unloads the plugin

## 1.1.0
New: PHONE REMOTE. Click PHONE above Erase, switch it on and scan the QR code with your phone (same Wi-Fi). The phone gets PLAY, the pattern, the four repeats of the touch strip (held), Roller / Looper, Swing, Random, a mute for every instrument, the levels and the mix - nothing to install. Windows may ask once about network access: allow it for private networks.
New: your own phone page: tap EDIT on the phone to choose what is on it - hide controls, add any other control of the plugin, move and rename them, pick knob, fader or list and make your own tabs. Saved on this computer; DEFAULT brings the original page back.

## 1.0.4
<!-- no-announce -->
New: a Mac installer (.pkg). Double-click it and the VST3, the AU and the standalone app go into the right folders - no copying and no Terminal (xattr) step any more. The first time, macOS asks once: System Settings -> Privacy & Security -> Open Anyway. Under Customize you can leave parts out.
Based on the installer Adrian Dantas (github.com/adriandantas) built for HYDRATE - thank you!

## 1.0.3
- Larger print on the whole panel, easier to read (users found it too small)
- The window opens as large as fits the screen the first time; after that it keeps the size you left it at

## 1.0.2
- Fixed: Play, Stop, Rec and Sync work again (the display lay over them and took the clicks)
- SYNC now has three settings: SYNC (the sequencer follows your DAW), FREE (its own clock, Play/Stop), PADS (no sequencer at all - the pads and MIDI notes just play the drums)
- The pads send MIDI notes out, so you can record what you play on them straight into a DAW track (drum map 36-45, Color 48-57, accent = velocity 127)
- The downloads carry the version in their name

## 1.0.1
- New knobs: a knurled collar under each cap, a soft-touch top, the pointer engraved and filled with paint
- Every knob shows its own years of use: grips polished by fingers, pointer paint rubbed thin, grime in the grooves, a nick or two, fine scratches from turning, dust
- The window keeps its size: with the project, and a new instance opens as large as you left the last one

## 1.0.0
The first release. A 10-voice analog-style drum machine after the Arturia DrumBrute Impact:
- Kick, Snare 1, Snare 2, Tom Hi/Low, Cymbal, Cowbell, Closed and Open Hat, FM Drum - each with its own Color sound (Drive, Body, Clap, Decay, Cym Tone, CH Decay, Harmonics, Pitch Env) and accents
- The output circuit: Distortion and Master Volume
- The 64-step sequencer with every button of the Impact: 64 patterns, Step/Accent/Color events, step repeat and shift, polyrhythm, swing and random (global or per track), roller and looper, song mode, Erase/Copy/Save/Revert, Mute/Solo, Tap Tempo, recording (quantized or not); in sync with your DAW or on its own clock
- VIBE mode: a reverb with a send for each pad and a master filter (LP/BP/HP with resonance, CC 74) - ORIGINAL keeps the Impact as it is
- The Impact's MIDI drum map (36-45, Color 48-57), right-click any knob for MIDI learn
- VST3 for Windows, VST3/AU/Standalone for the Mac, VST3/LV2/Standalone for Linux

## 0.2.0 (not released)
- Every button works as on the Impact: Erase, Copy, Save, Revert, Last Step, << >> (follow, Extend), Mute and
  Solo groups, Tap Tempo, Rec (also unquantized, also rolls), Sync, Current Track (a track's own swing and random),
  the Shift functions (time division, roller/looper, at end, polyrhythm), step repeat and step shift.
- The touch strip: roller and looper.
- Song mode: a chain of patterns.

## 0.1.0 (not released)
- The engine: ten analog-style instruments with their Color variants, accent, the output distortion, the master.
- The sequencer: 64 patterns of up to 64 steps, polyrhythm, swing, randomness, step repeats, the DAW's clock.
- The panel: the Impact's layout in the look of the 1984 edition, rendered (knobs, rubber buttons, backlit pads,
  the display), playable: knobs, pads, Color, Accnt, Type, the step buttons, play/stop, distortion, metronome.
- A metronome.
- ORIGINAL | VIBE: in VIBE a reverb (a send for each pad, decay, return) and a master filter (LP / BP / HP, cutoff,
  resonance; CC 74 around the knob). ORIGINAL stays the Impact, untouched.
