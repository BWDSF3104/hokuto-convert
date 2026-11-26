import os
import struct
import pycdlib

idx_path = "scratch/extracted/data_hk_i.idx"
out_path = "scratch/hk_asset_index_report.txt"
os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)

with open(idx_path, "rb") as f:
    data = f.read()

def u32(off):
    return struct.unpack_from("<I", data, off)[0]

def cstr(off):
    end = data.find(b"\x00", off)
    if end < 0:
        end = len(data)
    return data[off:end].decode("ascii", "replace")

lines = []
assert data[:4] == b"FARC"
version = u32(4)
count = u32(8)
skip = u32(12)
lines.append(f"FARC version={version} count={count} skip={skip}")
ofs = [u32(16 + i * 4) for i in range(count)]
name_off = 16 + count * 4
bin_name = cstr(name_off)
lines.append(f"BIN_NAME={bin_name}")

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    categories = []
    for of in ofs:
        tag = data[of:of+4].decode("ascii", "replace")
        entry_off = u32(of + 4)
        entry_size = u32(of + 8)
        categories.append((tag, entry_off, entry_size))
        lines.append(f"CAT tag={tag} idx_off={of} data_off={entry_off} idx_size={entry_size}")

    for tag, entry_off, entry_size in categories:
        assert data[entry_off:entry_off+4].decode("ascii") == tag
        n = u32(entry_off + 4)
        table_start = entry_off + 8
        total = 0
        magics = {}
        samples = []
        for i in range(n):
            data_off = u32(table_start + i * 8)
            size = u32(table_start + i * 8 + 4)
            total += size
            binf.seek(data_off)
            head = binf.read(8)
            if head[:4] == b"PALH":
                ext = "pal"
            elif head[:4] == b"TEXH":
                ext = "tex"
            elif head[:8] == b"FARC\x01\x00\x00\x00":
                ext = "far"
            else:
                ext = head[:4].hex()
            magics[ext] = magics.get(ext, 0) + 1
            if len(samples) < 3:
                samples.append((i, data_off, size, head.hex()))
        lines.append(f"ENTRY tag={tag} count={n} total_size={total} magics={magics}")
        for sample in samples:
            lines.append(f"  sample tag={tag} index={sample[0]} data_off={sample[1]} size={sample[2]} head={sample[3]}")
iso.close()

with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print(out_path)
