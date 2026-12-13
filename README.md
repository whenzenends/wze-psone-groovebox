# WZE PSone Groovebox

**The PlayStation, played as an instrument.** Homebrew that turns a real PSone (SCPH-102) into a
groovebox with MIDI control: a synth with 3 engines, drums with 12 kits, a sequencer, a looper and a
grain cloud into the console's own hardware reverb. Every sound is made live by the PS1's sound chip.

Video: https://youtu.be/Tsi9L4Bz3iM · Website: https://whenzenends.github.io/wze-psone-groovebox-site/

## How it works
- An **RP2040-Zero** wired to memory-card slot 1 runs **WZE Link** (a fork of PicoMemcard). It acts as
  the memory card, starts the program through FreePSXBoot (no disc, no mod chip) and passes MIDI into
  the console.
- A **MIDI keyboard** plugs into the Zero's USB-C socket (mine is a Pico 2 keyboard, `keyboard/`).
- The **PS1 program** (`ps1/groovebox`) is loaded into RAM from the card and does everything else.

## Downloads
| File | What it is |
|---|---|
| `downloads/WZE-Link-0.3-RP2040-Zero.uf2` | Pico firmware (flash first) |
| `downloads/WZE-Groovebox-1.0-card-image-BIOS-4.5-slot1.uf2` | The memory card with WZE Groovebox 1.0, for a BIOS 4.5 console (PSone SCPH-102, PAL) |

How to flash them: [docs/FLASHING.md](docs/FLASHING.md). Wiring: [hardware/WIRING.md](hardware/WIRING.md).

## Status
Tested only on my own PSone (SCPH-102, BIOS 4.5 E), my RP2040-Zero and my keyboard. Other consoles,
boards and keyboards are not confirmed yet. **Use at your own risk:** this means opening a console and
soldering to it.

## Folders
| Folder | |
|---|---|
| `ps1/groovebox` | WZE Groovebox 1.0, C with PSn00bSDK (see its README for controls and building) |
| `pico/wze-link` | WZE Link firmware: PicoMemcard v1.0.0 + hands-free boot + MIDI (serial and USB) |
| `pico/card-image` | WZE fast-boot stage 2 for FreePSXBoot, and the tools that turn a card image into a UF2 |
| `keyboard/wze-50-midi` | Arduino sketch for my Pico 2 MIDI keyboard |
| `hardware` | Wiring |

## Licence and credits
WZE code is under the **GNU GPL v3** (see `LICENSE`); WZE Link must be, as a fork of PicoMemcard.
Third-party parts keep their own licences: see [CREDITS.md](CREDITS.md).

Not affiliated with or endorsed by Sony. PlayStation and PSone are trademarks of Sony Interactive
Entertainment. No Sony software or BIOS is included.
