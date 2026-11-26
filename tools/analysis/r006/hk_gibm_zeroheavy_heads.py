import pycdlib
from pathlib import Path

out_path = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\hk_gibm_zeroheavy_heads.txt")
entries = [
    (6, 0x0b628800),
    (7, 0x0b7a8800),
    (19, 0x1cea8800),
    (20, 0x1dfe8800),
]
out = []
iso = pycdlib.PyCdlib()
iso.open(r"D:\ISO Files\PS2\HOKUTONOKEN.ISO")
with iso.open_file_from_iso(udf_path="/data/hk_b.bin") as f:
    for entry, off in entries:
        f.seek(off)
        data = f.read(1024)
        out.append(f"entry={entry} off=0x{off:08x}")
        for i in range(0, len(data), 16):
            chunk = data[i:i+16]
            hexs = chunk.hex(" ")
            text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
            out.append(f"  0x{off+i:08x}  {hexs}  | {text}")
iso.close()
out_path.write_text("\n".join(out) + "\n", encoding="utf-8")
print(out_path)
