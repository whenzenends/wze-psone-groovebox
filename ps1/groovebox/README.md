# WZE Groovebox 1.2.2

The PS1 program: a four-track groovebox played from a MIDI keyboard. Every sound is made live by the
PS1's sound chip (SPU) and its hardware reverb. It runs from the console's RAM; there is no disc.

Since 1.1 it is not on the memory card itself. The card holds the small **WZE loader**
(`ps1/wze-loader`), which plays the WhenZenEnds intro while it reads the Groovebox from the Zero's
flash at about 39 KB/s. Ready-made: `downloads/WZE-Groovebox-1.2.2-BIOS-4.5-slot1.uf2` (BIOS 4.5 PAL
only; other consoles: `pico/card-image/README.md`).

The sounds, drums and sequencer started as a port of **WZE-50 Studio**, my earlier synth for the same
keyboard on a Pico 2 (the code comments call it "the Studio").

## What it needs
- **WZE Link 0.4 or newer** on the Zero (`pico/wze-link`): it serves the program to the loader and
  passes MIDI in. With 0.5 the Groovebox also sends what you're changing to the WZE-50's screen.
- A game controller in **port 2** (port 1 is taken by WZE Link). The pad alone can do everything
  except play notes.
- PAL or NTSC is picked from the console's BIOS. Only PAL has been tested.

## The four tracks
| Track | Sound | Notes at once |
|---|---|---|
| DRUM | 8 drums, 12 kits, rendered into sound memory (22 kHz) | 8 |
| BASS | the synth, mono + glide by default | 2 (1 with detune / FM) |
| CHORDS | one key plays a whole chord: IN KEY (follows the scale), MAJOR, MINOR, SEVENTH, MAJ 7, MIN 7, SUS 2, SUS 4, DIM, POWER | 2 chords (1 with detune / FM) |
| LEAD | the synth | 4 (2 with detune / FM) |

Each track has a fixed colour on every screen. The keys play the selected track; the screens follow it.

## Screens (HOME tiles)
- **TRACKS**: one row per track (sound, steps, volume, mute, reverb, looper notes). Values: TRACK,
  VOLUME, MUTE, REVERB.
- **SOUNDS**: 14 presets (incl. SUB, SQR, DUO BASS, WAVES PAD), 3 engines (WAVES, 8-BIT, FM), ADSR,
  tone, mono/glide, hold, octave, 13 user slots; page TRACK: chord type (drawn on a keyboard),
  reverb, mute, notes at once. RESO and CRUNCH show "n/a": the PS1 has no filter. On the DRUM track:
  kit, engine, level, and per drum tune, decay, tone, volume.
- **FX**: a cloud of grains on the notes you play, into the PS1's reverb (modes MOSAIC, HAZE, TUNNEL,
  STRUM, BLOCKS); FREEZE holds the reverb tail; the PS1's 9 reverb types (ROOM … DELAY) or OFF.
- **STEPS**: per synth track 32 steps x 3 notes with lengths, live record or step entry, 10 step
  orders, transpose; root / scale / drift shared. On the DRUM track: 8 x 32 steps, hit / accent,
  chance, random, its own step order.
- **LOOPER**: 1/2/4/8 bars at the BPM. With REC on, everything you play is kept with its timing and
  its track, so takes layer: record the bass, switch track, record chords over it, add drums.
- **SETTINGS**: volumes, click; MIDI channel (ANY, 1–16, or `1-4 TRKS` = channels 1–4 play DRUM,
  BASS, CHORDS, LEAD), key 1, SHIFT and LEARN; hold and octave.

Not yet: saving. Songs, settings and user sounds are lost at power-off.

## Controls
**Pad (port 2), the same on every screen:**

| Button | Does |
|---|---|
| SELECT | play / stop everything |
| SQUARE | record where you are: STEPS into the steps, DRUM steps into the drums, LOOPER into the looper (selected track). One at a time; other screens only show a hint |
| CIRCLE | tap = undo (STEPS: clear the step), hold = clear (the track's steps, or its looper take) |
| X | do: open, test note, FX burst, listen to a step, drum hit; hold for more (FX dice, DRUM random roll) |
| TRIANGLE | HOME |
| L1 / R1 | page (LEFT / RIGHT past the last value also turns the page) |
| L2 / R2 | track |
| LEFT/RIGHT, UP/DOWN | pick a value, change it. DRUM steps page: LEFT/RIGHT step, UP/DOWN drum |
| START + … | LEFT/RIGHT master volume · X all notes off · SELECT stop · CIRCLE clear the whole loop · hold alone = key map |

**Keyboard:** every key plays and records the selected track at its real pitch. On the DRUM track the
white keys are the drums (on the drum steps page the keys are the steps). **SHIFT + key = shortcuts**,
laid out for 32 keys from key 1: the WZE-50 sends them on channel 16; any other keyboard needs a SHIFT
key or pedal set in SETTINGS > MIDI > LEARN. Hold SHIFT alone for the key map. Main ones: keys 29 / 31
SEQ / DRUM play; SOUNDS 1 / 32 octave, white keys presets, black keys user slots (tap load, hold save);
FX white keys = reverb space, black 1–6 cloud mode, 7 burst, 32 freeze; STEPS 1 play, hold 2 clear,
3 rec; LOOPER 1 play, 2 undo, 3 rec; DRUM 12 random, 13 kit.

**WZE-50 encoder** (channel 16 CCs, sketch 1.2.1): turn = UP/DOWN, SHIFT + click = switch to
LEFT/RIGHT, click = X, hold = HOME, SHIFT + turn = track.

## Build
Needs [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) (tested with its `mipsel-linux-gnu`
toolchain build), CMake and Ninja. The size limit is the loader's buffer (896 KB); 1.2.2 is 110 KB.

    export PSN00BSDK_LIBS=/opt/psn00bsdk/lib/libpsn00b PSN00BSDK_TARGET=mipsel-linux-gnu PATH=/opt/psn00bsdk/bin:$PATH
    sh build.sh            # -> build/groovebox.exe
    sh build.sh TRKTEST    # scripted input for emulator tests (also AUTOTEST, ENCTEST; src/*.inc)

Then put it on a card with the loader: `ps1/wze-loader/README.md`. Drum renderer test on a computer:
`gcc -O2 -Isrc tools/drumtest.c src/snd/drumgen.c -lm`. No 64-bit division anywhere (it hangs on the
PS1 with this toolchain).

Licence: GPL v3 (`LICENSE` at the top of the repo).
