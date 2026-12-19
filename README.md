# WZE PSone Groovebox

**The PlayStation, played as an instrument.** Homebrew that turns a real PSone into a four-track
groovebox with MIDI control: drums, bass, chords and lead, a step sequencer, a looper that layers takes,
and a grain cloud into the console's own hardware reverb. Every sound is made live by the PS1's sound
chip.

- Video: https://youtu.be/Tsi9L4Bz3iM (version 1.0)
- Website: https://whenzenends.github.io/wze-psone-groovebox-site/

## What's new in 1.2.2 (19 Dec 2026)
- **Record follows the screen:** on STEPS, SQUARE records into the steps; on LOOPER, into the looper.
  Only one records at a time.

## What's new in 1.2.1 (18 Dec 2026)
- **Four tracks:** DRUM, BASS, CHORDS (one key = a whole chord, in key with the scale), LEAD; each with
  its own sound, steps and colour. A TRACKS screen shows all four.
- **Looper with a take per track:** record the bass, switch track, record chords over it, add drums.
- **Same controls everywhere:** one meaning per pad button; any MIDI keyboard plays and records every key.
- **Faster start:** the card holds a small loader that plays the intro while it reads the Groovebox from
  the Zero (since 1.1), so the program is no longer limited by the card's size.
- **The WZE-50 keyboard** got an encoder and a screen that shows what you're changing (since 1.1).

Details: [ps1/groovebox/README.md](ps1/groovebox/README.md).

## How it works
- An **RP2040-Zero** (a small Waveshare board with the Raspberry Pi RP2040 chip) is wired to memory-card
  slot 1 and runs **WZE Link**, a fork of [PicoMemcard](https://github.com/dangiu/PicoMemcard). It acts as
  the memory card, opens the Memory Card screen at power-on, keeps the program in its flash, and passes
  MIDI into the console and short status messages back out to the keyboard.
- **[FreePSXBoot](https://github.com/brad-lin/FreePSXBoot)** on that card starts the **WZE loader** when
  the Memory Card screen opens. No disc and no mod chip.
- The **WZE loader** (`ps1/wze-loader`) plays the intro while it reads the Groovebox from the Zero.
- The **Groovebox** (`ps1/groovebox`) runs from the console's RAM and does everything else.
- A **MIDI keyboard** plugs into the Zero's USB-C socket (mine is a homemade Pico 2 keyboard, `keyboard/`).

## Read this first: what it was tested on
This is a hobby project, tested on **one** setup:

| Part | Tested | Other versions |
|---|---|---|
| Console | PSone **SCPH-102** (PAL), BIOS **4.5** (2000-05-25 E) | The card image only works on BIOS 4.5. Other BIOS versions need their own image ([how](pico/card-image/README.md)), and are untested. NTSC is detected but untested. |
| Board | Waveshare **RP2040-Zero** | A standard Raspberry Pi Pico uses other pins: change `inc/config.h` in `pico/wze-link` and rebuild. Untested. |
| Wiring | inside the PSone, to the back of memory-card slot 1 | Slot 2 would need a slot-2 card image. Untested. |
| MIDI keyboard | my Pico 2 keyboard, powered by the Zero, through a USB-C to USB-A OTG adapter | Any class-compliant USB MIDI keyboard *should* work, but with my wiring the USB-C socket gives **3.3 V, not 5 V**. See [WIRING.md](hardware/WIRING.md). The Teenage Engineering OP-Z is not recognised. |

**Use at your own risk.** You open the console and solder to it. Check every wire with a meter before
switching on.

## Downloads
| File | What it is |
|---|---|
| `downloads/WZE-Link-0.5.2-RP2040-Zero.uf2` | Firmware for the RP2040-Zero (flash first) |
| `downloads/WZE-Groovebox-1.2.2-BIOS-4.5-slot1.uf2` | The memory card (WZE loader) and WZE Groovebox 1.2.2, **BIOS 4.5 only** |

Wiring: [hardware/WIRING.md](hardware/WIRING.md) · Flashing: [docs/FLASHING.md](docs/FLASHING.md) ·
Controls: [ps1/groovebox/README.md](ps1/groovebox/README.md)

Older versions (Groovebox 1.0 with WZE Link 0.3, as in the video) are in the git history.

## Folders
| Folder | |
|---|---|
| `ps1/groovebox` | WZE Groovebox 1.2.2, written in C with PSn00bSDK |
| `ps1/wze-loader` | WZE loader 0.2: the program on the card, plus the tool that packs card and program into one UF2 |
| `pico/wze-link` | WZE Link 0.5.2 firmware: PicoMemcard v1.0.0 + hands-free boot + MIDI + file area + messages |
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

Not affiliated with or endorsed by Sony or Teenage Engineering. PlayStation and PSone are trademarks of
Sony Interactive Entertainment. No Sony software or BIOS is included.
