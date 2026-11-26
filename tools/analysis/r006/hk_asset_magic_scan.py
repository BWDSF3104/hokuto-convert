import struct
import pycdlib
from collections import Counter
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_asset_magic_scan_report.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
magic_counts = Counter()
nested_tags = Counter()
nested_counts = Counter()
entry_total = 0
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
            entry_total += 1
            binf.seek(data_off)
            head = binf.read(min(size, 256))
            magic = head[:4].decode("ascii", "replace") if len(head) >= 4 else ""
            magic_counts[magic] += 1
            if magic == "FARC" and len(head) >= 16:
                version, child_count, skip = struct.unpack_from("<III", head, 4)
                nested_counts[(version, child_count, skip)] += 1
                for c in range(child_count):
                    coff = 16 + c * 4
                    if coff + 4 > len(head):
                        break
                    child_off = struct.unpack_from("<I", head, coff)[0]
                    if child_off + 4 > len(head):
                        continue
                    child_tag = head[child_off:child_off+4].decode("ascii", "replace")
                    nested_tags[child_tag] += 1
iso.close()

lines.append(f"ENTRY_TOTAL={entry_total}")
lines.append("MAGIC_COUNTS")
for magic, c in magic_counts.most_common(50):
    lines.append(f"{magic} {c}")
lines.append("NESTED_FARC_CHILD_TAGS")
for tag, c in nested_tags.most_common(50):
    lines.append(f"{tag} {c}")
lines.append("NESTED_FARC_HEADER_SHAPES")
for shape, c in nested_counts.most_common(30):
    lines.append(f"version={shape[0]} count={shape[1]} skip={shape[2]} {c}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
print(f"ENTRY_TOTAL={entry_total}")
