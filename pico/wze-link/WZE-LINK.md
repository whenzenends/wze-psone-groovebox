# WZE Link 0.5.2

Firmware for an RP2040-Zero wired to the PSone's memory-card slot 1. It is **PicoMemcard v1.0.0**
(by dangiu, GPL v3) plus:

- **Hands-free boot:** at power-on the Zero also acts as controller 1 and opens the Memory Card
  screen for you, so FreePSXBoot starts the program with no buttons pressed.
- **MIDI in:** class-compliant USB MIDI keyboards on the USB-C socket, and serial MIDI on GP1.
  The MIDI reaches the PS1 program through controller-1 polls.
- **File area (0.4):** the program itself is kept in the Zero's flash after the card storage, and
  the WZE loader reads it through a fast memory-card command while the intro plays.
- **Messages to the keyboard (0.5):** the PS1 program sends short status texts, which the Zero
  passes to the USB MIDI keyboard as SysEx (the WZE-50 shows them on its screen).

Download: `../../downloads/WZE-Link-0.5.2-RP2040-Zero.uf2`. Wiring: `../../hardware/WIRING.md`.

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
| `src/memcard_simulator.c` | controller-1 emulation (pad replies, correct ACK), hands-free scheduler, stop on directory read, re-arm after silence; after boot, NeGcon-type replies carrying MIDI; bus code in RAM; file-area reads ('F' 'Q' 'V', 0.4); messages to the keyboard ('M', 0.5); USB check light (0.5.2) |
| `src/midi_in.c`, `inc/midi_in.h` | new: serial MIDI on GP1 (31250 baud), MIDI parser with running status, shared event queue |
| `src/usb_midi_host.c`, `inc/usb_midi_host.h` | new: USB MIDI host (TinyUSB) feeding the same queue; SysEx out to the keyboard (0.5); USB events for the LED (0.5.2) |
| `inc/tusb_config.h` | USB switched from device (USB drive) to host mode; 1024-byte descriptor buffer (0.5.1) |
| `src/main.c` | USB drive mode removed (cards are flashed as UF2 instead); `msc_handler.c` and `ram_disk.c` are kept unchanged but no longer built |
| `src/usb_descriptors.c` | names: WhenZenEnds / WZE Link (no longer built since 0.3) |
| `inc/config.h` | RP2040-Zero pins (GP9–13), hands-free timings, MIDI pin |
| `memmap.ld` | card storage pinned at 0x10014000, with a build check that the firmware never reaches it |
| `src/led.c`, `inc/led.h` | blue during hands-free, purple flash on MIDI; white / cyan / red when a USB device is plugged in or out (0.5.2) |
| `CMakeLists.txt` | size-optimised build, bus code at -O3, TinyUSB host, no UART debug output |
| `tests/` | new: host tests for the bus state machine and the MIDI parser |
| `README.md` | a note on top saying this is a fork |

Every changed file starts with a one-line notice. `littlefs/`, `ff14b/`, `psxSPI.pio`, `ws2812.pio` and the other files are PicoMemcard's, unchanged. Changes made 10–18 December 2026.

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
One PSone SCPH-102 (BIOS 4.5 E) with an RP2040-Zero, Dec 2026, with WZE Groovebox 1.1 and 1.2.1.
The 0.5.1 / 0.5.2 USB additions (bigger USB devices, check light) are only tested on a computer.

# Versions

### 0.4 (14 Dec 2026): file reads for the WZE loader
- New memory-card command: `81 cmd 00 BH BL` + 256 data bytes + checksum + end byte, reading
  256-byte block BH:BL of the **file area** at flash 0x10060000 (after the card storage; up to 1.6 MB).
  `cmd` = 'F' normal ACK timing, 'Q' quick (bus reader at 125/20 MHz for the data part),
  'V' very quick (125/10 MHz). Back to normal when SEL goes high.
- Bytes are streamed straight from flash (copying a block first was too slow before the ACK).
- A file read also stops the hands-free presses.
- Measured on the PSone: data at 500 kHz with 'V' = 38.7 KB/s; 1 MHz fails.
- Host tests cover 'F' and 'Q' reads, the checksum, the end byte and a normal card read afterwards.

### 0.5 (18 Dec 2026): messages from the PS1 to the keyboard
- New memory-card command `81 'M' 00 LEN data chk 00` (chk = LEN ^ data, up to 60 bytes, 7-bit).
  Reply `.. 5A 5D 00 .. 'G'` (or 'N' for a bad checksum).
- Core 0 sends each message to the USB MIDI keyboard as SysEx `F0 7D 57 data F7`
  (7D = MIDI non-commercial ID). If the last one hasn't gone out yet the new one is dropped;
  the Groovebox repeats its status every second.
- A message also stops the hands-free presses.

### 0.5.1 (18 Dec 2026): bigger USB devices
- The buffer for reading a USB device's description is now 1024 bytes (was 256). Devices that are
  several things at once (the OP-Z is audio + MIDI + disk) have long descriptions and were not
  recognised. Nothing else changed.

### 0.5.2 (18 Dec 2026): USB check light
When something is plugged into the USB socket, the LED shows for 2 seconds:
- **white**: a USB device answered, but no MIDI part was found (or not yet)
- **cyan**: a MIDI device is ready (the last colour is the one that counts)
- **red**: the device was unplugged
No colour at all means the Pico never saw a device (cable, adapter or power).
The Teenage Engineering OP-Z is not recognised yet (it is a high-speed USB device; the RP2040 is
full speed only). A small USB hub in between may help; untested.
