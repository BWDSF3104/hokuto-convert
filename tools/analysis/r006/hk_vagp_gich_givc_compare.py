import re
import struct
from collections import defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_vagp_gich_givc_compare.txt")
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

by_entry = defaultdict(set)
for off, data_size, name in headers:
    candidates = [(e_off, e_size, tag, i, j) for e_off, e_size, tag, i, j in entries if e_off <= off < e_off + e_size]
    if not candidates:
        continue
    e_off, e_size, tag, i, j = min(candidates, key=lambda x: x[1])
    by_entry[(tag, i, j, e_off, e_size)].add((name, data_size))

gich = defaultdict(set)
givc = defaultdict(set)
for key, samples in by_entry.items():
    tag, i, j, e_off, e_size = key
    if tag == "GICH":
        gich[e_size].update(samples)
    elif tag == "GIVC":
        givc[e_size].update(samples)

lines = [f"headers={len(headers)} entries={len(entries)}"]
for size in sorted(set(gich) & set(givc), reverse=True):
    a = gich[size]
    b = givc[size]
    inter = a & b
    lines.append(f"size={size} GICH={len(a)} GIVC={len(b)} intersection={len(inter)} gich_only={len(a-b)} givc_only={len(b-a)}")
    for name, data_size in sorted(a - b)[:10]:
        lines.append(f"  GICH_ONLY {name} data_size=0x{data_size:08x}")
    for name, data_size in sorted(b - a)[:10]:
        lines.append(f"  GIVC_ONLY {name} data_size=0x{data_size:08x}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
