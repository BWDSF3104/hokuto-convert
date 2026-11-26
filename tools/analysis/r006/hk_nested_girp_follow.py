import struct
import pycdlib
from pathlib import Path

idx_path = Path("scratch/extracted/data_hk_i.idx")
out_path = Path("scratch/hk_nested_girp_follow.txt")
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

def parse_farc_children(binf, base_off, size):
    binf.seek(base_off)
    head = binf.read(min(size, 512))
    if len(head) < 16 or head[:4] != b"FARC":
        return None, []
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
    return (version, child_count, skip), children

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
            info, children = parse_farc_children(binf, data_off, parent_entry_size)
            if info is None:
                continue
            if not any(t == "GIRT" for t, *_ in children):
                continue
            if samples >= 8:
                continue
            samples += 1
            lines.append(f"=== parent_data_off={data_off} parent_entry_size={parent_entry_size} info={info}")
            for child_tag, child_data_off, child_size, child_flags in children:
                lines.append(f"parent child {child_tag} data_off=0x{child_data_off:08x} size={child_size} flags=0x{child_flags:08x}")
            for child_tag, child_data_off, child_size, child_flags in children:
                if child_tag != "GIRT":
                    continue
                binf.seek(data_off + child_data_off)
                payload = binf.read(child_size)
                lines.append("parent GIRT payload:")
                lines.append(hexdump(payload, 256))
                if len(payload) < 8:
                    continue
                sub_count = struct.unpack_from("<I", payload, 4)[0]
                pairs = (len(payload) - 8) // 8
                for p in range(min(pairs, 2)):
                    off, sz = struct.unpack_from("<II", payload, 8 + p * 8)
                    if sz == 0:
                        continue
                    nested_off = data_off + off
                    nested_info, nested_children = parse_farc_children(binf, nested_off, sz)
                    lines.append(f"parent GIRT pair={p} offset=0x{off:08x} size={sz} nested_off=0x{nested_off:08x} nested_info={nested_info}")
                    if nested_info is None:
                        binf.seek(nested_off)
                        body = binf.read(min(sz, 128))
                        lines.append(hexdump(body, 128))
                        continue
                    for ntag, ndata_off, nsize, nflags in nested_children:
                        lines.append(f"nested child {ntag} data_off=0x{ndata_off:08x} size={nsize} flags=0x{nflags:08x}")
                    for ntag, ndata_off, nsize, nflags in nested_children:
                        if ntag not in {"GIRP", "GIRT", "GIRA", "GIDC", "GIDS"}:
                            continue
                        binf.seek(nested_off + ndata_off)
                        npayload = binf.read(nsize)
                        lines.append(f"nested {ntag} payload:")
                        lines.append(hexdump(npayload, 256))
                        if len(npayload) < 8:
                            continue
                        nsub = struct.unpack_from("<I", npayload, 4)[0]
                        npairs = (len(npayload) - 8) // 8
                        for q in range(min(npairs, 3)):
                            noff, nsz = struct.unpack_from("<II", npayload, 8 + q * 8)
                            if nsz == 0:
                                continue
                            abs_off = nested_off + noff
                            binf.seek(abs_off)
                            body = binf.read(min(nsz, 128))
                            lines.append(f"nested {ntag} pair={q} offset=0x{noff:08x} size={nsz} abs_off=0x{abs_off:08x}")
                            lines.append(hexdump(body, 128))

iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
