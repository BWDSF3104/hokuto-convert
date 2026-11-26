import os
import struct
import pycdlib

idx_path = "scratch/extracted/data_hk_i.idx"
out_path = "scratch/hk_asset_payload_report.txt"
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

def hexdump(buf, limit=128):
    out = []
    for i in range(0, min(len(buf), limit), 16):
        chunk = buf[i:i+16]
        hexs = " ".join(f"{b:02x}" for b in chunk)
        text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        out.append(f"{i:08x}  {hexs:<48}  {text}")
    return "\n".join(out)

def parse_farc(buf, label):
    lines = [label]
    if len(buf) < 16 or buf[:4] != b"FARC":
        return ["not FARC"]
    version, count, skip = struct.unpack_from("<III", buf, 4)
    lines.append(f"FARC version={version} count={count} skip={skip}")
    for i in range(min(count, 8)):
        off = 16 + i * 4
        if off + 4 > len(buf):
            break
        child_off = struct.unpack_from("<I", buf, off)[0]
        lines.append(f"child[{i}] offset={child_off}")
    return lines

lines = []
assert data[:4] == b"FARC"
version = u32(4)
count = u32(8)
skip = u32(12)
lines.append(f"FARC version={version} count={count} skip={skip}")
ofs = [u32(16 + i * 4) for i in range(count)]
name_off = 16 + count * 4
lines.append(f"BIN_NAME={cstr(name_off)}")

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for of in ofs:
        tag = data[of:of+4].decode("ascii", "replace")
        entry_off = u32(of + 4)
        entry_size = u32(of + 8)
        n = u32(entry_off + 4)
        table_start = entry_off + 8
        lines.append(f"CAT tag={tag} count={n}")
        seen = set()
        for i in range(n):
            data_off = u32(table_start + i * 8)
            size = u32(table_start + i * 8 + 4)
            key = (data_off, size)
            if key in seen:
                continue
            seen.add(key)
            if len(seen) > 4:
                break
            binf.seek(data_off)
            head = binf.read(min(size, 256))
            lines.append(f"ENTRY tag={tag} index={i} data_off={data_off} size={size}")
            if head[:4] == b"PALH":
                magic, field1, field2 = struct.unpack_from("<4sII", head, 0)
                lines.append(f"PALH field1=0x{field1:08x} field2=0x{field2:08x}")
            elif head[:4] == b"TEXH":
                magic, field1, field2 = struct.unpack_from("<4sII", head, 0)
                lines.append(f"TEXH field1=0x{field1:08x} field2=0x{field2:08x}")
            elif head[:4] == b"FARC":
                lines.extend(parse_farc(head, "NESTED_FARC"))
            elif head[:4] == b"VAGp":
                vals = struct.unpack_from("<4sIIII", head, 0)
                lines.append(f"VAGp fields={[f'0x{v:08x}' for v in vals[1:]]}")
            elif head[:4] == b"SDRV":
                vals = struct.unpack_from("<4sII", head, 0)
                lines.append(f"SDRV fields={[f'0x{v:08x}' for v in vals[1:]]}")
            elif head[:4] == b"SMLT":
                vals = struct.unpack_from("<4sII", head, 0)
                lines.append(f"SMLT fields={[f'0x{v:08x}' for v in vals[1:]]}")
            else:
                lines.append(f"UNKNOWN magic={head[:4].hex()}")
            lines.append(hexdump(head))
iso.close()

with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print(out_path)
