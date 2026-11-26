"""hk_b.bin の全 entry payload を ISO から直接読んで分類する（R006）。

索引は `hk_idx_structure.py` と同じ確定レイアウトで読む。ISO は読み取り専用で開き、
hk_b.bin をコピーしない。

使い方:
  python tools/analysis/r006/hk_payload_survey.py --iso "D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO" \
      --out scratch/hk_payload_survey.txt --tsv scratch/hk_payload_survey.tsv
"""

import argparse
import struct
from collections import Counter, defaultdict
from pathlib import Path

import pycdlib


def parse_index(data: bytes):
    u32 = lambda o: struct.unpack_from("<I", data, o)[0]
    cat_count = u32(8)
    descs = []
    for i in range(cat_count):
        off = u32(0x10 + i * 4)
        descs.append((i, data[off:off + 4].decode("ascii", "replace"),
                      u32(off + 4), u32(off + 8)))
    entries = []
    for ci, tag, block_off, block_size in descs:
        declared = u32(block_off + 4)
        region_start = u32(block_off + 8)
        region_span = u32(block_off + 12)
        for r in range(declared):
            base = block_off + 16 + r * 8
            entries.append((ci, tag, r, u32(base), u32(base + 4), region_start, region_span))
    return entries


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--iso", default=None, help="ISO から直接読む場合（pycdlib の seek 不具合のため非推奨）")
    ap.add_argument("--bin", default="scratch/extracted/hk_b.bin", help="抽出済み hk_b.bin（tools/analysis/r006/hk_extract_bin.py で作成）")
    ap.add_argument("--idx", default="scratch/extracted/data_hk_i.idx")
    ap.add_argument("--out", default="scratch/hk_payload_survey.txt")
    ap.add_argument("--tsv", default="scratch/hk_payload_survey.tsv")
    ap.add_argument("--head", type=int, default=0x40)
    args = ap.parse_args()

    entries = parse_index(Path(args.idx).read_bytes())
    if args.iso:
        iso = pycdlib.PyCdlib()
        iso.open(args.iso)
        f = iso.open_file_from_iso(udf_path="/data/hk_b.bin")
        closer = lambda: (f.close(), iso.close())
    else:
        f = open(args.bin, "rb")
        closer = lambda: f.close()

    lines = []
    tsv = ["category_index\tcategory_tag\tentry_index\tdata_offset\tsize\tmagic\tw4\tw8\twC\tw10\tw14\tw18"]
    magic_by_cat = defaultdict(Counter)
    size_by_magic = defaultdict(list)
    field_shapes = defaultdict(Counter)

    def read_at(f, pos: int, want: int, cursor: int):
        """pycdlib の seek 不具合を避け、昇順ストリームで pos まで読み飛ばす。"""
        if pos < cursor:
            raise RuntimeError(f"non-monotonic offset 0x{pos:08x} < cursor 0x{cursor:08x}")
        gap = pos - cursor
        while gap > 0:
            chunk = f.read(min(gap, 1 << 20))
            if not chunk:
                raise RuntimeError(f"unexpected EOF skipping to 0x{pos:08x}")
            gap -= len(chunk)
            cursor += len(chunk)
        data = f.read(want)
        cursor += len(data)
        return data, cursor

    cursor = 0
    try:
        for ci, tag, r, off, size, region_start, region_span in entries:
            if args.iso:
                head, cursor = read_at(f, off, args.head, cursor)
            else:
                f.seek(off)
                head = f.read(args.head)
            magic = head[:4].decode("ascii", "replace") if all(65 <= c <= 90 for c in head[:4]) else head[:4].hex()
            words = [struct.unpack_from("<I", head, k)[0] for k in range(4, min(len(head), 0x1c), 4)]
            magic_by_cat[tag][magic] += 1
            size_by_magic[magic].append(size)
            field_shapes[magic][tuple(words[:4])] += 1
            tsv.append("\t".join([str(ci), tag, str(r), f"0x{off:08x}", str(size), magic]
                                 + [f"0x{w:08x}" for w in words[:7]]))
    finally:
        closer()

    lines.append(f"entries={len(entries)}")
    lines.append("magic by category:")
    for tag in sorted(magic_by_cat):
        lines.append(f"  {tag}: " + ", ".join(f"{m}={c}" for m, c in magic_by_cat[tag].most_common()))
    lines.append("size stats by magic:")
    for magic in sorted(size_by_magic, key=lambda m: -len(size_by_magic[m])):
        sizes = size_by_magic[magic]
        lines.append(f"  {magic}: n={len(sizes)} min=0x{min(sizes):08x} max=0x{max(sizes):08x} "
                     f"sum=0x{sum(sizes):08x} all_512_mult={all(s % 512 == 0 for s in sizes)} "
                     f"all_16_mult={all(s % 16 == 0 for s in sizes)}")
    lines.append("top header word shapes (w4,w8,wC,w10) by magic:")
    for magic in sorted(field_shapes, key=lambda m: -len(size_by_magic[m])):
        lines.append(f"  {magic}:")
        for shape, count in field_shapes[magic].most_common(6):
            lines.append("    " + " ".join(f"0x{w:08x}" for w in shape) + f"  x{count}")

    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n", encoding="utf-8")
    Path(args.tsv).write_text("\n".join(tsv) + "\n", encoding="utf-8")
    print(args.out)
    print(args.tsv)


if __name__ == "__main__":
    main()
