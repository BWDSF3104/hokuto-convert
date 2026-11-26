import struct
import pycdlib
from collections import Counter, defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_nested_farc_payload_magic.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

def magic_name(buf):
    if len(buf) < 4:
        return "short"
    if buf[:4] == b"FARC":
        return "FARC"
    if buf[:4] == b"PALH":
        return "PALH"
    if buf[:4] == b"TEXH":
        return "TEXH"
    if buf[:4] == b"VAGp":
        return "VAGp"
    if buf[:4] == b"SDRV":
        return "SDRV"
    if buf[:4] == b"SMLT":
        return "SMLT"
    return buf[:4].hex()

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
leaf_magic = Counter()
tag_leaf_magic = Counter()
path_samples = defaultdict(list)
visited = set()
top_samples = 0

def parse_farc_children(binf, base_off, size):
    binf.seek(base_off)
    head = binf.read(min(size, 512))
    if len(head) < 16 or head[:4] != b"FARC":
        return None
    version, child_count, skip = struct.unpack_from("<III", head, 4)
    children = []
    for c in range(child_count):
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

def traverse(binf, base_off, size, path, depth):
    if depth > 4 or (base_off, size) in visited:
        return
    visited.add((base_off, size))
    children = parse_farc_children(binf, base_off, size)
    if children is None:
        return
    for child_tag, child_data_off, child_size, child_flags in children:
        binf.seek(base_off + child_data_off)
        payload = binf.read(child_size)
        if len(payload) < 8 or payload[:4] != child_tag.encode("ascii"):
            continue
        sub_count = struct.unpack_from("<I", payload, 4)[0]
        pairs = (len(payload) - 8) // 8
        for p in range(min(pairs, 20)):
            off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
            if sz == 0:
                continue
            abs_off = base_off + off
            binf.seek(abs_off)
            head = binf.read(16)
            mg = magic_name(head)
            tag_leaf_magic[(child_tag, mg)] += 1
            leaf_magic[mg] += 1
            if mg != "FARC":
                key = (child_tag, mg)
                if len(path_samples[key]) < 5:
                    path_samples[key].append(f"depth={depth} path={'/'.join(path + [child_tag])} base=0x{base_off:08x} pair={p} off=0x{off:08x} size={sz} abs=0x{abs_off:08x}")
            elif depth < 4:
                traverse(binf, abs_off, sz, path + [child_tag], depth + 1)

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for of in ofs:
        entry_off = u32(of + 4)
        n = u32(entry_off + 4)
        table_start = entry_off + 8
        for i in range(n):
            data_off = u32(table_start + i * 8)
            size = u32(table_start + i * 8 + 4)
            binf.seek(data_off)
            head = binf.read(16)
            if head[:4] != b"FARC":
                continue
            if top_samples >= 80:
                continue
            top_samples += 1
            traverse(binf, data_off, size, [f"top{i}"], 0)

iso.close()
lines = []
lines.append("LEAF_MAGIC")
for mg, c in leaf_magic.most_common(80):
    lines.append(f"{mg} count={c}")
lines.append("TAG_LEAF_MAGIC")
for (tag, mg), c in tag_leaf_magic.most_common(120):
    lines.append(f"{tag} {mg} count={c}")
lines.append("PATH_SAMPLES")
for (tag, mg), samples in sorted(path_samples.items()):
    if mg in {"PALH", "TEXH", "VAGp", "SDRV", "SMLT"}:
        lines.append(f"TAG={tag} MAGIC={mg}")
        lines.extend(samples)
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
