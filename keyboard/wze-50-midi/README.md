# WZE-50 MIDI keyboard 1.2.1

The MIDI keyboard I play WZE Groovebox with: the 32 keys of a Yamaha PSS-50 read by a Raspberry Pi
Pico 2, plus a rotary encoder and a small OLED screen. **This sketch is specific to my build** (the
PSS-50 key matrix and my pins). It's here as a reference; **you don't need it**: any class-compliant
USB MIDI keyboard works with WZE Groovebox (set a SHIFT key under SETTINGS > MIDI > LEARN for the
shortcuts).

## What it sends (USB MIDI, and serial MIDI on GP0 at 31250 baud, 3.3 V logic)
| | |
|---|---|
| keys | notes on channel 1 (key 1 = F3), velocity 100 |
| SHIFT + key | notes on channel 16 (note = key 0–31): the Groovebox's shortcuts |
| SHIFT | CC 1 on channel 16 (127 / 0); hold it alone for the key map |
| encoder turn | CC 2 (UP/DOWN mode) or CC 3 (LEFT/RIGHT mode): 65 = up / right, 63 = down / left |
| click | X: CC 7 127 then 0 |
| hold click 0.5 s | CC 5 127 = HOME |
| SHIFT + turn | CC 6 = change track |
| SHIFT + click | switch UP/DOWN ↔ LEFT/RIGHT, sent as CC 4 (0 / 127) |

All encoder messages are on channel 16. In LEFT/RIGHT mode, turning past the last value turns the page.

## The screen
WZE Groovebox (with WZE Link 0.5 or newer) sends a short text after each change and once a second, as
USB MIDI SysEx `F0 7D 57 where|what|value|flags F7`. The OLED shows where you are (for example
`LEAD SND>ENV`), the selected item, its value in large type, and play / record / SHIFT / mode marks.
With no Groovebox for 3 seconds it shows the WhenZenEnds logo (`logo.h`, taken from the Groovebox's
intro). Preview: `oled-preview.png`.

## My wiring
Key-matrix returns GP2–GP7 (pulled up), groups GP8–GP13, SHIFT GP22. Encoder A GP14, B GP19, click
GP15. OLED SSD1306 0.96" (128 x 64, I2C) on SDA GP20, SCL GP21.

## Build
Arduino IDE with the [Arduino-Pico](https://github.com/earlephilhower/arduino-pico) core:
- Board: **Raspberry Pi Pico 2**; Tools → USB Stack: **Adafruit TinyUSB** (needed for USB MIDI)
- Library Manager: **U8g2** (the screen)
- Keep `WZE-50-MIDI.ino` and `logo.h` in the same folder and upload.

If the encoder turns the wrong way set `ENC_DIR = -1`; if one click moves two steps set `ENC_STEPS = 2`.
Sketch 1.1 still works with Groovebox 1.2.1, with click and SHIFT + click swapped.

"WZE-50 Studio" in the sketch refers to my earlier synth sketch for the same keyboard (same wiring).

Licence: GPL v3, like the rest of this repo.
