# Credits and licences

WZE stands on the work of these people and projects. Thank you.

## Code used in WZE
| Project | Used for | Licence |
|---|---|---|
| [PicoMemcard](https://github.com/dangiu/PicoMemcard) by dangiu | WZE Link is a fork of v1.0.0, and the wiring follows its RP2040-Zero pin set | GPL v3 (`pico/wze-link/LICENSE`) |
| [FreePSXBoot](https://github.com/brad-lin/FreePSXBoot) by brad-lin and contributors | Starting the program from the memory card; the WZE stage 2 is a modified copy of its loader | MIT (`pico/card-image/LICENSE-FreePSXBoot-MIT.txt`) |
| [PCSX-Redux](https://github.com/grumpycoders/pcsx-redux) authors | Support code (`common/…`) that FreePSXBoot's stage 2 is built with | MIT |
| [PSn00bSDK](https://github.com/Lameguy64/PSn00bSDK) by Lameguy64 and contributors | The PS1 program is written with it; its libraries are linked into the program | Mozilla Public License 2.0 (source: the link) |
| [littlefs](https://github.com/littlefs-project/littlefs) | Card storage in WZE Link (included with PicoMemcard) | BSD 3-Clause (`pico/wze-link/littlefs/LICENSE.md`) |
| [FatFs](http://elm-chan.org/fsw/ff/) by ChaN | Included with PicoMemcard | FatFs licence (`pico/wze-link/ff14b/LICENSE.txt`) |
| [TinyUSB](https://github.com/hathach/tinyusb) by Ha Thach and contributors | USB MIDI host in WZE Link | MIT |
| [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) | WZE Link | BSD 3-Clause |

## Used to build the keyboard sketch (not included)
- [Arduino-Pico](https://github.com/earlephilhower/arduino-pico) core by Earle F. Philhower III
- [Adafruit TinyUSB Library](https://github.com/adafruit/Adafruit_TinyUSB_Arduino) (MIT)
- [U8g2](https://github.com/olikraus/u8g2) by olikraus, for the OLED screen (BSD 2-Clause)

## Ideas
- The 1.2 track screen, track colours and "the screen follows what you touch" were inspired by
  Teenage Engineering's OP-Z and its app, and by the community
  [OP-Z ESP Companion](https://github.com/Delorfindel/opz-esp-companion) display. No code or
  graphics from them are used.

## Reference and testing (not included)
- [psx-spx](https://psx-spx.consoledev.net/) by Martin Korth and contributors: PS1 hardware documentation,
  including the sound chip and its reverb registers.
- [Unirom](https://unirom.github.io/) by JonathanDotCel and contributors: used for the first boot tests.

## What is inside the downloads
- `WZE-Link-0.5.2-RP2040-Zero.uf2`: WZE Link (GPL v3) built with the Pico SDK, TinyUSB, littlefs and FatFs.
  Source: `pico/wze-link`.
- `WZE-Groovebox-1.2.1-BIOS-4.5-slot1.uf2`: the card storage with FreePSXBoot's exploit data and the
  WZE stage 2 (MIT, with PCSX-Redux code) starting the WZE loader 0.2 (GPL v3), plus the file area with
  WZE Groovebox 1.2.1 (GPL v3). Both PS1 programs are linked with PSn00bSDK (MPL 2.0).
  Source: `pico/card-image`, `ps1/wze-loader`, `ps1/groovebox`; PSn00bSDK source at its link above.
  It contains no Sony code.

## Licence texts
- `LICENSE`: GPL v3 (WZE code, WZE Link, PicoMemcard)
- `pico/card-image/LICENSE-FreePSXBoot-MIT.txt`: FreePSXBoot
- `licenses/`: PCSX-Redux (MIT), TinyUSB (MIT), Raspberry Pi Pico SDK (BSD 3-Clause), PSn00bSDK (MPL 2.0)
- `pico/wze-link/littlefs/LICENSE.md` and `pico/wze-link/ff14b/LICENSE.txt`
