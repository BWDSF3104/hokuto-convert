import re
import struct
from collections import Counter, defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_prefix_by_category.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
entries = []
for i in range(count):
    of = u32(16 + i * 4)
    entry_off = u32(of + 4)
    n = u32(entry_off + 4)
    tag = data[entry_off:entry_off + 4].decode("ascii", "replace")
    table_start = entry_off + 8
    for j in range(n):
        data_off = u32(table_start + j * 8)
        size = u32(table_start + j * 8 + 4)
        if size:
            entries.append((data_off, size, tag, i, j))
entries.sort(key=lambda x: (x[0], x[1]))

headers = []
for line in scan_path.read_text(encoding="utf-8").splitlines()[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), m.group(4)))

def prefix(name):
    stem = name.split(".", 1)[0]
    parts = stem.split("_")
    if len(parts) >= 2:
        return "_".join(parts[:2])
    return stem

by_cat = defaultdict(Counter)
by_cat_entry = defaultdict(Counter)
for off, name in headers:
    candidates = [(e_off, e_size, tag, i, j) for e_off, e_size, tag, i, j in entries if e_off <= off < e_off + e_size]
    if not candidates:
        by_cat["UNMAPPED"][prefix(name)] += 1
        continue
    e_off, e_size, tag, i, j = min(candidates, key=lambda x: x[1])
    by_cat[tag][prefix(name)] += 1
    by_cat_entry[f"{tag}:{i}:{j}:0x{e_off:08x}/{e_size}"][prefix(name)] += 1

lines = [f"headers={len(headers)} entries={len(entries)}"]
for tag in sorted(by_cat):
    lines.append(f"PREFIX {tag}")
    for k, v in by_cat[tag].most_common(80):
        lines.append(f"  {k}={v}")
lines.append("TOP_ENTRY_COUNTS")
for k, c in sorted(by_cat_entry.items(), key=lambda x: sum(x[1].values()), reverse=True)[:60]:
    lines.append(f"{k} total={sum(c.values())} prefixes={dict(c.most_common(12))}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
