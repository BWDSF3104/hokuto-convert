import struct
import pycdlib
from pathlib import Path

out_path = Path("scratch/hk_vagp_header.txt")
iso = pycdlib.PyCdlib()
iso.open("D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO")
samples = [
    (0x03887800, 1081344),
    (0x03887800, 1080432),
]
lines = []

def hexdump(buf, limit=256):
    out = []
    for i in range(0, min(len(buf), limit), 16):
        chunk = buf[i:i + 16]
        hexs = " ".join(f"{b:02x}" for b in chunk)
        text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        out.append(f"{i:08x}  {hexs:<48}  {text}")
    return "\n".join(out)

with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as binf:
    for abs_off, size in samples:
        binf.seek(abs_off)
        body = binf.read(256)
        fields = [struct.unpack_from("<I", body, i)[0] for i in range(0, min(len(body), 64), 4)]
        lines.append(f"=== VAGp abs=0x{abs_off:08x} size={size} ===")
        lines.append("fields=" + " ".join(f"0x{v:08x}" for v in fields))
        lines.append(hexdump(body, 256))

iso.close()
out_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out_path)
