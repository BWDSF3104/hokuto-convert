import struct
import pycdlib
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_vagp_all_assets.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
visited = set()
leaf_seen = set()
lines = []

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

def scan_vagp(binf, abs_off, size, path):
    if (abs_off, size) in leaf_seen:
        return
    leaf_seen.add((abs_off, size))
    read_size = min(size, 8 * 1024 * 1024)
    binf.seek(abs_off)
    body = binf.read(read_size)
    headers = []
    for off in range(0, len(body) - 63, 16):
        if body[off:off + 4] == b"VAGp":
            hdr = body[off:off + 64]
            version = struct.unpack_from(">I", hdr, 0x04)[0]
            data_size = struct.unpack_from(">I", hdr, 0x0C)[0]
            sample_rate = struct.unpack_from(">I", hdr, 0x10)[0]
            name = hdr[0x20:0x40].split(b"\0", 1)[0].decode("ascii", "replace")
            headers.append((off, version, data_size, sample_rate, name))
    lines.append(f"asset abs=0x{abs_off:08x} size={size} path={path} headers={len(headers)}")
    for off, version, data_size, sample_rate, name in headers:
        lines.append(f"  header off=0x{off:08x} version={version} data_size=0x{data_size:08x} sample_rate={sample_rate} name={name}")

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
                scan_vagp(binf, abs_off, sz, "/".join(path + [child_tag]))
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
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
