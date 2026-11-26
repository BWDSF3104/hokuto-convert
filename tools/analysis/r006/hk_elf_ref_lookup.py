"""ELF 内の文字列/データ参照の逆引き（R006）。

- vaddr -> file offset 変換を PT_LOAD から行う
- 指定 vaddr への little-endian 32-bit 参照（.data / .rodata 内のポインタ）を検出
- 指定 file offset / vaddr 周辺の printable context を dump

使い方:
  python tools/analysis/r006/hk_elf_ref_lookup.py --elf scratch/extracted/SLPM_666.60 \
      --vaddr 0x2ef070 --context 0x2ef070 --find TEXH --findhex 0x66020 --out scratch/hk_elf_ref_lookup.txt
"""

import argparse
import re
import struct
from pathlib import Path


def program_headers(data: bytes):
    if data[:4] != b"\x7fELF":
        raise SystemExit("not an ELF")
    ei_class = data[5]
    if ei_class == 1:
        e_phoff = struct.unpack_from("<I", data, 0x1C)[0]
        e_phentsize = struct.unpack_from("<H", data, 0x2A)[0]
        e_phnum = struct.unpack_from("<H", data, 0x2C)[0]
        fmt = "<IIIIII"
    else:
        e_phoff = struct.unpack_from("<Q", data, 0x20)[0]
        e_phentsize = struct.unpack_from("<H", data, 0x36)[0]
        e_phnum = struct.unpack_from("<H", data, 0x38)[0]
        fmt = "<QQQQQQ"
    out = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, _p_paddr, p_filesz, p_memsz = struct.unpack_from(fmt, data, off)
        if p_type == 1:
            out.append((p_offset, p_vaddr, p_filesz, p_memsz))
    return out


def vaddr_to_offset(segs, vaddr):
    for p_offset, p_vaddr, p_filesz, _p_memsz in segs:
        if p_vaddr <= vaddr < p_vaddr + p_filesz:
            return p_offset + (vaddr - p_vaddr)
    return None


def offset_to_vaddr(segs, offset):
    for p_offset, p_vaddr, p_filesz, _p_memsz in segs:
        if p_offset <= offset < p_offset + p_filesz:
            return p_vaddr + (offset - p_offset)
    return None


def printable_window(data: bytes, off: int, before: int, after: int):
    start = max(0, off - before)
    end = min(len(data), off + after)
    return "".join(chr(c) if 32 <= c < 127 else "." for c in data[start:end])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--elf", default="scratch/extracted/SLPM_666.60")
    ap.add_argument("--vaddr", action="append", default=[], help="vaddr to find pointer references to (hex)")
    ap.add_argument("--context", action="append", default=[], help="vaddr to dump printable context around (hex)")
    ap.add_argument("--before", type=int, default=64)
    ap.add_argument("--after", type=int, default=192)
    ap.add_argument("--max-refs", type=int, default=40)
    ap.add_argument("--find", action="append", default=[], help="literal ASCII string to locate in the ELF")
    ap.add_argument("--findhex", action="append", default=[],
                    help="little-endian u32 value (hex, e.g. 0x66020) to locate as raw bytes")
    ap.add_argument("--out", default="scratch/hk_elf_ref_lookup.txt")
    args = ap.parse_args()

    data = Path(args.elf).read_bytes()
    segs = program_headers(data)
    lines = []
    lines.append("PT_LOAD: " + " ".join(
        f"off=0x{o:08x} vaddr=0x{v:08x} filesz=0x{f:08x} memsz=0x{m:08x}" for o, v, f, m in segs
    ))

    for needle in args.find:
        raw = needle.encode("ascii")
        hits = [m.start() for m in re.finditer(re.escape(raw), data)]
        lines.append(f"find '{needle}': count={len(hits)}")
        for off in hits[: args.max_refs]:
            v = offset_to_vaddr(segs, off)
            lines.append(f"  file_off=0x{off:08x} vaddr={('0x%08x' % v) if v is not None else 'outside'}"
                         f" ctx=" + printable_window(data, off, 16, 48))

    for raw in args.findhex:
        value = int(raw, 16)
        needle = struct.pack("<I", value)
        hits = [m.start() for m in re.finditer(re.escape(needle), data)]
        lines.append(f"findhex 0x{value:08x}: count={len(hits)}")
        for off in hits[: args.max_refs]:
            v = offset_to_vaddr(segs, off)
            lines.append(f"  file_off=0x{off:08x} vaddr={('0x%08x' % v) if v is not None else 'outside'}"
                         f" aligned={'yes' if off % 4 == 0 else 'no'}"
                         f" ctx=" + printable_window(data, off, 16, 48))

    for raw in args.context:
        v = int(raw, 16)
        off = vaddr_to_offset(segs, v)
        if off is None:
            lines.append(f"context vaddr=0x{v:08x}: not in PT_LOAD filesz")
            continue
        lines.append(f"context vaddr=0x{v:08x} file_off=0x{off:08x}")
        lines.append("  " + printable_window(data, off, args.before, args.after))

    for raw in args.vaddr:
        v = int(raw, 16)
        needle = struct.pack("<I", v)
        hits = [m.start() for m in re.finditer(re.escape(needle), data)]
        lines.append(f"refs to 0x{v:08x}: count={len(hits)}")
        for off in hits[: args.max_refs]:
            v_ref = offset_to_vaddr(segs, off)
            aligned = "aligned" if off % 4 == 0 else "unaligned"
            lines.append(f"  file_off=0x{off:08x} vaddr={('0x%08x' % v_ref) if v_ref is not None else 'outside'} {aligned}")

    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(out)


if __name__ == "__main__":
    main()
