import struct
import pycdlib
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_nested_farc_data_samples.txt")
data = idx_path.read_bytes()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

def hexdump(buf, limit=128):
    out = []
    for i in range(0, min(len(buf), limit), 16):
        chunk = buf[i:i+16]
        hexs = " ".join(f"{b:02x}" for b in chunk)
        text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        out.append(f"{i:08x}  {hexs:<48}  {text}")
    return "\n".join(out)

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]
wanted = {"GIRP", "GIRT", "GIRA", "GIDC", "GIDS", "GIDK", "GISE", "GISV", "GIPS", "GIEC"}
seen = set()
lines = []
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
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
                if child_tag not in wanted:
                    continue
                binf.seek(data_off + child_data_off)
                payload = binf.read(child_size)
                if len(payload) < 8 or payload[:4] != child_tag.encode("ascii"):
                    continue
                sub_count = struct.unpack_from("<I", payload, 4)[0]
                pairs = (len(payload) - 8) // 8
                for p in range(pairs):
                    off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
                    if sz == 0:
                        continue
                    key = (child_tag, data_off + off, sz)
                    if key in seen or len(seen) >= 20:
                        continue
                    seen.add(key)
                    binf.seek(data_off + off)
                    body = binf.read(min(sz, 128))
                    lines.append(f"TAG={child_tag} parent_data_off={data_off} pair={p} offset=0x{off:08x} size={sz} sub_count={sub_count}")
                    lines.append(hexdump(body))
iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
