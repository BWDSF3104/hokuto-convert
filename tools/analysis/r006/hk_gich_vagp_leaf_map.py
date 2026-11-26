import re
import struct
import bisect
import pycdlib
from collections import Counter
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
scan_path = Path("scratch/hk_scan_vagp_all.txt")
out_path = Path("scratch/hk_gich_vagp_leaf_map.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
gich_entries = []
for i in range(count):
    of = u32(16 + i * 4)
    entry_off = u32(of + 4)
    n = u32(entry_off + 4)
    tag = data[entry_off:entry_off + 4].decode("ascii", "replace")
    if tag != "GICH":
        continue
    table_start = entry_off + 8
    for j in range(n):
        data_off = u32(table_start + j * 8)
        size = u32(table_start + j * 8 + 4)
        if size:
            gich_entries.append((i, j, data_off, size))

headers = []
for line in scan_path.read_text(encoding="utf-8").splitlines()[1:]:
    m = re.match(r"off=0x([0-9a-f]+) data_size=0x([0-9a-f]+) sample_rate=(\d+) name=(.*)", line)
    if m:
        headers.append((int(m.group(1), 16), m.group(4)))
headers.sort()
header_offsets = [h[0] for h in headers]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
visited = set()
leaves = []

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

def traverse(binf, base_off, size, depth):
    if depth > 6 or (base_off, size) in visited:
        return
    visited.add((base_off, size))
    children = parse_farc_children(binf, base_off, size)
    if children is None:
        return
    for child_tag, child_data_off, child_size, child_flags in children:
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
            magic_hex = head[:4].hex()
            leaves.append((abs_off, sz, child_tag, magic_hex))
            if magic_hex == "46415243" and depth < 6:
                traverse(binf, abs_off, sz, depth + 1)

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for i, j, data_off, size in gich_entries:
        traverse(binf, data_off, size, 0)

leaves.sort(key=lambda x: (x[0], x[1]))
mapped = Counter()
unmapped = 0
examples = []
for off, name in headers:
    idx = bisect.bisect_left(leaves, (off, 0))
    candidates = []
    for k in range(max(0, idx - 20), min(len(leaves), idx + 200)):
        abs_off, sz, tag, magic_hex = leaves[k]
        if abs_off <= off < abs_off + sz:
            candidates.append((sz, tag, magic_hex, abs_off))
    if not candidates:
        unmapped += 1
        continue
    sz, tag, magic_hex, abs_off = min(candidates)
    mapped[f"{tag}:{magic_hex}"] += 1
    if len(examples) < 40:
        examples.append(f"off=0x{off:08x} name={name} leaf=0x{abs_off:08x}/{sz} tag={tag} magic={magic_hex}")

lines = [f"gich_entries={len(gich_entries)} visited={len(visited)} leaves={len(leaves)} headers={len(headers)} unmapped={unmapped}"]
lines.extend(examples)
lines.append("MAPPED_BY_LEAF_TAG_MAGIC")
for k, v in mapped.most_common(60):
    lines.append(f"{k}={v}")
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
