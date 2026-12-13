# WZE Groovebox 1.0

The WZE-50 Studio's sound brain on the PSone. The keyboard (WZE-50 MIDI, through WZE Link on the
RP2040-Zero) plays; the PS1 sound chip makes the sound.

Flash file: `downloads/WZE-Groovebox-1.0-card-image-BIOS-4.5-slot1.uf2`
(the keyboard sketch in `keyboard/wze-50-midi` sends the SHIFT shortcuts)

## What's in it
- **SOUNDS**: the Studio's 10 presets, 3 engines (WAVES, 8-BIT, FM), ADSR, tone, mono/glide, hold,
  octave, 13 user slots (RAM only for now). RESO and CRUNCH show "n/a" (no filter on the PS1).
- **FX** (pages CLOUD, GRAINS, SPACE): a grain cloud of the current sound on the notes you play,
  into the PS1's own reverb, like the WZE Lab Reverb Station / a Hologram Microcosm. Modes MOSAIC,
  HAZE, TUNNEL, STRUM, BLOCKS (starts OFF). Grains while keys are held and for a moment after.
  FREEZE holds the reverb tail. Hologram view: reverb rings + a dot per grain.
- **SEQ** (pages STEPS, PLAY, SCALE, LOOP): 32 steps x 3 notes with lengths, live record or step entry,
  10 step orders, transpose, root/scale/drift. **LOOP**: a looper of 1/2/4/8 bars at the BPM; with REC on,
  everything played is kept as played (1/32 of a step) and overdubbed each pass; CIRCLE undoes the last pass.
- **DRUM** (pages STEPS, PLAY, MODE, KIT, TYPE). STEPS: one drum in big steps; LEFT/RIGHT step,
  UP/DOWN drum, X hit/accent/off, keys 1-32 = steps. Elsewhere the white keys play the drums. the Studio's 8 drums and 12 kits, rendered into
  sound RAM (22 kHz) in the background; 8 x 32 steps, hit/accent, chance, random, own step order.
- **SETTINGS** (VOLUME, MIDI, SYSTEM): volumes, click; MIDI channel, key 1, SHIFT and LEARN (press X,
  then your lowest key, then the key or pedal to use as SHIFT); hold and octave.

Not yet: saving to the memory card (stage 5).

## Controls
Pad (port 2; port 1 is WZE Link):
- HOME: D-pad picks a section, X opens it.
- Everywhere: LEFT/RIGHT pick a value, UP/DOWN change it, L1/R1 page, TRIANGLE = HOME,
  SELECT = play/pause (DRUM track in DRUM, SEQ track elsewhere).
- START = SHIFT: + LEFT/RIGHT volume, + X all notes off, + SELECT stop both, hold alone = key map.
- SOUNDS: X test note. FX: X burst, SQUARE freeze, CIRCLE dice.
- SEQ/DRUM: SQUARE = record; X = the step under the cursor (DRUM hit/accent/off, SEQ listen);
  CIRCLE tap = DRUM random / SEQ clear step / LOOP undo; CIRCLE hold = clear the track.
- LOOP: SELECT play/stop, SQUARE rec. SETTINGS > MIDI: X = learn.

Keyboard: plain keys play (in DRUM the white keys are the drums). SHIFT + key = the Studio's
shortcuts on MIDI channel 16 (hold SHIFT alone for the key map): keys 29/31 SEQ/DRUM play
everywhere; SOUNDS 1/32 octave, white presets, black user slots; FX white = space (reverb type),
black 1-6 = cloud mode, 7 = burst, 32 = freeze; SEQ 1 play, hold 2 clear, 3 rec, 5/7/8/10 pages;
DRUM 1 play, hold 2 clear, 3 rec, 5 play, 7 mode, 8 type, 10 keys = steps, 12 random, 13 kit.

## Fixes in this version
- A note could keep ringing: two key-offs written to the sound chip in the same moment overwrite
  each other. Key-on and key-off now go out once per millisecond from the clock interrupt.

## Build
    export PSN00BSDK_LIBS=/opt/psn00bsdk/lib/libpsn00b PSN00BSDK_TARGET=mipsel-linux-gnu PATH=/opt/psn00bsdk/bin:$PATH
    sh build.sh            # or: sh build.sh AUTOTEST   (script in src/autotest.inc)
Drum renderer test on the desktop: `gcc -O2 -Isrc tools/drumtest.c src/snd/drumgen.c -lm`.
No 64-bit division anywhere (it hangs on the PS1 with this toolchain).
