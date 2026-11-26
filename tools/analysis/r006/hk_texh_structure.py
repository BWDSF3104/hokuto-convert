"""TEXH entry の内部構造を実測する（R006）。

header word の関係（w1 = 署名位置 / w4 + w5 = w1 / w9 = 68 + 32 * count / w10 + 68 = w5）を検証し、
payload 内の u32 列（stride 候補 0x20 / 0x158）と主要 offset 周辺の byte 列を出力する。

使い方:
  python tools/analysis/r006/hk_texh_structure.py --bin scratch/extracted/hk_b.bin \
      --out scratch/hk_texh_structure.txt
  対象を絞る: --entry GICH:16 --entry GIOT:3
"""

import argparse
import struct
from pathlib import Path

SIGNATURE = b"Hokuto for Atomiswave"
STRIDES = (0x20, 0x158)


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


def hexdump(data: bytes, base: int, limit: int = 0x100) -> list[str]:
    lines = []
    end = min(len(data), base + limit)
    for off in range(base, end, 16):
        chunk = data[off:off + 16]
        hexs = " ".join(f"{b:02x}" for b in chunk)
        text = "".join(chr(b) if 0x20 <= b < 0x7F else "." for b in chunk)
        lines.append(f"    {off:08x}  {hexs:<47}  {text}")
    return lines


def u32_rows(data: bytes, base: int, count: int, stride: int, cols: int) -> list[str]:
    lines = []
    for i in range(count):
        off = base + i * stride
        if off + cols * 4 > len(data):
            break
        vals = [struct.unpack_from("<I", data, off + c * 4)[0] for c in range(cols)]
        lines.append(f"    [{i:3d}] +0x{off:06x}  " + " ".join(f"0x{v:08x}" for v in vals))
    return lines


def find_columns(data: bytes, stride: int, limit: int) -> list[tuple[int, int]]:
    """stride 刻みで単調増加する u32 列の開始位置と長さを求める。"""
    found = []
    for base in range(0x40, min(len(data) - 4, limit)):
        run = 1
        prev = struct.unpack_from("<I", data, base)[0]
        off = base + stride
        while off + 4 <= len(data):
            v = struct.unpack_from("<I", data, off)[0]
            if v <= prev or v >= len(data):
                break
            run += 1
            prev = v
            off += stride
        if run >= 4:
            found.append((base, run))
    return found


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_texh_structure.txt")
    ap.add_argument("--entry", action="append", default=[], help="GICH:16 形式で対象を限定")
    ap.add_argument("--scan-limit", type=int, default=0x4000)
    args = ap.parse_args()

    entries = [e for e in parse_index(Path(args.idx).read_bytes()) if e[0] != ""]
    wanted = {e for e in args.entry}
    binf = open(args.bin, "rb")
    lines: list[str] = []
    rules = {"sig==w1": 0, "w4+w5==w1": 0, "w9==68+32*count": 0, "w10+68==w5": 0, "total": 0}
    try:
        for tag, r, off, size in entries:
            if wanted and f"{tag}:{r}" not in wanted:
                continue
            binf.seek(off)
            payload = binf.read(size)
            if payload[:4] != b"TEXH":
                continue
            rules["total"] += 1
            w = [struct.unpack_from("<I", payload, k)[0] for k in range(0, 0x40, 4)]
            count = w[11] >> 16
            dim_lo = w[12] & 0xFFFF
            dim_hi = w[12] >> 16
            sig = payload.find(SIGNATURE)
            rules["sig==w1"] += int(sig == w[1])
            rules["w4+w5==w1"] += int(w[4] + w[5] == w[1])
            rules["w9==68+32*count"] += int(w[9] == 68 + 32 * count)
            rules["w10+68==w5"] += int(w[10] + 68 == w[5])
            lines.append(f"== TEXH {tag}[{r}] off=0x{off:08x} size=0x{size:08x} count={count} "
                         f"dim=({dim_lo},{dim_hi}) sig_off=0x{sig:08x} w1=0x{w[1]:08x} "
                         f"w4=0x{w[4]:08x} w5=0x{w[5]:08x} w9=0x{w[9]:08x} w10=0x{w[10]:08x} "
                         f"tail_after_sig=0x{size - sig:08x}")
            lines.append(f"   w6=0x{w[6]:08x} w7=0x{w[7]:08x} w8=0x{w[8]:08x} w13=0x{w[13]:08x} "
                         f"w14=0x{w[14]:08x} w15=0x{w[15]:08x}")
            lines.append("   records @0x44 stride 0x20:")
            lines.extend(u32_rows(payload, 0x44, min(count, 8), 0x20, 8))
            lines.append(f"   window around w10 (0x{w[10]:08x}):")
            lines.extend(hexdump(payload, max(0x40, w[10] - 0x40), 0x100))
            lines.append(f"   window around w4 (0x{w[4]:08x}):")
            lines.extend(hexdump(payload, max(0x40, w[4] - 0x40), 0x100))
            lines.append(f"   window around w1 (0x{w[1]:08x}):")
            lines.extend(hexdump(payload, max(0x40, w[1] - 0x40), 0x100))
            for stride in STRIDES:
                cols = find_columns(payload[:args.scan_limit], stride, args.scan_limit)
                if cols:
                    lines.append(f"   increasing u32 columns stride=0x{stride:x} (first 8): "
                                 + ", ".join(f"base=0x{b:x} len={n}" for b, n in cols[:8]))
            lines.append("")
    finally:
        binf.close()

    lines.append("rule hits: " + ", ".join(f"{k}={v}" for k, v in rules.items()))
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)
    print("rules:", rules)


if __name__ == "__main__":
    main()
