# WZE-50 MIDI keyboard

My MIDI keyboard: the 32 keys of a Yamaha PSS-50 read by a Raspberry Pi Pico 2. One file:
`WZE-50-MIDI.ino`. It sends USB MIDI (and serial MIDI on GP0, 31250 baud).

- Arduino IDE: board **Raspberry Pi Pico 2**, Tools → USB Stack → **Adafruit TinyUSB**.
- Keys play on MIDI channel 1 (key 1 = F3), velocity 100.
- **SHIFT + key** is sent on channel 16 (note = key number 0–31): WZE Groovebox reads these as its
  shortcuts. SHIFT press/release is CC 1 on channel 16 (hold SHIFT alone for the key map).
- Key matrix: returns GP2–GP7, groups GP8–GP13, SHIFT on GP22.

Any other MIDI keyboard works too: set it up in WZE Groovebox under SETTINGS → MIDI (LEARN).
