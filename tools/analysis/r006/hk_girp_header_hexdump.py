import struct
import pycdlib
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_girp_header_hexdump.txt")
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

assert data[:4] == b"FARC"
count = u32(8)
ofs = [u32(16 + i * 4) for i in range(count)]

iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
lines = []
samples = 0

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for of in ofs:
        entry_off = u32(of + 4)
        n = u32(entry_off + 4)
        table_start = entry_off + 8
        for i in range(n):
            data_off = u32(table_start + i * 8)
            parent_entry_size = u32(table_start + i * 8 + 4)
            binf.seek(data_off)
            head = binf.read(min(parent_entry_size, 512))
            if len(head) < 16 or head[:4] != b"FARC":
                continue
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
            if not any(t == "GIRP" for t, *_ in children):
                continue
            if samples >= 12:
                continue
            samples += 1
            lines.append(f"=== parent_data_off={data_off} parent_entry_size={parent_entry_size} version={version} child_count={child_count} skip={skip}")
            for child_tag, child_data_off, child_size, child_flags in children:
                lines.append(f"child {child_tag} data_off=0x{child_data_off:08x} size={child_size} flags=0x{child_flags:08x}")
            for child_tag, child_data_off, child_size, child_flags in children:
                if child_tag != "GIRP":
                    continue
                binf.seek(data_off + child_data_off)
                payload = binf.read(child_size)
                lines.append("GIRP payload:")
                lines.append(hexdump(payload, 256))
                if len(payload) >= 8:
                    sub_count = struct.unpack_from("<I", payload, 4)[0]
                    pairs = (len(payload) - 8) // 8
                    for p in range(pairs):
                        off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
                        if sz == 0:
                            continue
                        read_len = min(sz, 256)
                        binf.seek(data_off + off)
                        body = binf.read(read_len)
                        lines.append(f"GIRP pair={p} offset=0x{off:08x} size={sz} read={read_len}")
                        lines.append(hexdump(body, 256))
            for child_tag, child_data_off, child_size, child_flags in children:
                if child_tag != "GIRT":
                    continue
                binf.seek(data_off + child_data_off)
                payload = binf.read(child_size)
                lines.append("GIRT payload:")
                lines.append(hexdump(payload, 256))
                if len(payload) >= 8:
                    sub_count = struct.unpack_from("<I", payload, 4)[0]
                    pairs = (len(payload) - 8) // 8
                    for p in range(min(pairs, 2)):
                        off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
                        if sz == 0:
                            continue
                        read_len = min(sz, 128)
                        binf.seek(data_off + off)
                        body = binf.read(read_len)
                        lines.append(f"GIRT pair={p} offset=0x{off:08x} size={sz} read={read_len}")
                        lines.append(hexdump(body, 128))

iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
