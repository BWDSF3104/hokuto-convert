import os
import pycdlib

iso_path = "D:\\ISO Files\\PS2\\HOKUTONOKEN.ISO"
out_path = "scratch/asset_probe_report.txt"
extract_dir = "scratch/extracted"
os.makedirs(os.path.dirname(out_path) or ".", exist_ok=True)

iso = pycdlib.PyCdlib()
iso.open(iso_path)
lines = []

def hexdump(data, limit=64):
    return data[:limit].hex()

def printable(data, limit=64):
    chars = []
    for b in data[:limit]:
        if 32 <= b < 127:
            chars.append(chr(b))
        else:
            chars.append(".")
    return "".join(chars)

def probe_iso(path):
    try:
        with iso.open_file_from_iso(udf_path=path) as f:
            head = f.read(64)
            f.seek(0)
            mid = f.read(64) if os.path.getsize(iso_path) else b""
            lines.append(f"ISO_FILE path={path} head_hex={hexdump(head)} head_text={printable(head)!r}")
    except Exception as exc:
        lines.append(f"ERROR iso_path={path!r} error={exc}")

def probe_local(path):
    try:
        with open(path, "rb") as f:
            head = f.read(64)
            lines.append(f"LOCAL_FILE path={path} size={os.path.getsize(path)} head_hex={hexdump(head)} head_text={printable(head)!r}")
    except Exception as exc:
        lines.append(f"ERROR local_path={path!r} error={exc}")

for path in ("/modules/module.pak", "/modules/ioprp310.img", "/data/hk_b.bin", "/data/hk_i.idx", "/SLPM_666.60", "/SYSTEM.CNF", "/icon/ICON.ICO"):
    probe_iso(path)

for name in sorted(os.listdir(extract_dir)):
    probe_local(os.path.join(extract_dir, name))

iso.close()
with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print(out_path)
