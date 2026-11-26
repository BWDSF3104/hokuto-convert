import pathlib

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
PAK = ROOT / "scratch" / "extracted" / "modules" / "module.pak"
OUT = ROOT / "scratch" / "hk_module_pak_header.txt"

data = PAK.read_bytes()
lines = [f"size={len(data):08x}"]
for off in range(0, 512, 16):
    chunk = data[off:off+16]
    hexs = chunk.hex(" ")
    text = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
    lines.append(f"{off:04x} {hexs} | {text}")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
