# WZE loader

The program on the memory card (34 KB, version 0.2). FreePSXBoot starts it. It plays the
WhenZenEnds intro (the Groovebox's own intro code, built in from `../groovebox/src`) and,
for 14 ms of every intro frame, reads `GROOVEBOX.EXE` from the file area of WZE Link 0.4 or newer (Pico flash,
0x10060000) over the memory-card bus. Then it checks the CRC32 and starts the Groovebox, which
skips its own intro (flag "WZEI" in the scratchpad at 0x1F8003F0).

- `src/main.c` loader · `src/bus.c` bus code (header at 250 kHz, data at 500 kHz, step-down on errors)
- `src/stub.s` copies the program over the loader and jumps · `src/speedtest.c` the 14 Dec speed tests
- `tools/mkbundle.py` card storage + file area → one UF2

```
export PSN00BSDK_LIBS=/opt/psn00bsdk/lib/libpsn00b PSN00BSDK_TARGET=mipsel-linux-gnu PATH=/opt/psn00bsdk/bin:$PATH
sh build.sh                                    # -> build/wzeloader.exe  (SPEED_TEST: cmake -DSPEED_TEST=ON)
builder -bios 4.5-20000525-E -slot 1 -fastload -in build/wzeloader.exe -out loader.mcd   # FreePSXBoot builder, see ../../pico/card-image
mcr2lfs loader.mcd loader_lfs.bin                                                           # ../../pico/card-image/tools/mcr2lfs.c
python3 tools/mkbundle.py bundle.uf2 --card loader_lfs.bin ../groovebox/build/groovebox.exe
```
Emulator test (no bus; the file area is built in):
`cmake ... -DFAKE_AREA=/path/area.bin -DCMAKE_C_FLAGS=-DFAKE_LINK` (area.bin from `mkbundle.py --area-bin`).

Lessons from the tests: read each byte when the ACK arrives (the RX flag misses the first byte);
WZE Link must stream bytes from flash, not copy a block first; 500K/1M headers fail at WZE Link's
normal sampling rate, so only the data part is fast; 1M fails even then; StopPAD/StopCARD made the
intro draw 3x slower in the emulator, so bus.c holds back only the vertical-blank interrupt per block.

Licence: GPL v3 (`../../LICENSE`). The download `downloads/WZE-Groovebox-1.2.1-BIOS-4.5-slot1.uf2` is
this loader on a FreePSXBoot card for BIOS 4.5, slot 1, plus WZE Groovebox 1.2.1 in the file area.
