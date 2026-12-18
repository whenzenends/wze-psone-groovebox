#!/usr/bin/env python3
"""Make the WZE Link file area and one UF2 with everything for the WZE loader.

usage: mkbundle.py out.uf2 --card card_lfs.bin [--area-bin area.bin] FILE [FILE ...]

- card_lfs.bin: the memory card storage (littlefs, from mcr2lfs) -> flash 0x10014000
- FILEs go into the file area                                     -> flash 0x10060000

File area layout (read by the WZE loader, served by WZE Link 0.4 in 256-byte blocks):
  0x000  "WZEF", version (1), file count, 0           (4 x 4 bytes)
  0x010  entries, 32 bytes each: name[16] (upper case, zero padded), offset, size, crc32, flags
         (offset from the start of the area, a multiple of 256; at most 7 entries in block 0)
  files follow from 0x100, each starting on a 256-byte boundary
"""
import os, struct, sys, zlib

CARD_BASE = 0x10014000
CARD_MAX = 0x10060000 - CARD_BASE
AREA_BASE = 0x10060000
AREA_MAX = 0x10200000 - AREA_BASE
FAMILY_RP2040 = 0xE48BFF56


def build_area(paths):
    if len(paths) > 7:
        sys.exit("at most 7 files")
    head = bytearray(256)
    body = bytearray()
    off = 0x100
    entries = []
    for p in paths:
        data = open(p, "rb").read()
        name = os.path.basename(p).upper().encode()
        if len(name) > 15:
            sys.exit("name too long: %s" % name)
        entries.append(struct.pack("<16sIIII", name, off, len(data), zlib.crc32(data) & 0xFFFFFFFF, 0))
        pad = (-len(data)) % 256
        body += data + b"\xff" * pad
        off += len(data) + pad
    struct.pack_into("<4sIII", head, 0, b"WZEF", 1, len(paths), 0)
    for i, e in enumerate(entries):
        head[16 + 32 * i:16 + 32 * (i + 1)] = e
    area = bytes(head) + bytes(body)
    if len(area) > AREA_MAX:
        sys.exit("files too big for the file area")
    return area


def uf2(regions):
    blocks = []
    for base, data in regions:
        data = data + b"\xff" * ((-len(data)) % 256)
        for i in range(0, len(data), 256):
            blocks.append((base + i, data[i:i + 256]))
    out = bytearray()
    for n, (addr, payload) in enumerate(blocks):
        out += struct.pack("<IIIIIIII", 0x0A324655, 0x9E5D5157, 0x2000, addr, 256, n, len(blocks), FAMILY_RP2040)
        out += payload + b"\x00" * (476 - 256) + struct.pack("<I", 0x0AB16F30)
    return out


def main():
    args = sys.argv[1:]
    if len(args) < 4 or args[1] != "--card":
        sys.exit(__doc__)
    out, card = args[0], open(args[2], "rb").read()
    rest = args[3:]
    area_bin = None
    if rest[0] == "--area-bin":
        area_bin, rest = rest[1], rest[2:]
    if len(card) > CARD_MAX:
        sys.exit("card storage too big")
    area = build_area(rest)
    if area_bin:
        open(area_bin, "wb").write(area)
    open(out, "wb").write(uf2([(CARD_BASE, card), (AREA_BASE, area)]))
    print("card %d KB at 0x%08X, file area %d KB at 0x%08X" % (len(card) // 1024, CARD_BASE, len(area) // 1024, AREA_BASE))


if __name__ == "__main__":
    main()
