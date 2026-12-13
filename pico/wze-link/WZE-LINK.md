# WZE Link 0.3

Firmware for an RP2040-Zero wired to the PSone's memory-card slot 1. It is **PicoMemcard v1.0.0**
(by dangiu, GPL v3) plus:

- **Hands-free boot:** at power-on the Zero also acts as controller 1 and opens the Memory Card
  screen for you, so FreePSXBoot starts the program with no buttons pressed.
- **MIDI in:** class-compliant USB MIDI keyboards on the USB-C socket, and serial MIDI on GP1.
  The MIDI reaches the PS1 program through controller-1 polls.

Download: `../../downloads/WZE-Link-0.3-RP2040-Zero.uf2`. Wiring: `../../hardware/WIRING.md`.

## What happens at power-on
1. The BIOS polls the controllers. The Zero answers as a digital pad (**LED blue**).
2. After about 2 s it taps **UP**, then **✕**, repeating every ~0.7 s until the Memory Card screen opens.
3. When the console reads the card's directory, FreePSXBoot fires and the program loads.
4. From then on the Zero answers controller-1 polls as a NeGcon-type device (ID 0x23, 6 bytes) carrying
   up to 2 MIDI events per poll. **LED purple** flashes on MIDI.
5. Use your game controller in **port 2**.

Safety stops: hands-free gives up after about a minute if the card is never read (for example a disc is
booting), and steps aside if the console sends anything unexpected. After 3 s of silence it re-arms.

## Flashing
See `../../docs/FLASHING.md`. **Disconnect the console's power wire first.** The card storage
(at 0x10014000, as in PicoMemcard) is kept when you flash the firmware. To go back, flash the official
PicoMemcard release.

## What was changed from PicoMemcard v1.0.0
| File | Change |
|---|---|
| `src/memcard_simulator.c` | controller-1 emulation (pad replies, correct ACK), hands-free scheduler, stop on directory read, re-arm after silence; after boot, NeGcon-type replies carrying MIDI; bus code in RAM |
| `src/midi_in.c`, `inc/midi_in.h` | new: serial MIDI on GP1 (31250 baud), MIDI parser with running status, shared event queue |
| `src/usb_midi_host.c`, `inc/usb_midi_host.h` | new: USB MIDI host (TinyUSB) feeding the same queue |
| `inc/tusb_config.h` | USB switched from device (USB drive) to host mode |
| `src/main.c` | USB drive mode removed (cards are flashed as UF2 instead); `msc_handler.c` and `ram_disk.c` are kept unchanged but no longer built |
| `src/usb_descriptors.c` | names: WhenZenEnds / WZE Link (no longer built since 0.3) |
| `inc/config.h` | RP2040-Zero pins (GP9–13), hands-free timings, MIDI pin |
| `memmap.ld` | card storage pinned at 0x10014000, with a build check that the firmware never reaches it |
| `src/led.c`, `inc/led.h` | blue during hands-free, purple flash on MIDI |
| `CMakeLists.txt` | size-optimised build, bus code at -O3, TinyUSB host, no UART debug output |
| `tests/` | new: host tests for the bus state machine and the MIDI parser |
| `README.md` | a note on top saying this is a fork |

Every changed file starts with a one-line notice. `littlefs/`, `ff14b/`, `psxSPI.pio`, `ws2812.pio` and the other files are PicoMemcard's, unchanged. Changes made 10–12 December 2026.

Licence: GPL v3, as PicoMemcard (`LICENSE`).

## Build
Needs `arm-none-eabi-gcc`, pico-sdk 1.5.1 and TinyUSB 0.21 or newer (USB MIDI host).
```
git clone -b 1.5.1 https://github.com/raspberrypi/pico-sdk.git
git clone https://github.com/hathach/tinyusb tinyusb-0.21   # tested at commit f2710fc
export PICO_SDK_PATH=$PWD/pico-sdk PICO_TINYUSB_PATH=$PWD/tinyusb-0.21
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel && cmake --build build
# -> build/PicoMemcard.uf2
```

## Tests (on a computer)
```
gcc -std=gnu11 -O1 -Itests/stub -Iinc -include tests/stub/pico/stdlib.h -o t tests/test.c src/memcard_simulator.c && ./t
```
They replay the console bus byte by byte (pad replies, button timing, disarm on directory read, full card
read, MIDI replies) and check the MIDI parser.

## Tested on
One PSone SCPH-102 (BIOS 4.5 E) with an RP2040-Zero, Dec 2026.
