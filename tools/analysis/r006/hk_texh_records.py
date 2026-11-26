"""TEXH payload の record 列・block 配置・CLUT / index 領域を実測して仕様化する（R006）。

検証内容:
- record 列（tag 0x00066020 = table A / tag 0x00066822 = table B）の base・stride・件数
- record field: {tag, off, off2, size, 0xffffffff, flags, rect(u16 x0,y0,x1,y1)}
- rect の格子（列数・開始位置・cell 寸法）
- block の連続配置（off_i + size_i == off_{i+1}）と最終 block の終端 == 署名位置
- block 内部: 16-byte header + 1024-byte CLUT（entry 間で同一か）+ index data（16 byte 倍数か）

使い方:
  python tools/analysis/r006/hk_texh_records.py --out scratch/hk_texh_records.txt
  対象を絞る: --entry GICH:16 --entry GIOT:3
"""

import argparse
import struct
from collections import Counter
from pathlib import Path

SIGNATURE = b"Hokuto for Atomiswave"
TABLE_A = 0x00066020
TABLE_B = 0x00066822
BLOCK_HEADER = 16
CLUT_BYTES = 1024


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


def walk_table(payload: bytes, base: int, tag: int):
    """base から stride 0x20 で tag が続く限り record を読む。"""
    recs = []
    pos = base
    while pos + 32 <= len(payload) and struct.unpack_from("<I", payload, pos)[0] == tag:
        f = struct.unpack_from("<8I", payload, pos)
        recs.append((pos, f))
        pos += 0x20
    return recs


