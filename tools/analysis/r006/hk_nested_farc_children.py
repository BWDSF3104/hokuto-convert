import struct
import pycdlib
from collections import Counter, defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_nested_farc_children_report.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
tag_counts = Counter()
tag_sizes = defaultdict(list)
tag_flags = Counter()
lines = []
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for of in ofs:
        tag = data[of:of+4].decode("ascii", "replace")
        entry_off = u32(of + 4)
        entry_size = u32(of + 8)
        n = u32(entry_off + 4)
        table_start = entry_off + 8
        for i in range(n):
            data_off = u32(table_start + i * 8)
            size = u32(table_start + i * 8 + 4)
            binf.seek(data_off)
            head = binf.read(min(size, 512))
            if len(head) < 16 or head[:4] != b"FARC":
                continue
            version, child_count, skip = struct.unpack_from("<III", head, 4)
            for c in range(child_count):
                coff = 16 + c * 4
                if coff + 4 > len(head):
                    break
                child_off = struct.unpack_from("<I", head, coff)[0]
                if child_off + 16 > len(head):
                    continue
                child_tag = head[child_off:child_off+4].decode("ascii", "replace")
                child_data_off, child_size, child_flags = struct.unpack_from("<III", head, child_off + 4)
                tag_counts[child_tag] += 1
                tag_sizes[child_tag].append(child_size)
                tag_flags[(child_tag, child_flags)] += 1
iso.close()

lines.append("NESTED_FARC_CHILD_TAGS")
for tag, c in tag_counts.most_common(50):
    sizes = tag_sizes[tag]
    lines.append(f"{tag} count={c} min_size={min(sizes)} max_size={max(sizes)} sum_size={sum(sizes)}")
lines.append("NESTED_FARC_CHILD_FLAGS")
for (tag, flags), c in tag_flags.most_common(50):
    lines.append(f"{tag} flags=0x{flags:08x} count={c}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
