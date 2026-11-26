import struct
import pycdlib
from collections import Counter, defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_audio_category_tags.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
targets = {"GICH", "GIVC", "GISE"}
entries = []
for i in range(count):
    of = u32(16 + i * 4)
    entry_off = u32(of + 4)
    n = u32(entry_off + 4)
    tag = data[entry_off:entry_off + 4].decode("ascii", "replace")
    if tag not in targets:
        continue
    table_start = entry_off + 8
    for j in range(n):
        data_off = u32(table_start + j * 8)
        size = u32(table_start + j * 8 + 4)
        if size:
            entries.append((tag, i, j, data_off, size))

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
visited = set()
child_counts = defaultdict(Counter)
leaf_counts = defaultdict(Counter)

def parse_farc_children(binf, base_off, size):
    binf.seek(base_off)
    head = binf.read(min(size, 512))
    if len(head) < 16 or head[:4] != b"FARC":
        return None
    version, child_count, skip = struct.unpack_from("<III", head, 4)
    children = []
    for c in range(min(child_count, 1000)):
        coff = 16 + c * 4
        if coff + 4 > len(head):
            break
        child_off = struct.unpack_from("<I", head, coff)[0]
        if child_off + 16 > len(head):
            continue
        child_tag = head[child_off:child_off + 4].decode("ascii", "replace")
        child_data_off, child_size, child_flags = struct.unpack_from("<III", head, child_off + 4)
        children.append((child_tag, child_data_off, child_size, child_flags))
    return children

def traverse(binf, top_tag, base_off, size, depth):
    if depth > 5 or (base_off, size) in visited:
        return
    visited.add((base_off, size))
    children = parse_farc_children(binf, base_off, size)
    if children is None:
        return
    for child_tag, child_data_off, child_size, child_flags in children:
        child_counts[top_tag][child_tag] += 1
        binf.seek(base_off + child_data_off)
        payload = binf.read(min(child_size, 80000))
        if len(payload) < 8 or payload[:4] != child_tag.encode("ascii"):
            continue
        pairs = (len(payload) - 8) // 8
        for p in range(min(pairs, 10000)):
            off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
            if sz == 0:
                continue
            abs_off = base_off + off
            binf.seek(abs_off)
            head = binf.read(16)
            magic = head[:4].decode("ascii", "replace")
            leaf_counts[top_tag][f"{child_tag}:{magic}"] += 1
            if magic == "FARC" and depth < 5:
                traverse(binf, top_tag, abs_off, sz, depth + 1)

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for top_tag, i, j, data_off, size in entries:
        traverse(binf, top_tag, data_off, size, 0)

lines = [f"entries={len(entries)} visited={len(visited)}"]
for tag in sorted(child_counts):
    lines.append(f"CHILD_TAGS {tag}")
    for k, v in child_counts[tag].most_common(30):
        lines.append(f"  {k}={v}")
for tag in sorted(leaf_counts):
    lines.append(f"LEAF_TAGS {tag}")
    for k, v in leaf_counts[tag].most_common(40):
        lines.append(f"  {k}={v}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
