import re
import struct
from collections import Counter
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_top_category_map.txt")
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
        headers.append((int(m.group(1), 16), int(m.group(2), 16), m.group(4)))

mapped = Counter()
unmapped = 0
lines = [f"headers={len(headers)} entries={len(entries)}"]
for off, data_size, name in headers:
    candidates = [(e_off, e_size, tag, i, j) for e_off, e_size, tag, i, j in entries if e_off <= off < e_off + e_size]
    if not candidates:
        unmapped += 1
        continue
    e_off, e_size, tag, i, j = min(candidates, key=lambda x: x[1])
    mapped[tag] += 1
    if len(lines) < 120:
        lines.append(f"off=0x{off:08x} name={name} top={tag} top_index={i} entry={j} entry_off=0x{e_off:08x} entry_size={e_size}")
lines.append(f"unmapped={unmapped}")
lines.append("MAPPED_BY_TOP_TAG")
for k, v in mapped.most_common():
    lines.append(f"{k}={v}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
