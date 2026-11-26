import pathlib

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
PAK = ROOT / "scratch" / "extracted" / "modules" / "module.pak"
OUT = ROOT / "scratch" / "hk_module_pak_gibm_scan.txt"

data = PAK.read_bytes()
lines = [f"size={len(data):08x}"]
for tag in (b"GIBM", b"GIBV", b'"V', b"V\x22"):
    pos = 0
    count = 0
    while True:
        idx = data.find(tag, pos)
        if idx < 0:
            break
        count += 1
        if count <= 50:
            sample = data[idx:idx+16].hex(" ")
            lines.append(f"tag={tag!r} offset={idx:08x} sample={sample}")
        pos = idx + 1
    lines.append(f"tag={tag!r} total={count}")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(OUT)
