from pathlib import Path
import re

elf = Path("scratch/extracted/SLPM_666.60").read_bytes()
out = Path("scratch/hk_elf_tag_strings.txt")
tags = [b"GIBM", b"GICH", b"GIVC", b"GISE", b"GIRA", b"GISV", b"FARC", b"PALH", b"TEXH"]
lines = []
for tag in tags:
    for m in re.finditer(re.escape(tag), elf):
        off = m.start()
        start = max(0, off - 32)
        end = min(len(elf), off + 64)
        snippet = elf[start:end]
        printable = "".join(chr(c) if 32 <= c < 127 else "." for c in snippet)
        lines.append(f"tag={tag.decode()} off=0x{off:08x} snippet={printable}")
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print(out)
