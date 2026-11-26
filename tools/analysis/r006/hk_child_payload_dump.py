"""nested FARC child payload（GIRP / GIRT / GIRA / GIDC）の実体先頭を吸い出して解析する（R006）。

child offset は親カテゴリ領域開始からの相対（`hk-idx-container-layout.md` §7 で確定済み）。
したがって absolute = parent_region_start + child_region_start。

使い方:
  python tools/analysis/r006/hk_child_payload_dump.py --bin scratch/extracted/hk_b.bin \
      --out scratch/hk_child_payload_dump.txt --samples 6 --bytes 96
"""

import argparse
import struct
from collections import Counter
from pathlib import Path


def parse_index(data: bytes):
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]
    cats = []
    for i in range(u32(8)):
        off = u32(0x10 + i * 4)
        tag = data[off:off + 4].decode("ascii", "replace")
        boff = u32(off + 4)
        declared = u32(boff + 4)
        cats.append((tag, u32(boff + 8), [(u32(boff + 16 + r * 8), u32(boff + 16 + r * 8 + 4)) for r in range(declared)]))
    return cats


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_child_payload_dump.txt")
    ap.add_argument("--samples", type=int, default=6)
    ap.add_argument("--bytes", type=int, default=96)
    args = ap.parse_args()

    cats = parse_index(Path(args.idx).read_bytes())
    binf = open(args.bin, "rb")
    lines = []
    tag_sizes = {}
    girp_patterns = Counter()
    try:
        shown = 0
        for ctag, region_start, entries in cats:
            for ei, (off, size) in enumerate(entries):
                if size < 0x40 or size > 0x600:
                    continue
                binf.seek(off)
                head = binf.read(min(size, 0x400))
                if head[:4] != b"FARC":
                    continue
                count = struct.unpack_from("<I", head, 8)[0]
                if count == 0 or count > 64:
                    continue
                children = []
                for d in range(count):
                    desc = struct.unpack_from("<I", head, 0x10 + d * 4)[0]
                    if desc + 16 > len(head):
                        continue
                    ctag = head[desc:desc + 4].decode("ascii", "replace")
                    block = struct.unpack_from("<I", head, desc + 4)[0]
                    if block + 16 > len(head):
                        continue
                    declared = struct.unpack_from("<I", head, block + 4)[0]
                    crs = struct.unpack_from("<I", head, block + 8)[0]
                    cspan = struct.unpack_from("<I", head, block + 12)[0]
                    children.append((ctag, crs, cspan, declared))
                    tag_sizes.setdefault(ctag, []).append((crs, cspan, declared))
                if shown >= args.samples:
                    continue
                shown += 1
                lines.append(f"== nested FARC {ctag}[{ei}] @0x{off:08x} size=0x{size:04x} "
                             f"parent_region=0x{region_start:08x} children={len(children)}")
                for ctag2, crs, cspan, declared in children:
                    abs_off = region_start + crs
                    binf.seek(abs_off)
                    data = binf.read(min(cspan, args.bytes))
                    hexs = " ".join(f"{b:02x}" for b in data[:48])
                    u16 = " ".join(f"{v:5d}" for v in struct.unpack(f"<{len(data)//2}H", data[:len(data) - len(data) % 2]))
                    lines.append(f"  child={ctag2} rel=0x{crs:08x} abs=0x{abs_off:08x} span=0x{cspan:08x} count={declared}")
                    lines.append(f"    hex: {hexs}")
                    lines.append(f"    u16: {u16[:220]}")
                    if ctag2 == "GIRP":
                        girp_patterns[(len(data), tuple(data[:8]))] += 1
    finally:
        binf.close()

    lines.append("")
    lines.append("child tag size stats:")
    for tag in sorted(tag_sizes):
        spans = [s for _, s, _ in tag_sizes[tag]]
        counts = [c for _, _, c in tag_sizes[tag]]
        lines.append(f"  {tag}: n={len(spans)} span_min=0x{min(spans):08x} span_max=0x{max(spans):08x} "
                     f"count_values={sorted(set(counts))[:8]}")
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)


if __name__ == "__main__":
    main()
