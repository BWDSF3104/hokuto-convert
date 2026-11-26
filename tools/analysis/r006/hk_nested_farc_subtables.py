import struct
import pycdlib
from collections import Counter, defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_nested_farc_subtables_report.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
pair_counts = Counter()
tag_pair_counts = Counter()
tag_pair_size_mismatches = Counter()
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
                binf.seek(data_off + child_data_off)
                payload = binf.read(child_size)
                if len(payload) < 8 or payload[:4] != child_tag.encode("ascii"):
                    continue
                sub_count = struct.unpack_from("<I", payload, 4)[0]
                remaining = len(payload) - 8
                pairs = remaining // 8
                pair_counts[(child_tag, sub_count, pairs)] += 1
                tag_pair_counts[child_tag] += pairs
                if remaining % 8 != 0:
                    tag_pair_size_mismatches[child_tag] += 1
iso.close()

lines.append("SUBTABLE_SHAPES")
for (tag, sub_count, pairs), c in pair_counts.most_common(80):
    lines.append(f"{tag} count={sub_count} pairs={pairs} remaining_bytes={pairs*8} occurrences={c}")
lines.append("PAIR_SIZE_MISMATCHES")
for tag, c in tag_pair_size_mismatches.most_common(20):
    lines.append(f"{tag} {c}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
