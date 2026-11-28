import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "r010_callback_ptr_scan.txt"

PHDR0_OFF = 0x80
PHDR0_VADDR = 0x100000
PHDR0_FILESZ = 0x1FC380
PHDR1_OFF = 0x1FC400
PHDR1_VADDR = 0x39B100

data = ELF.read_bytes()
targets = [0x0027F5D0, 0x0029D7B0, 0x0029D7D0, 0x0029D6A0, 0x0029D3A0]

lines = []
for t in targets:
    needle = struct.pack("<I", t)
    hits = []
    pos = 0
    while True:
        i = data.find(needle, pos)
        if i < 0:
            break
        if i % 4 == 0:
            if i < PHDR0_FILESZ:
                v = PHDR0_VADDR + (i - PHDR0_OFF)
                seg = "PHDR0"
            else:
                v = PHDR1_VADDR + (i - PHDR1_OFF)
                seg = "PHDR1"
            hits.append("  file_off=0x%08x vaddr=0x%08x %s" % (i, v, seg))
        pos = i + 1
    lines.append("TARGET 0x%08x hits=%d" % (t, len(hits)))
    lines.extend(hits[:40])

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print("targets=%d" % len(targets))
print("output=%s" % OUT)
