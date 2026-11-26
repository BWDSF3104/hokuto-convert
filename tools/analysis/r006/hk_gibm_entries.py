import struct
from pathlib import Path
from collections import Counter

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_gibm_entries.txt")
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
        if size and tag == "GIBM":
            entries.append((i, j, data_off, size))

entries.sort(key=lambda x: (x[2], x[3]))
out = [f"gibm_entries={len(entries)}"]
for i, j, data_off, size in entries:
    out.append(f"top_index={i} entry={j} off=0x{data_off:08x} size={size} end=0x{data_off+size:08x}")
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
