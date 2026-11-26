"""PALH / TEXH leaf header の field 構造を全 entry で検証する（R006）。

- 全 PALH / TEXH entry の header word と署名文字列位置を収集
- TEXH について payload size と整合する (width, height, bits/pixel) 候補を列挙
  （PS2 GS の PSM 相当: 32/24/16/15/8/4/2 bits。行は 2048 byte 単位でパディングしうる）

使い方:
  python tools/analysis/r006/hk_palh_texh_fields.py --bin scratch/extracted/hk_b.bin \
      --out scratch/hk_palh_texh_fields.txt
"""

import argparse
import struct
from collections import Counter
from pathlib import Path

SIGNATURE = b"Hokuto for Atomiswave"
PSM_BITS = {0: 32, 1: 24, 2: 16, 3: 15, 4: 8, 5: 4, 6: 2}


def parse_index(data: bytes):
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]
    out = []
    for i in range(u32(8)):
        off = u32(0x10 + i * 4)
        tag = data[off:off + 4].decode("ascii", "replace")
        boff = u32(off + 4)
        declared = u32(boff + 4)
        region_start = u32(boff + 8)
        for r in range(declared):
            base = boff + 16 + r * 8
            out.append((tag, r, u32(base), u32(base + 4), region_start))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_palh_texh_fields.txt")
    ap.add_argument("--max-dims", type=int, default=1024)
    ap.add_argument("--window", type=int, default=0x400)
    args = ap.parse_args()

    entries = parse_index(Path(args.idx).read_bytes())
    binf = open(args.bin, "rb")
    lines = []
    shapes = Counter()
    sig_offsets = Counter()
    rule_sig_eq_w1 = Counter()
    texh_dims = Counter()
    texh_no_fit = []
    try:
        for tag, r, off, size, region_start in entries:
            binf.seek(off)
            head = binf.read(min(size, args.window))
            magic = head[:4]
            if magic not in (b"PALH", b"TEXH"):
                continue
            words = [struct.unpack_from("<I", head, k)[0] for k in range(0, min(len(head), 0x40), 4)]
            sig = head.find(SIGNATURE)
            sig_offsets[sig] += 1
            rule_sig_eq_w1["sig==w1" if sig == words[1] else ("sig_absent" if sig < 0 else "sig!=w1")] += 1
            lines.append(f"{magic.decode()} {tag}[{r}] off=0x{off:08x} size=0x{size:08x} sig_off={sig} "
                         + " ".join(f"0x{w:08x}" for w in words[:12]))
            shapes[(magic, tuple(words[1:5]))] += 1
            if magic == b"TEXH":
                fits = []
                for bits in PSM_BITS.values():
                    for w in (64, 128, 256, 512, 1024, 2048):
                        if w > args.max_dims * 4:
                            continue
                        rem = size * 8
                        if rem % (w * bits):
                            continue
                        h = rem // (w * bits)
                        if 1 <= h <= 4096:
                            fits.append((w, h, bits))
                if fits:
                    for f in fits[:8]:
                        texh_dims[f] += 1
                else:
                    texh_no_fit.append((tag, r, off, size))
    finally:
        binf.close()

    lines.append("")
    lines.append("PALH/TEXH signature placement rule (window=" + hex(args.window) + "): "
                 + ", ".join(f"{k}={v}" for k, v in rule_sig_eq_w1.most_common()))
    lines.append("signature offset distribution: " + ", ".join(f"{k}={v}" for k, v in sig_offsets.most_common()))
    lines.append("top (magic, w1..w4) shapes:")
    for (magic, shape), count in shapes.most_common(12):
        lines.append(f"  {magic.decode()} " + " ".join(f"0x{w:08x}" for w in shape) + f"  x{count}")
    lines.append("TEXH size-consistent (width, height, bits) candidates:")
    for (w, h, bits), count in texh_dims.most_common(15):
        lines.append(f"  w={w} h={h} bits={bits} x{count}")
    lines.append(f"TEXH with no exact size fit: {len(texh_no_fit)}")
    for t in texh_no_fit[:10]:
        lines.append(f"  {t[0]}[{t[1]}] off=0x{t[2]:08x} size=0x{t[3]:08x}")

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
