"""PALH entry の palette 列（u16 32 個）を全 entry で実測し、色エンコード候補を検証する（R006）。

- header word と subtable（stride 0x4C）を収集
- subtable 末尾の u16 32 個を 5:5:5:1 / 1:5:5:5 / 4:4:4:4 / u16 index として分解
- 各 5-bit フィールドの値域・単調性・上位 bit の分布を集計し、成立する候補を絞る

使い方:
  python tools/analysis/r006/hk_palh_palette_decode.py --bin scratch/extracted/hk_b.bin \
      --out scratch/hk_palh_palette_decode.txt
  例示: --show 6
"""

import argparse
import struct
from collections import Counter
from pathlib import Path

SIGNATURE = b"Hokuto for Atomiswave"
SUBTABLE_STRIDE = 0x4C
COLORS = 32


def parse_index(data: bytes):
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]
    out = []
    for i in range(u32(8)):
        off = u32(0x10 + i * 4)
        tag = data[off:off + 4].decode("ascii", "replace")
        boff = u32(off + 4)
        declared = u32(boff + 4)
        for r in range(declared):
            base = boff + 16 + r * 8
            out.append((tag, r, u32(base), u32(base + 4)))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_palh_palette_decode.txt")
    ap.add_argument("--show", type=int, default=4, help="先頭 N entry の色列を出力")
    ap.add_argument("--window", type=int, default=0x800)
    args = ap.parse_args()

    entries = parse_index(Path(args.idx).read_bytes())
    binf = open(args.bin, "rb")
    lines: list[str] = []
    stats = Counter()
    hi_bits = Counter()
    field_ranges: dict[str, list[int]] = {"f14_10": [], "f9_5": [], "f4_0": [], "f15": [], "f11_8": [], "f7_4": [], "f3_0": []}
    monotone = Counter()
    shown = 0
    try:
        for tag, r, off, size in entries:
            binf.seek(off)
            head = binf.read(min(size, args.window))
            if head[:4] != b"PALH":
                continue
            stats["entries"] += 1
            w = [struct.unpack_from("<I", head, k)[0] for k in range(0, min(len(head), 0x40), 4)]
            sig = head.find(SIGNATURE)
            stats["sig==w1"] += int(sig == w[1])
            # subtable: 0x40 以降で 0x00200101 を持つ位置を探索（stride 0x4C の連続列）
            tables = 0
            for pos in range(0x40, len(head) - SUBTABLE_STRIDE + 1, 4):
                if struct.unpack_from("<I", head, pos)[0] != 0x00200101:
                    continue
                rec = struct.unpack_from("<3I", head, pos)
                colors = struct.unpack_from("<32H", head, pos + 12)
                tables += 1
                if tables == 1 and shown < args.show:
                    shown += 1
                    lines.append(f"== PALH {tag}[{r}] off=0x{off:08x} size=0x{size:08x} sig=0x{sig:08x} "
                                 f"subtable@0x{pos:04x} running=0x{rec[2]:08x}")
                    lines.append("   colors u16: " + " ".join(f"{c:04x}" for c in colors))
                    lines.append("   5:5:5 -> " + " ".join(f"({(c >> 10) & 31},{(c >> 5) & 31},{c & 31})" for c in colors[:16]))
                    lines.append("   ramp? " + ",".join("inc" if colors[i + 1] > colors[i] else
                                                         ("eq" if colors[i + 1] == colors[i] else "dec")
                                                         for i in range(COLORS - 1)))
                for c in colors:
                    for b in range(16):
                        hi_bits[f"bit{b}"] += int((c >> b) & 1)
                    field_ranges["f14_10"].append((c >> 10) & 31)
                    field_ranges["f9_5"].append((c >> 5) & 31)
                    field_ranges["f4_0"].append(c & 31)
                    field_ranges["f15"].append(c >> 15)
                    field_ranges["f11_8"].append((c >> 8) & 15)
                    field_ranges["f7_4"].append((c >> 4) & 15)
                    field_ranges["f3_0"].append(c & 15)
                if all(c == colors[0] for c in colors):
                    monotone["constant"] += 1
                elif all(colors[i] <= colors[i + 1] for i in range(COLORS - 1)):
                    monotone["non_decreasing"] += 1
                else:
                    monotone["mixed"] += 1
                stats["subtables"] += 1
                stats["subtable_running==offset+12"] += int(rec[2] == pos + 12)
                stats["subtable_word1==0"] += int(rec[1] == 0)
                gray = [c for c in colors if ((c >> 10) & 31) == ((c >> 5) & 31) == (c & 31)]
                stats["colors_total"] += COLORS
                stats["colors_gray_555"] += len(gray)
                stats["colors_bit15_set"] += sum(1 for c in colors if c & 0x8000)
            stats["entries_with_subtable"] += int(tables > 0)
            stats["entries_no_subtable"] += int(tables == 0)
            if tables == 0:
                fw = struct.unpack_from("<I", head, 0x40)[0] if len(head) >= 0x44 else 0
                halves = (fw & 0xFFFF, fw >> 16)
                if head[0x40:0x44] == b"Hoku":
                    kind = "sig_at_0x40"
                elif all(h & 0x8000 for h in halves):
                    kind = "color_pair_at_0x40"
                else:
                    kind = "other"
                stats[f"no_subtable_{kind}"] += 1
    finally:
        binf.close()

    lines.append("")
    for k, vals in field_ranges.items():
        if not vals:
            continue
        lines.append(f"{k}: min={min(vals)} max={max(vals)} distinct={len(set(vals))} n={len(vals)}")
    lines.append("bit set counts (of all u16 colors): " + ", ".join(f"{k}={v}" for k, v in sorted(hi_bits.items())))
    lines.append("color column shape: " + ", ".join(f"{k}={v}" for k, v in monotone.most_common()))
    lines.append("summary: " + ", ".join(f"{k}={v}" for k, v in stats.items() if not k.startswith("no_subtable")))
    lines.append("entries without 0x00200101 subtable, classified by word at 0x40: "
                 + ", ".join(f"{k}={v}" for k, v in sorted(stats.items()) if k.startswith("no_subtable")))
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
