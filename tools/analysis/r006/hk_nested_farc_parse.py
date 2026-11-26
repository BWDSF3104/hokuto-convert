"""nested FARC payload の内部レイアウト検証（R006）。

上位索引 hk_i.idx で確定したレイアウト（descriptor 表 + category block）が nested FARC
でも同じかを、実 payload に対して機械的に検証する。

検証する候補:
  H1: 上位と同じ。0x04 version / 0x08 count / 0x0C total / 0x10 ptr 表 / descriptors / blocks
  H2: ptr 表なし。0x04 version / 0x08 count / 0x0C skip / descriptors @0x10 / blocks @ descriptor.w1

使い方:
  python tools/analysis/r006/hk_nested_farc_parse.py --bin scratch/extracted/hk_b.bin \
      --out scratch/hk_nested_farc_parse.txt --samples 12
"""

import argparse
import struct
from pathlib import Path


def parse_index(data: bytes):
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]
    out = []
    for i in range(u32(8)):
        off = u32(0x10 + i * 4)
        block_off, block_size = u32(off + 4), u32(off + 8)
        tag = data[off:off + 4].decode("ascii", "replace")
        declared = u32(block_off + 4)
        for r in range(declared):
            base = block_off + 16 + r * 8
            out.append((tag, r, u32(base), u32(base + 4)))
    return out


def try_h1(buf: bytes, size: int):
    u32 = lambda o: struct.unpack_from("<I", buf, o)[0]
    count = u32(8)
    if count == 0 or count > 64:
        return None
    ptrs = [u32(0x10 + i * 4) for i in range(count)]
    if any(p < 0x10 + count * 4 or p + 16 > size for p in ptrs):
        return None
    descs = []
    for i, p in enumerate(ptrs):
        tag = buf[p:p + 4].decode("ascii", "replace")
        block_off, block_size, zero = u32(p + 4), u32(p + 8), u32(p + 12)
        if block_off + block_size > size or block_size % 8:
            return None
        declared = u32(block_off + 4) if block_off + 8 <= size else None
        if declared is None or 16 + declared * 8 != block_size:
            return None
        descs.append((tag, block_off, block_size, declared, zero,
                      u32(block_off + 8), u32(block_off + 12)))
    return descs


def try_h2(buf: bytes, size: int):
    u32 = lambda o: struct.unpack_from("<I", buf, o)[0]
    count = u32(8)
    if count == 0 or count > 64:
        return None
    descs = []
    for i in range(count):
        p = 0x10 + i * 16
        if p + 16 > size:
            return None
        tag = buf[p:p + 4].decode("ascii", "replace")
        block_off, block_size, zero = u32(p + 4), u32(p + 8), u32(p + 12)
        if block_off + block_size > size or block_size % 8:
            return None
        declared = u32(block_off + 4)
        if 16 + declared * 8 != block_size:
            return None
        descs.append((tag, block_off, block_size, declared, zero,
                      u32(block_off + 8), u32(block_off + 12)))
    return descs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_nested_farc_parse.txt")
    ap.add_argument("--samples", type=int, default=12)
    args = ap.parse_args()

    entries = parse_index(Path(args.idx).read_bytes())
    farcs = [e for e in entries if True]
    binf = open(args.bin, "rb")
    lines = []
    h1_ok = h2_ok = 0
    tried = 0
    tag_counter = {}
    try:
        for tag, r, off, size in farcs:
            if size < 0x40 or size > 0x600:
                continue
            binf.seek(off)
            buf = binf.read(size)
            if buf[:4] != b"FARC":
                continue
            tried += 1
            h1 = try_h1(buf, size)
            h2 = try_h2(buf, size)
            h1_ok += h1 is not None
            h2_ok += h2 is not None
            if tried <= args.samples:
                u32 = lambda o: struct.unpack_from("<I", buf, o)[0]
                lines.append(f"== {tag}[{r}] off=0x{off:08x} size=0x{size:04x} "
                             f"header={buf[:16].hex()} version={u32(4)} w8={u32(8)} wC=0x{u32(12):x} w10=0x{u32(16):x}")
                for name, res in (("H1", h1), ("H2", h2)):
                    if res is None:
                        lines.append(f"  {name}: INVALID")
                        continue
                    lines.append(f"  {name}: OK descriptors={len(res)}")
                    for dtag, boff, bsize, declared, zero, rs, rsp in res:
                        recs = []
                        for k in range(declared):
                            base = boff + 16 + k * 8
                            recs.append((f"0x{struct.unpack_from('<I', buf, base)[0]:08x}",
                                         struct.unpack_from("<I", buf, base + 4)[0]))
                        lines.append(f"    tag={dtag} block=0x{boff:04x} size=0x{bsize:04x} count={declared} "
                                     f"zero={zero} region=0x{rs:08x} span=0x{rsp:08x} entries={recs[:4]}")
                        tag_counter[dtag] = tag_counter.get(dtag, 0) + declared
    finally:
        binf.close()

    lines.insert(1, f"nested FARC tried={tried} H1_valid={h1_ok} H2_valid={h2_ok}")
    lines.append("child tag totals over validated samples: " + ", ".join(f"{k}={v}" for k, v in sorted(tag_counter.items())))
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
