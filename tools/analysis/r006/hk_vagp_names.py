import struct
import pycdlib
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_vagp_names.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
visited = set()
names = []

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
            if head[:4] == b"VAGp":
                binf.seek(abs_off)
                hdr = binf.read(64)
                name = hdr[0x20:0x40].split(b"\0", 1)[0].decode("ascii", "replace")
                fields = [struct.unpack_from("<I", hdr, i)[0] for i in range(0, 16, 4)]
                names.append((name, abs_off, sz, "/".join(path + [child_tag]), fields))
            elif head[:4] == b"FARC" and depth < 6:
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
            traverse(binf, data_off, size, [f"top{i}"], 0)

iso.close()
lines = []
seen = set()
for name, abs_off, sz, path, fields in names:
    key = (name, abs_off, sz)
    if key in seen:
        continue
    seen.add(key)
    lines.append(f"name={name} abs=0x{abs_off:08x} size={sz} path={path}")
    lines.append("fields=" + " ".join(f"0x{v:08x}" for v in fields))
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
