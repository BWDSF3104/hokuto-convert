import struct
import pycdlib
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_palh_texh_samples.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

def hexdump(buf, limit=256):
    out = []
    for i in range(0, min(len(buf), limit), 16):
        chunk = buf[i:i + 16]
        hexs = " ".join(f"{b:02x}" for b in chunk)
        text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        out.append(f"{i:08x}  {hexs:<48}  {text}")
    return "\n".join(out)

def fields(buf, count=12):
    vals = []
    for i in range(0, min(len(buf), count * 4), 4):
        vals.append(f"0x{struct.unpack_from('<I', buf, i)[0]:08x}")
    return vals

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
samples = []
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
            if head[:4] in {b"PALH", b"TEXH"}:
                if len(samples) < 16:
                    binf.seek(abs_off)
                    body = binf.read(min(sz, 256))
                    samples.append((child_tag, head[:4].decode("ascii", "replace"), abs_off, sz, path + [child_tag], p, off, body))
            elif head[:4] == b"FARC" and depth < 4:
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
            if top_samples >= 120:
                continue
            top_samples += 1
            traverse(binf, data_off, size, [f"top{i}"], 0)
            if len(samples) >= 16:
                break
        if len(samples) >= 16:
            break

iso.close()
lines = []
for tag, magic, abs_off, sz, path, pair, off, body in samples:
    lines.append(f"TAG={tag} MAGIC={magic} abs=0x{abs_off:08x} size={sz} pair={pair} off=0x{off:08x} path={'/'.join(path)}")
    lines.append(f"fields={fields(body, 12)}")
    lines.append(hexdump(body, 256))
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
