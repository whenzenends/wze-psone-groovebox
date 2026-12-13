# Card image: FreePSXBoot + WZE fast boot

The memory card image is made with the **FreePSXBoot builder** (MIT licence, brad-lin; see
`LICENSE-FreePSXBoot-MIT.txt`). WZE changes its stage 2 loader so the program loads faster.

| File | |
|---|---|
| `stage2-wze.c` | the WZE stage 2 (based on FreePSXBoot's `builder/stage2/stage2.c`) |
| `wze-stage2.patch` | the same change as a patch against FreePSXBoot's stage 2 |
| `tools/freepsxboot-builder-64k-mirror-fix.patch` | a small fix to the builder |
| `tools/mcr2lfs.c` | turns a 128 KB card image into WZE Link's card storage (littlefs) |
| `tools/bin2uf2.py` | turns that storage into a UF2 at 0x10014000, for drag-and-drop flashing |

Steps (BIOS 4.5 PAL, slot 1):
1. Build the FreePSXBoot builder with the WZE stage 2.
2. `builder -bios 4.5-20000525-E -slot 1 -fastload -in groovebox.exe -out card.mcd`
3. `mcr2lfs card.mcd card.bin`, then `python3 bin2uf2.py card.bin card.uf2 10014000`
