# WZE-50 MIDI keyboard

The MIDI keyboard I play WZE Groovebox with: the 32 keys of a Yamaha PSS-50 read by a Raspberry Pi
Pico 2. **This sketch is specific to my build** (the PSS-50 key matrix and my pins). It's here as a
reference; **you don't need it**: any class-compliant USB MIDI keyboard can be set up in WZE Groovebox
under SETTINGS > MIDI > LEARN.

What it sends (USB MIDI, and serial MIDI on GP0 at 31250 baud, 3.3 V logic):
- Keys: notes on MIDI channel 1, key 1 = F3, velocity 100.
- **SHIFT + key**: a note on channel 16 (note number = key 0–31). WZE Groovebox reads these as shortcuts.
- SHIFT press/release: CC 1 on channel 16 (hold SHIFT alone for the key map).

Wiring in my keyboard: key-matrix returns on GP2–GP7 (pulled up), groups on GP8–GP13, SHIFT on GP22.

## Build
Arduino IDE with the [Arduino-Pico](https://github.com/earlephilhower/arduino-pico) core:
- Board: **Raspberry Pi Pico 2**
- Tools → USB Stack: **Adafruit TinyUSB** (needed for USB MIDI)
- Upload `WZE-50-MIDI.ino`.

Mentions of "WZE-50 Studio" in the sketch refer to my earlier synth sketch for the same keyboard, which
used the same wiring.

Licence: GPL v3, like the rest of this repo.
