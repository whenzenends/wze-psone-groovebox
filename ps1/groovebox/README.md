# WZE Groovebox 1.0

The PS1 program: a groovebox played from a MIDI keyboard. Every sound is made live by the PS1's sound
chip (SPU) and its hardware reverb. It is loaded into the console's RAM from the memory card and runs
from there; there is no disc.

The sounds, drums and sequencer are ported from **WZE-50 Studio**, my earlier synth for the same
keyboard on a Pico 2 (the code comments call it "the Studio").

Ready-made card image: `downloads/WZE-Groovebox-1.0-card-image-BIOS-4.5-slot1.uf2` (BIOS 4.5 PAL only;
see `pico/card-image/README.md` for other consoles).

## What it needs
- MIDI comes in through **WZE Link** (`pico/wze-link`), which answers on controller port 1. With the
  original PicoMemcard firmware the program still starts, but there's no MIDI.
- A game controller in **port 2** (port 1 is taken by WZE Link).
- PAL or NTSC is picked from the console's BIOS. Only PAL has been tested.

## What's in it
- **SOUNDS**: 10 presets, 3 engines (WAVES, 8-BIT, FM), ADSR, tone, mono/glide, hold, octave,
  13 user slots (kept in RAM only for now). RESO and CRUNCH show "n/a": the PS1 has no filter.
- **FX** (pages CLOUD, GRAINS, SPACE): a cloud of grains of the current sound on the notes you play,
  sent into the PS1's own reverb. Modes MOSAIC, HAZE, TUNNEL, STRUM, BLOCKS (starts OFF). Grains play
  while keys are held and for a moment after. FREEZE holds the reverb tail. The screen shows the
  reverb as rings, with a dot per grain.
- **SEQ** (pages STEPS, PLAY, SCALE, LOOP): 32 steps x 3 notes with lengths, live record or step entry,
  10 step orders, transpose, root/scale/drift. **LOOP**: a looper of 1/2/4/8 bars at the BPM; with REC on,
  everything you play is kept with its timing (to 1/32 of a step) and overdubbed each pass; CIRCLE
  undoes the last pass.
- **DRUM** (pages STEPS, PLAY, MODE, KIT, TYPE): 8 drums and 12 kits, rendered into sound memory
  (22 kHz) in the background; 8 x 32 steps, hit/accent, chance, random, own step order. STEPS shows
  one drum in big steps: LEFT/RIGHT step, UP/DOWN drum, X hit/accent/off, keys 1-32 = steps.
  Elsewhere the white keys play the drums.
- **SETTINGS** (VOLUME, MIDI, SYSTEM): volumes, click; MIDI channel (default: any), key 1 (default F3),
  SHIFT and LEARN (press X, then your lowest key, then the key or pedal to use as SHIFT); hold and octave.

Not yet: saving to the memory card. Settings and user sounds are lost at power-off.

## Controls
Pad (port 2):
- HOME: D-pad picks a section, X opens it.
- Everywhere: LEFT/RIGHT pick a value, UP/DOWN change it, L1/R1 page, TRIANGLE = HOME,
  SELECT = play/pause (DRUM track in DRUM, SEQ track elsewhere).
- START = SHIFT: + LEFT/RIGHT volume, + X all notes off, + SELECT stop both, hold alone = key map.
- SOUNDS: X test note. FX: X burst, SQUARE freeze, CIRCLE dice.
- SEQ/DRUM: SQUARE = record; X = the step under the cursor (DRUM hit/accent/off, SEQ listen);
  CIRCLE tap = DRUM random / SEQ clear step / LOOP undo; CIRCLE hold = clear the track.
- LOOP: SELECT play/stop, SQUARE rec. SETTINGS > MIDI: X = learn.

Keyboard: plain keys play (in DRUM the white keys are the drums); notes outside the 32 keys still
play the synth. **SHIFT + key = shortcuts**, laid out for 32 keys (key 1 = the key set as key 1):
- My WZE-50 keyboard sends SHIFT + key on MIDI channel 16 and SHIFT itself as CC 1 on channel 16.
  This always works: notes on channel 16 are read as shortcuts unless you set the MIDI channel to 16.
- With any other keyboard, set a SHIFT key or pedal in SETTINGS > MIDI > LEARN; SHIFT + key then works
  the same way.

Hold SHIFT alone to see the key map on screen. Shortcuts: keys 29/31 = SEQ/DRUM play everywhere;
SOUNDS 1/32 octave, white keys presets, black keys user slots; FX white keys = space (reverb type),
black 1-6 = cloud mode, 7 = burst, 32 = freeze; SEQ 1 play, hold 2 clear, 3 rec, 5/7/8/10 pages;
DRUM 1 play, hold 2 clear, 3 rec, 5 play, 7 mode, 8 type, 10 keys = steps, 12 random, 13 kit.

## Build
Needs [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) (tested with its `mipsel-linux-gnu` toolchain build), CMake and Ninja.
The program must stay under 112 KB to fit on the card (1.0 is 96 KB).

    export PSN00BSDK_LIBS=/opt/psn00bsdk/lib/libpsn00b PSN00BSDK_TARGET=mipsel-linux-gnu PATH=/opt/psn00bsdk/bin:$PATH
    sh build.sh            # -> build/groovebox.exe
    sh build.sh AUTOTEST   # scripted MIDI and pad input for emulator tests (src/autotest.inc)
Drum renderer test on the desktop: `gcc -O2 -Isrc tools/drumtest.c src/snd/drumgen.c -lm`.
No 64-bit division anywhere (it hangs on the PS1 with this toolchain).

Licence: GPL v3 (see `LICENSE` at the top of the repo).
