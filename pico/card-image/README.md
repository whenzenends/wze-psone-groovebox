# Card image: FreePSXBoot + WZE fast boot

The memory card image that starts WZE Groovebox is made with the **FreePSXBoot builder**
(by brad-lin and contributors, MIT licence: `LICENSE-FreePSXBoot-MIT.txt`). WZE changes its
stage 2 loader so the program loads in about 5 seconds instead of about 22.

## The ready-made image is specific
`downloads/WZE-Groovebox-1.0-card-image-BIOS-4.5-slot1.uf2` is built for:
- **BIOS 4.5 (2000-05-25, PAL, "E")**, the BIOS of my PSone SCPH-102. FreePSXBoot images only work on
  the BIOS they were built for, so **other consoles need their own image** (steps below).
- **Memory-card slot 1**, because that's where the RP2040-Zero is wired.
- **A Pico-based card** (WZE Link or PicoMemcard). The faster timings suit a Pico; a real memory card
  would need FreePSXBoot's original timings.
- The UF2 writes the card storage at 0x10014000, the layout used by PicoMemcard v1.0.0 and WZE Link.

## Files
| File | |
|---|---|
| `stage2-wze.c` | the WZE stage 2, a modified copy of FreePSXBoot's `builder/stage2/stage2.c` (MIT) |
| `wze-stage2.patch` | the same change as a patch |
| `tools/freepsxboot-builder-64k-mirror-fix.patch` | a small fix to FreePSXBoot's `builder.cc` |
| `tools/mcr2lfs.c` | turns a 128 KB card image into WZE Link's card storage (littlefs) |
| `tools/bin2uf2.py` | turns that storage into a UF2 at 0x10014000, for drag-and-drop flashing |

What the WZE stage 2 changes: the wait after each byte and the bus speed are build options, and the
cyan/green loading screens become a black screen with a thin bar. Settings used for the download
("speed 2.5"): `WZE_DLY_PRE=5`, `WZE_DLY=50`, `WZE_BAUD=0x88` (250 kHz). A faster bus (0x44) did
**not** start on my PSone.

## Building an image (for example for another BIOS)
Tested with FreePSXBoot at commit `1976b3c`. You need a MIPS toolchain (as for FreePSXBoot) and the
PS1 program as a PS-EXE (build it from `ps1/groovebox`).
1. Copy `stage2-wze.c` over `FreePSXBoot/builder/stage2/stage2.c`.
2. In `builder/stage2`, build it for your slot and kernel as FreePSXBoot does, with the speed options:
   `make CFLAGS="-DWZE_DLY_PRE=5 -DWZE_DLY=50 -DWZE_BAUD=0x88"` (add `FPSXB_SLOT2=1` and/or
   `PSX_KERNEL1=1` where your BIOS needs them; BIOS 4.5 slot 1 uses `stage2-slot1-kernel2-bin.h`).
3. Convert `stage2.bin` into the matching `builder/stage2-slot*-kernel*-bin.h` with FreePSXBoot's `bin2c`.
4. Apply `tools/freepsxboot-builder-64k-mirror-fix.patch` to `builder/builder.cc` and build the builder.
5. Make the card: `builder -bios 4.5-20000525-E -slot 1 -fastload -in groovebox.exe -out card.mcd`
   (use your own BIOS; FreePSXBoot's README lists the supported ones).
6. From the top folder of this repo:
   `gcc -Ipico/wze-link/littlefs -o mcr2lfs pico/card-image/tools/mcr2lfs.c pico/wze-link/littlefs/lfs.c pico/wze-link/littlefs/lfs_util.c`
   then `./mcr2lfs card.mcd card.bin`
7. `python3 pico/card-image/tools/bin2uf2.py card.bin card.uf2 10014000`, then flash `card.uf2` (see `docs/FLASHING.md`).

Only the BIOS 4.5 slot 1 image has been tested on real hardware.
