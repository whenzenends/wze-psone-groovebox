#!/usr/bin/env python3
"""Size report for the Groovebox PS-EXE, from the GNU ld map file.
Groups every input section that ends up in the exe by source file, then by part.
Usage: size_report.py build/groovebox.ld.map build/groovebox.exe"""
import os, re, sys

# file name (without .c.obj) -> part. Anything else from src/ = "code: other".
PARTS = [
    ("intro (figure + sound data)", r"/intro\.c\.obj$"),
    ("built-in sounds", r"/audio\.c\.obj$"),
    ("SDK libraries", r"libpsn00b|libgcc|lib[a-z]+\.a"),
]
LOADED = (".text", ".rodata", ".data", ".sdata", ".sbss", ".bss", ".ctors", ".dtors")

def main(mapf, exef):
    size = {}
    sec_re = re.compile(r"^ (\.[\w.$]+)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)")
    name_only = re.compile(r"^ (\.[\w.$]+)\s*$")
    cont_re = re.compile(r"^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+)")
    in_mem = False; pending = None
    for line in open(mapf, errors="replace"):
        if line.startswith("Linker script and memory map"): in_mem = True; continue
        if not in_mem: continue
        if line.startswith("/DISCARD/"): break
        m = sec_re.match(line)
        if m:
            sec, addr, sz, obj = m.group(1), int(m.group(2), 16), int(m.group(3), 16), m.group(4)
        else:
            n = name_only.match(line)
            if n: pending = n.group(1); continue
            c = cont_re.match(line) if pending else None
            if not c: pending = None; continue
            sec, addr, sz, obj = pending, int(c.group(1), 16), int(c.group(2), 16), c.group(3)
            pending = None
        if not addr or not sz: continue
        if not sec.startswith(LOADED): continue
        bss = sec.startswith((".bss", ".sbss"))
        key = obj
        a = size.setdefault(key, [0, 0])
        a[1 if bss else 0] += sz
    parts = {}
    for obj, (img, bss) in size.items():
        part = None
        for name, rx in PARTS:
            if re.search(rx, obj): part = name; break
        if part is None:
            base = os.path.basename(obj).replace(".c.obj", "").replace(".s.obj", "")
            part = "code: " + base
        p = parts.setdefault(part, [0, 0]); p[0] += img; p[1] += bss
    exe = os.path.getsize(exef)
    total = sum(v[0] for v in parts.values())
    print(f"-- {os.path.basename(exef)} size report (bytes in the exe / RAM-only zeroed data)")
    for name, (img, bss) in sorted(parts.items(), key=lambda kv: -kv[1][0]):
        print(f"--   {name:32s} {img/1024:6.1f} KB   (+{bss/1024:.1f} KB RAM)")
    print(f"--   {'header + padding':32s} {(exe-total)/1024:6.1f} KB")
    print(f"--   {'TOTAL ' + os.path.basename(exef):32s} {exe/1024:6.1f} KB")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
