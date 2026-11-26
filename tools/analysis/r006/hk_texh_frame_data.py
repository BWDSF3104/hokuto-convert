import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_texh_frame_data.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
samples = [
    (0x00d2a800, 0x400000),
    (0x011e3800, 0x400000),
]
lines = []

def hexdump(buf, limit=128):
    out = []
    for i in range(0, min(len(buf), limit), 16):
        chunk = buf[i:i + 16]
        hexs = " ".join(f"{b:02x}" for b in chunk)
        text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        out.append(f"{i:08x}  {hexs:<48}  {text}")
    return "\n".join(out)

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for abs_off, read_size in samples:
        binf.seek(abs_off)
        body = binf.read(read_size)
        fields = [struct.unpack_from("<I", body, i)[0] for i in range(0, 36, 4)]
        frame_count = fields[3]
        offsets = [struct.unpack_from("<I", body, 0x20 + i * 4)[0] for i in range(frame_count)]
        lines.append(f"=== TEXH abs=0x{abs_off:08x} frame_count={frame_count} data_region=0x{fields[5]:08x} ===")
        for idx in range(min(8, frame_count)):
            off = offsets[idx]
            next_off = offsets[idx + 1] if idx + 1 < frame_count else fields[5]
            header = body[off:off + min(64, next_off - off)]
            hf = [struct.unpack_from("<I", header, i)[0] for i in range(0, min(len(header), 32), 4)]
            data_size = hf[5]
            data_off = hf[7]
            data = body[data_off:data_off + min(data_size, 128)]
            nibbles = sorted(set((b >> 4) for b in data) | set((b & 0x0f) for b in data))
            bytes_vals = sorted(set(data))
            lines.append(f"frame[{idx}] header_off=0x{off:08x} header_size=0x{next_off-off:08x} data_off=0x{data_off:08x} data_size=0x{data_size:08x}")
            lines.append("header_fields=" + " ".join(f"0x{v:08x}" for v in hf))
            lines.append(f"nibbles=" + " ".join(f"{n:x}" for n in nibbles))
            lines.append(f"bytes=" + " ".join(f"{b:02x}" for b in bytes_vals[:64]))
            lines.append(hexdump(data, 128))

iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
