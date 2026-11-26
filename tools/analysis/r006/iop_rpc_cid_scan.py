"""IOP 側モジュール内の SIF RPC CID 即値を走査して登録箇所を探す（R006）。

EE 側で観測した client/server id:
  server queue: 0x80011300, 0x8001131C, 0x8001131E(+k)
  client call : 0x80011301, 0x80011303, 0x80011305

IOP 側は R3000A（ELF・little endian）。即値がコード中の lui/ori 組ではなく
データ（登録テーブル）に現れることを期待する。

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

CIDS = [0x80011300, 0x80011301, 0x80011303, 0x80011305, 0x8001131C, 0x8001131E, 0x8001131F, 0x80011320]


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
        # IRX / module 名らしき ASCII 文字列も記録（どのモジュールが RPC を持つかの手がかり）
        names = sorted({m.group().decode("ascii", "replace") for m in re.finditer(rb"[A-Za-z][A-Za-z0-9_]{4,24}", data)})
        interesting = [n for n in names if any(k in n.lower() for k in ("sif", "rpc", "sio2", "cdvd", "file", "load", "mman", "thbase", "smod"))]
        lines.append(f"  module-ish names: {interesting[:25]}")

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
