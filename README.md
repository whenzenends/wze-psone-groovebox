# WZE PSone Groovebox

**The PlayStation, played as an instrument.** Homebrew that turns a real PSone into a groovebox with
MIDI control: a synth with 3 engines, drums with 12 kits, a sequencer, a looper and a grain cloud into
the console's own hardware reverb. Every sound is made live by the PS1's sound chip.

- Video: https://youtu.be/Tsi9L4Bz3iM
- Website: https://whenzenends.github.io/wze-psone-groovebox-site/

## How it works
- An **RP2040-Zero** (a small Waveshare board with the Raspberry Pi RP2040 chip) is wired to memory-card
  slot 1 and runs **WZE Link**, a fork of [PicoMemcard](https://github.com/dangiu/PicoMemcard). It acts as
  the memory card, opens the Memory Card screen at power-on, and passes MIDI into the console.
- **[FreePSXBoot](https://github.com/brad-lin/FreePSXBoot)** on that card starts the program when the
  Memory Card screen opens. No disc and no mod chip.
- The **PS1 program** (`ps1/groovebox`) loads into RAM and does everything else.
- A **MIDI keyboard** plugs into the Zero's USB-C socket (mine is a homemade Pico 2 keyboard, `keyboard/`).

## Read this first: what it was tested on
This is a hobby project, tested on **one** setup:

| Part | Tested | Other versions |
|---|---|---|
| Console | PSone **SCPH-102** (PAL), BIOS **4.5** (2000-05-25 E) | The card image only works on BIOS 4.5. Other BIOS versions need their own image ([how](pico/card-image/README.md)), and are untested. NTSC is detected but untested. |
| Board | Waveshare **RP2040-Zero** | A standard Raspberry Pi Pico uses other pins: change `inc/config.h` in `pico/wze-link` and rebuild. Untested. |
| Wiring | inside the PSone, to the back of memory-card slot 1 | Slot 2 would need a slot-2 card image. Untested. |
| MIDI keyboard | my Pico 2 keyboard, powered by the Zero | Any class-compliant USB MIDI keyboard *should* work, but with my wiring the USB-C socket gives **3.3 V, not 5 V**. See [WIRING.md](hardware/WIRING.md). |

**Use at your own risk.** You open the console and solder to it. Check every wire with a meter before
switching on.

## Downloads
| File | What it is |
|---|---|
| `downloads/WZE-Link-0.3-RP2040-Zero.uf2` | Firmware for the RP2040-Zero (flash first) |
| `downloads/WZE-Groovebox-1.0-card-image-BIOS-4.5-slot1.uf2` | The memory card with WZE Groovebox 1.0, **BIOS 4.5 only** |

Wiring: [hardware/WIRING.md](hardware/WIRING.md) · Flashing: [docs/FLASHING.md](docs/FLASHING.md) ·
Controls: [ps1/groovebox/README.md](ps1/groovebox/README.md)

## Folders
| Folder | |
|---|---|
| `ps1/groovebox` | WZE Groovebox 1.0, written in C with PSn00bSDK |
| `pico/wze-link` | WZE Link 0.3 firmware: PicoMemcard v1.0.0 + hands-free boot + MIDI (USB and serial) |
| `pico/card-image` | WZE fast-boot stage 2 for FreePSXBoot, and the tools that turn a card image into a UF2 |
| `keyboard/wze-50-midi` | Arduino sketch for my MIDI keyboard (specific to my build) |
| `hardware` | Wiring |
| `docs` | Flashing |
| `licenses` | Licence texts of third-party code inside the downloads |

## Licence and credits
- WZE's own code is under the **GNU GPL v3** (`LICENSE`). WZE Link has to be, as a fork of PicoMemcard.
- `pico/card-image/stage2-wze.c` and the two `.patch` files are changes to FreePSXBoot and stay under its
  **MIT** licence.
- Third-party code keeps its own licence. The full list, including what is inside the two downloads,
  is in [CREDITS.md](CREDITS.md).

Not affiliated with or endorsed by Sony. PlayStation and PSone are trademarks of Sony Interactive
Entertainment. No Sony software or BIOS is included.