def grid_info(recs):
    xs = sorted({f[6] & 0xFFFF for _, f in recs} | {f[7] & 0xFFFF for _, f in recs})
    ys = sorted({f[6] >> 16 for _, f in recs} | {f[7] >> 16 for _, f in recs})
    ws = sorted({f[7] - f[6] for _, f in recs})
    return xs, ys, ws


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_texh_records.txt")
    ap.add_argument("--entry", action="append", default=[])
    ap.add_argument("--show-records", type=int, default=6)
    args = ap.parse_args()

    wanted = set(args.entry)
    entries = parse_index(Path(args.idx).read_bytes())
    binf = open(args.bin, "rb")
    lines: list[str] = []
    stats = Counter()
    try:
        for tag, r, off, size in entries:
            if wanted and f"{tag}:{r}" not in wanted:
                continue
            binf.seek(off)
            payload = binf.read(size)
            if payload[:4] != b"TEXH":
                continue
            w = struct.unpack_from("<16I", payload, 0)
            count = w[11] >> 16
            sig = payload.find(SIGNATURE)
            stats["entries"] += 1
            stats["sig==w1"] += int(sig == w[1])
            stats["w4+w5==w1"] += int(w[4] + w[5] == w[1])
            table_a = walk_table(payload, 0x44, TABLE_A)
            stats["tableA_count==count"] += int(len(table_a) == count)
            # table B は table A 終端 + 0x18 から始まる（table A 終端が w9 と一致するか）
            base_b = 0x44 + 0x20 * count + 0x18
            table_b = walk_table(payload, base_b, TABLE_B)
            # table B 終端から block data 開始（w5）までの間に追加 record がある
            extra: list[tuple[int, tuple[int, ...]]] = []
            for pos in range(base_b + 0x20 * len(table_b), min(w[5], len(payload) - 32), 4):
                t = struct.unpack_from("<I", payload, pos)[0]
                if t not in (TABLE_A, TABLE_B):
                    continue
                f = struct.unpack_from("<8I", payload, pos)
                if f[4] != 0xFFFFFFFF or f[1] + f[3] > size:
                    continue
                extra.append((pos, f))
            stats["w9==tableA_end"] += int(w[9] == 0x44 + 0x20 * count)
            stats["w10==tableB_end"] += int(w[10] == base_b + 0x20 * len(table_b))
            stats["w5==first_block_off"] += int(bool(table_a) and table_a[0][1][1] == w[5])
            blocks = sorted((f[1], f[3]) for _, f in table_a + table_b + extra)
            gaps = sum(1 for i in range(len(blocks) - 1) if blocks[i][0] + blocks[i][1] != blocks[i + 1][0])
            last_end = blocks[-1][0] + blocks[-1][1] if blocks else 0
            stats["gaps"] += gaps
            stats["blocks"] += len(blocks)
            stats["last_block_end==sig"] += int(last_end == sig)
            stats["w4==sig-w5"] += int(w[4] == sig - w[5])
            # block 内部
            clut_ref = None
            idx_mod16 = Counter()
            hdr_shapes = Counter()
            clut_same = 0
            clut_low3 = Counter()
            clut_alpha = Counter()
            for boff, bsize in blocks:
                hdr = struct.unpack_from("<8H", payload, boff)
                hdr_shapes[tuple(hdr[i] for i in (1, 2, 3, 4, 5, 7))] += 1
                clut = payload[boff + BLOCK_HEADER:boff + BLOCK_HEADER + CLUT_BYTES]
                if clut_ref is None:
                    clut_ref = clut
                elif clut == clut_ref:
                    clut_same += 1
                for i in range(0, len(clut), 4):
                    clut_low3["low3_zero"] += sum(1 for k in range(3) if clut[i + k] % 8 == 0)
                    clut_low3["color_bytes"] += 3
                    clut_alpha[clut[i + 3]] += 1
                idx_len = bsize - BLOCK_HEADER - CLUT_BYTES
                idx_mod16[idx_len % 16] += 1
                # §9C.1: u16[6] と u16[0] は index data 内 sub-stream 開始 offset の候補
                a, b = hdr[0], hdr[6]
                stats["substream_b_lt_a"] += int(b < a)
                stats["substream_a_le_idxlen"] += int(a <= idx_len)
                stats["substream_blocks"] += 1
            lines.append(f"== TEXH {tag}[{r}] off=0x{off:08x} size=0x{size:08x} count={count} "
                         f"dim=({w[12] & 0xFFFF},{w[12] >> 16}) sig=0x{sig:08x} "
                         f"w4=0x{w[4]:08x} w5=0x{w[5]:08x} w9=0x{w[9]:08x} w10=0x{w[10]:08x}")
            lines.append(f"   tableA n={len(table_a)} base=0x44  tableB n={len(table_b)} base=0x{base_b:x}"
                         f"  extra n={len(extra)} at {[hex(p) for p, _ in extra[:6]]}")
            for name, recs in (("A", table_a), ("B", table_b)):
                if not recs:
                    continue
                xs, ys, ws = grid_info(recs)
                lines.append(f"   table{name} grid: x={xs[:8]}{'...' if len(xs) > 8 else ''} "
                             f"y={ys[:8]}{'...' if len(ys) > 8 else ''} rect_w/h={ws}")
                for pos, f in recs[:args.show_records]:
                    lines.append(f"     +0x{pos:06x} off=0x{f[1]:08x} size=0x{f[3]:08x} "
                                 f"flags=0x{f[5]:08x} rect=({f[6] & 0xFFFF},{f[6] >> 16})-"
                                 f"({f[7] & 0xFFFF},{f[7] >> 16})")
            lines.append(f"   blocks={len(blocks)} gaps={gaps} last_end=0x{last_end:08x}")
            lines.append(f"   block header shapes: " + "; ".join(
                f"{h}x{c}" for h, c in hdr_shapes.most_common(4)))
            lines.append(f"   clut_identical={clut_same}/{len(blocks) - 1} "
                         f"index_len%16 dist={dict(idx_mod16)}")
            lines.append(f"   clut low3==0: {clut_low3['low3_zero']}/{clut_low3['color_bytes']} "
                         f"alpha values: {dict(sorted(clut_alpha.items()))}")
            for name, recs in (("A", table_a), ("B", table_b), ("C", extra)):
                idxlens = [f[3] - BLOCK_HEADER - CLUT_BYTES for _, f in recs]
                if idxlens:
                    lines.append(f"   index_len table{name}: n={len(idxlens)} min={min(idxlens)} "
                                 f"max={max(idxlens)} mean={sum(idxlens) // len(idxlens)}")
                ok = 0
                tot = 0
                for _, f in recs:
                    boff, bsize = f[1], f[3]
                    hdr = struct.unpack_from("<8H", payload, boff)
                    il = bsize - BLOCK_HEADER - CLUT_BYTES
                    tot += 1
                    ok += int(hdr[6] < hdr[0] <= il)
                if tot:
                    lines.append(f"   substream rule (u16[6] < u16[0] <= index_len) table{name}: {ok}/{tot}")
            lines.append("")
    finally:
        binf.close()

    lines.append("summary: " + ", ".join(f"{k}={v}" for k, v in stats.items()))
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(args.out)
    print(dict(stats))


if __name__ == "__main__":
    main()
