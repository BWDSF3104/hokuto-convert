import struct
import pycdlib
from collections import Counter, defaultdict
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_nested_farc_audio_magic.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

def magic_name(buf):
    if len(buf) < 4:
        return "short"
    for m in (b"FARC", b"PALH", b"TEXH", b"VAGp", b"SDRV", b"SMLT"):
        if buf[:4] == m:
            return m.decode("ascii", "replace")
    return buf[:4].hex()

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
leaf_magic = Counter()
tag_leaf_magic = Counter()
samples = defaultdict(list)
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
    global top_samples
    if depth > 6 or (base_off, size) in visited:
        return
    visited.add((base_off, size))
    children = parse_farc_children(binf, base_off, size)
    if children is None:
        return
    for child_tag, child_data_off, child_size, child_flags in children:
        binf.seek(base_off + child_data_off)
        payload = binf.read(min(child_size, 4096))
        if len(payload) < 8 or payload[:4] != child_tag.encode("ascii"):
            continue
        pairs = (len(payload) - 8) // 8
        for p in range(min(pairs, 20)):
            off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
            if sz == 0:
                continue
            abs_off = base_off + off
            binf.seek(abs_off)
            head = binf.read(16)
            mg = magic_name(head)
            leaf_magic[mg] += 1
            tag_leaf_magic[(child_tag, mg)] += 1
            if mg in {"VAGp", "SDRV", "SMLT"} and len(samples[mg]) < 8:
                samples[mg].append(f"tag={child_tag} depth={depth} path={'/'.join(path + [child_tag])} abs=0x{abs_off:08x} size={sz}")
            elif mg == "FARC" and depth < 6:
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
            if top_samples >= 500:
                continue
            top_samples += 1
            traverse(binf, data_off, size, [f"top{i}"], 0)

iso.close()
lines = []
lines.append(f"TOP_SAMPLES={top_samples}")
lines.append("LEAF_MAGIC")
for mg, c in leaf_magic.most_common(120):
    lines.append(f"{mg} count={c}")
lines.append("TAG_LEAF_MAGIC")
for (tag, mg), c in tag_leaf_magic.most_common(160):
    lines.append(f"{tag} {mg} count={c}")
lines.append("AUDIO_SAMPLES")
for mg in ("VAGp", "SDRV", "SMLT"):
    lines.append(f"MAGIC={mg}")
    lines.extend(samples[mg])
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
