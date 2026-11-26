import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_texh_frame_headers.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
samples = [
    (0x00d2a800, 0x31000),
    (0x011e3800, 0x35000),
]
lines = []

def hexdump(buf, limit=64):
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
        lines.append(f"=== TEXH abs=0x{abs_off:08x} frame_count={frame_count} field5=0x{fields[5]:08x} ===")
        for idx in range(min(12, frame_count)):
            off = offsets[idx]
            next_off = offsets[idx + 1] if idx + 1 < frame_count else fields[5]
            expected = next_off - off
            frame = body[off:off + min(64, expected)]
            vals = [struct.unpack_from("<I", frame, i)[0] for i in range(0, min(len(frame), 32), 4)]
            lines.append(f"frame[{idx}] off=0x{off:08x} expected_size=0x{expected:08x} fields=" + " ".join(f"0x{v:08x}" for v in vals))
            lines.append(hexdump(frame, 64))

iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
