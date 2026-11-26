"""IOP 側モジュール内の SIF RPC CID 即値を走査して登録箇所を探す（R006）。

EE 側で観測した id:
  bind server id: 0x80001300, 0x8000131C, 0x8000131E(+k)
  call rpc_number: 0x80001301, 0x80001303, 0x80001305, ...

IOP 側は R3000A（little endian）。データ即値だけでなく、`lui 0x8000` + `ori 0x13xx`
の命令列も検索する。

使い方:
  python tools/analysis/r006/iop_rpc_cid_scan.py \
      --target scratch/extracted/modules_module.pak \
      --target scratch/extracted/modules_ioprp310.img \
      --out scratch/r006_iop_rpc_cid_scan.txt
"""

import argparse
import re
import struct
from pathlib import Path

CIDS = [0x80001300, 0x80001301, 0x80001302, 0x80001303, 0x80001304, 0x80001305,
        0x80001315, 0x80001316, 0x80001317, 0x80001318, 0x80001319, 0x8000131A,
        0x8000131C, 0x8000131D, 0x8000131E, 0x80001363]


def elf_info(data: bytes):
    if data[:4] != b"\x7fELF":
        return None
    ei_class = data[5]
    if ei_class == 1:
        e_entry = struct.unpack_from("<I", data, 24)[0]
        e_phoff = struct.unpack_from("<I", data, 28)[0]
        e_phentsize = struct.unpack_from("<H", data, 42)[0]
        e_phnum = struct.unpack_from("<H", data, 44)[0]
        fmt = "<IIIIII"
    else:
        e_entry = struct.unpack_from("<Q", data, 24)[0]
        e_phoff = struct.unpack_from("<Q", data, 32)[0]
        e_phentsize = struct.unpack_from("<H", data, 54)[0]
        e_phnum = struct.unpack_from("<H", data, 56)[0]
        fmt = "<QQQQQQ"
    segs = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_offset, p_vaddr, _pa, p_filesz, p_memsz = struct.unpack_from(fmt, data, off)
        if p_type == 1:
            segs.append((p_offset, p_vaddr, p_filesz, p_memsz))
    return e_entry, segs


def scan_lui_ori(data: bytes):
    out = []
    for off in range(0, len(data) - 4, 4):
        w = struct.unpack_from("<I", data, off)[0]
        opcode = (w >> 26) & 0x3F
        rs = (w >> 21) & 0x1F
        rt = (w >> 16) & 0x1F
        imm = w & 0xFFFF
        if opcode != 0x0F or rs != 0 or imm != 0x8000:
            continue
        for n in range(1, 17):
            ooff = off + n * 4
            if ooff + 4 > len(data):
                break
            ow = struct.unpack_from("<I", data, ooff)[0]
            oopcode = (ow >> 26) & 0x3F
            ors = (ow >> 21) & 0x1F
            ort = (ow >> 16) & 0x1F
            oimm = ow & 0xFFFF
            if oopcode == 0x0D and ors == rt and ort == rt and (oimm & 0xFF00) == 0x1300:
                out.append((off, w, (ooff, ow), 0x80000000 | oimm))
                break
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--target", action="append", required=True)
    ap.add_argument("--out", default="scratch/r006_iop_rpc_cid_scan.txt")
    ap.add_argument("--context", type=int, default=32)
    args = ap.parse_args()

    lines = []
    for path in args.target:
        data = Path(path).read_bytes()
        info = elf_info(data)
        lines.append(f"== {path} size=0x{len(data):08x} "
                     + (f"entry=0x{info[0]:08x} PT_LOAD=" + " ".join(
                         f"off=0x{o:08x} vaddr=0x{v:08x} filesz=0x{f:08x}" for o, v, f, _ in info[1]) if info else "not ELF"))
        for cid in CIDS:
            needle = struct.pack("<I", cid)
            hits = [m.start() for m in re.finditer(re.escape(needle), data)]
            if not hits:
                continue
            lines.append(f"  cid=0x{cid:08x} count={len(hits)}")
            for off in hits[:12]:
                vaddr = None
                if info:
                    for p_offset, p_vaddr, p_filesz, _ in info[1]:
                        if p_offset <= off < p_offset + p_filesz:
                            vaddr = p_vaddr + (off - p_offset)
                            break
                ctx = data[max(0, off - args.context):off + args.context]
                words = " ".join(f"{w:08x}" for w in struct.unpack(f"<{len(ctx)//4}I", ctx[:len(ctx) - len(ctx) % 4]))
                lines.append(f"    off=0x{off:08x} vaddr={('0x%08x' % vaddr) if vaddr is not None else 'outside'} ctx={words}")
        instr_hits = scan_lui_ori(data)
        lines.append(f"  lui 0x8000 + ori 0x13xx instruction pairs: {len(instr_hits)}")
        for off, lui, ori, cid in instr_hits[:20]:
            lines.append(f"    lui_off=0x{off:08x} ori_off=0x{ori[0]:08x} cid=0x{cid:08x} lui={lui:08x} ori={ori[1]:08x}")
        # IRX / module 名らしき ASCII 文字列も記録（どのモジュールが RPC を持つかの手がかり）
        names = sorted({m.group().decode("ascii", "replace") for m in re.finditer(rb"[A-Za-z][A-Za-z0-9_]{4,24}", data)})
        interesting = [n for n in names if any(k in n.lower() for k in ("sif", "rpc", "sio2", "cdvd", "file", "load", "mman", "thbase", "smod"))]
        lines.append(f"  module-ish names: {interesting[:25]}")

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
