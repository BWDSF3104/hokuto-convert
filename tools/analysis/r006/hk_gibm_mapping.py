import struct
from pathlib import Path

elf_path = Path("scratch/extracted/SLPM_666.60")
idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_gibm_mapping.txt")
elf = elf_path.read_bytes()
idx = idx_path.read_bytes()

def u32_at(buf, off):
    return struct.unpack_from("<I", buf, off)[0]

table_off = 0x001e3f10
table = []
for i in range(25):
    off = table_off + i * 16
    idx16, asset_id = struct.unpack_from("<HH", elf, off)
    tag = elf[off + 4:off + 8].decode("ascii", "replace")
    sub = struct.unpack_from("<H", elf, off + 8)[0]
    zero = struct.unpack_from("<H", elf, off + 10)[0]
    count = struct.unpack_from("<I", elf, off + 12)[0]
    table.append((idx16, asset_id, tag, sub, zero, count, off))

def idx_u32(off):
    return struct.unpack_from("<I", idx, off)[0]

assert idx[:4] == b"FARC"
top_count = idx_u32(8)
index_entries = []
for i in range(top_count):
    of = idx_u32(16 + i * 4)
    entry_off = idx_u32(of + 4)
    n = idx_u32(entry_off + 4)
    tag = idx[entry_off:entry_off + 4].decode("ascii", "replace")
    if tag != "GIBM":
        continue
    table_start = entry_off + 8
    for j in range(n):
        data_off = idx_u32(table_start + j * 8)
        size = idx_u32(table_start + j * 8 + 4)
        index_entries.append((i, j, data_off, size))

index_entries.sort(key=lambda x: (x[1], x[2], x[3]))
unique_order = []
seen = set()
for _, asset_id, *_ in table:
    if asset_id not in seen:
        seen.add(asset_id)
        unique_order.append(asset_id)

out = []
out.append(f"table_entries={len(table)} unique_ids={len(unique_order)} index_entries={len(index_entries)}")
out.append("table:")
for idx16, asset_id, tag, sub, zero, count, off in table:
    out.append(f"  off=0x{off:08x} idx={idx16} id=0x{asset_id:04x} tag={tag} sub=0x{sub:04x} zero={zero} count={count}")
out.append("unique_first_occurrence:")
for i, asset_id in enumerate(unique_order):
    out.append(f"  {i} id=0x{asset_id:04x}")
out.append("index_entries_by_offset:")
for i, j, data_off, size in index_entries:
    out.append(f"  top={i} entry={j} off=0x{data_off:08x} size={size}")
out.append("hypothesis: unique_first_occurrence maps to index_entries_by_offset in order")
for i, asset_id in enumerate(unique_order):
    if i < len(index_entries):
        top, entry, data_off, size = index_entries[i]
        out.append(f"  id=0x{asset_id:04x} -> top={top} entry={entry} off=0x{data_off:08x} size={size}")

out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
