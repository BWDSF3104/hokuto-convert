"""hk_i.idx (FARC version 1 index) の構造解析と全 entry 一覧出力（R006）。

確定レイアウト（scratch/extracted/data_hk_i.idx 6688 bytes で実測）:
  0x00  "FARC"
  0x04  u32 version = 1
  0x08  u32 category_count = 18
  0x0C  u32 payload_entry_total = 749
  0x10  u32[18] descriptor へのポインタ（0x70, 0x80, ... 0x180）
  0x58  "hk_b.bin" + NUL（0x58..0x6F）
  0x70  descriptor[18] = { char tag[4]; u32 block_off; u32 block_size; u32 zero }（stride 0x10）
  0x190..  category block が descriptor 順に連続配置。block = record[block_size/8]、
           record = { u32 data_offset; u32 size }（hk_b.bin 内 offset / byte size）

使い方:
  python tools/analysis/r006/hk_idx_structure.py --out scratch/hk_idx_structure.txt \
      --tsv scratch/hk_idx_entries.tsv
"""

import argparse
import struct
from pathlib import Path

HEADER_SIZE = 0x10
DESCRIPTOR_PTR_OFF = 0x10
NAME_OFF = 0x58


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--bin", default=None, help="hk_b.bin を渡すと entry 先頭 magic を照合")
    ap.add_argument("--out", default="scratch/hk_idx_structure.txt")
    ap.add_argument("--tsv", default="scratch/hk_idx_entries.tsv")
    ap.add_argument("--head", type=int, default=8)
    args = ap.parse_args()

    data = Path(args.idx).read_bytes()
    n = len(data)
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]

    lines = []
    assert data[:4] == b"FARC", "not FARC"
    version, cat_count, total_declared = u32(4), u32(8), u32(12)
    lines.append(f"header: magic=FARC version={version} category_count={cat_count} "
                 f"declared_payload_total={total_declared} index_size=0x{n:04x}")

    ptrs = [u32(DESCRIPTOR_PTR_OFF + i * 4) for i in range(cat_count)]
    name_end = data.find(b"\x00", NAME_OFF)
    bin_name = data[NAME_OFF:name_end].decode("ascii", "replace")
    lines.append(f"descriptor_ptr_table @0x{DESCRIPTOR_PTR_OFF:04x}: " + " ".join(f"0x{p:04x}" for p in ptrs))
    lines.append(f"bin_name='{bin_name}' @0x{NAME_OFF:04x} (pad to 0x70)")

    descs = []
    for i, off in enumerate(ptrs):
        tag = data[off:off + 4].decode("ascii", "replace")
        block_off, block_size, zero = u32(off + 4), u32(off + 8), u32(off + 12)
        descs.append((i, tag, off, block_off, block_size, zero))

    lines.append("descriptors:")
    for i, tag, off, block_off, block_size, zero in descs:
        lines.append(f"  [{i:2d}] desc=0x{off:04x} tag={tag} block=0x{block_off:04x} "
                     f"size=0x{block_size:04x} records={block_size // 8} zero={zero}")

    blocks = sorted(descs, key=lambda d: d[3])
    lines.append("block contiguity (by block offset):")
    prev_end = None
    for i, tag, off, block_off, block_size, _ in blocks:
        gap = "-" if prev_end is None else f"gap=0x{block_off - prev_end:04x}"
        lines.append(f"  [{i:2d}] tag={tag} block=0x{block_off:04x}..0x{block_off + block_size:04x} {gap}")
        prev_end = block_off + block_size
    lines.append(f"last block end=0x{prev_end:04x} index_size=0x{n:04x} trailing=0x{n - prev_end:04x}")

    binf = open(args.bin, "rb") if args.bin else None
    tsv = ["category_index\tcategory_tag\trecord_index\trecord_role\tdata_offset\tsize\tpayload_magic"]
    total_entries = 0
    payload_total = 0
    for i, tag, off, block_off, block_size, _ in blocks:
        declared = u32(block_off + 4)
        block_tag = data[block_off:block_off + 4].decode("ascii", "replace")
        region_start = u32(block_off + 8)
        region_span = u32(block_off + 12)
        rec_count = (block_size - 16) // 8
        expected = 16 + declared * 8
        lines.append(f"cat={i} tag={tag} block_tag={block_tag} declared_count={declared} "
                     f"records_from_size={rec_count} size_check={'OK' if expected == block_size else f'MISMATCH expected=0x{expected:04x}'} "
                     f"region=0x{region_start:08x}..0x{region_start + region_span:08x} span=0x{region_span:08x}")
        cursor = region_start
        issues = []
        align_hits = {0x800: 0, 0x1000: 0, 0x10: 0, "exact": 0, "other": 0}
        deltas = {}
        for r in range(declared):
            base = block_off + 16 + r * 8
            data_off = u32(base)
            size = u32(base + 4)
            total_entries += 1
            payload_total += size
            if data_off != cursor:
                delta = data_off - cursor
                deltas[delta] = deltas.get(delta, 0) + 1
                if data_off == (cursor + 0x7FF) & ~0x7FF:
                    align_hits[0x800] += 1
                elif data_off == (cursor + 0xFFF) & ~0xFFF:
                    align_hits[0x1000] += 1
                elif data_off == (cursor + 0xF) & ~0xF:
                    align_hits[0x10] += 1
                else:
                    align_hits["other"] += 1
                if len(issues) < 5:
                    issues.append(f"entry{r}: prev_end=0x{cursor:08x} got 0x{data_off:08x} delta=0x{delta:x}")
            else:
                align_hits["exact"] += 1
            cursor = data_off + size
            magic = ""
            if binf is not None and data_off != 0:
                binf.seek(data_off)
                magic = binf.read(args.head).hex()
            tsv.append(f"{i}\t{tag}\t{r}\tentry\t0x{data_off:08x}\t{size}\t{magic}")
        end_check = "OK" if cursor == region_start + region_span else f"END_GAP 0x{region_start + region_span - cursor:04x}"
        lines.append(f"  entries={declared} sum_size=0x{sum(u32(block_off + 16 + r * 8 + 4) for r in range(declared)):08x} "
                     f"gap_rule={align_hits} top_deltas={sorted(deltas.items(), key=lambda kv: -kv[1])[:5]} "
                     f"first_issues={issues} region_end_check={end_check}")

    if binf is not None:
        binf.close()

    lines.append(f"total_entries={total_entries} declared_payload_total={total_declared} "
                 f"match={total_entries == total_declared} sum_size_all_entries=0x{payload_total:08x}")

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    Path(args.tsv).write_text("\n".join(tsv) + "\n", encoding="utf-8")
    print(args.out)
    print(args.tsv)


if __name__ == "__main__":
    main()
