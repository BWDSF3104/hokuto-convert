"""ELF32 section header 一覧（対象 ELF に symtab / strtab が存在するかを確認する恒久検査）。

usage:
  python tools/analysis/r010_elf_sections.py [elf_path]
既定 elf_path: scratch/extracted/SLPM_666.60
"""

import struct
import sys
from pathlib import Path

DEFAULT_ELF = r"scratch/extracted/SLPM_666.60"
SH_TYPE_NAME = {
    0: "NULL",
    1: "PROGBITS",
    2: "SYMTAB",
    3: "STRTAB",
    4: "RELA",
    8: "NOTE",
    0x70000016: "REGINFO",
}


def main():
    elf_path = Path(sys.argv[1] if len(sys.argv) > 1 else DEFAULT_ELF)
    d = elf_path.read_bytes()
    if d[:4] != b"\x7fELF" or d[4] != 1:
        raise SystemExit(f"not ELF32: {elf_path}")
    fmt = "<" if d[5] == 1 else ">"

    hdr_names = ["e_type", "e_machine", "e_version", "e_entry", "e_phoff", "e_shoff", "e_flags",
                 "e_ehsize", "e_phentsize", "e_phnum", "e_shentsize", "e_shnum", "e_shstrndx"]
    hdr = dict(zip(hdr_names, struct.unpack(fmt + "HHIIIIIHHHHHH", d[16:52])))

    print(f"elf={elf_path} size={len(d)}")
    for n in hdr_names:
        print(f"{n}={hdr[n]:#x}")

    shoff = hdr["e_shoff"]
    shentsize = hdr["e_shentsize"]
    shstrndx = hdr["e_shstrndx"]
    raw = [struct.unpack(fmt + "IIIIIIIIII", d[shoff + i * shentsize: shoff + i * shentsize + 40]) for i in range(hdr["e_shnum"])]
    strtab_off = raw[shstrndx][4]

    def name(off):
        end = d.index(b"\0", strtab_off + off)
        return d[strtab_off + off:end].decode("ascii", "replace")

    print("--- sections ---")
    symtab_like = 0
    for i, (sh_name, sh_type, sh_flags, sh_addr, sh_offset, sh_size, sh_link, sh_info, sh_align, sh_entsize) in enumerate(raw):
        tname = SH_TYPE_NAME.get(sh_type, f"0x{sh_type:x}")
        nm = name(sh_name)
        print(f"idx={i} name={nm} type={tname} addr={sh_addr:#x} off={sh_offset:#x} size={sh_size:#x} "
              f"link={sh_link} info={sh_info} entsz={sh_entsize}")
        if sh_type in (2, 11):
            symtab_like += 1
            if sh_size == 0:
                print(f"  EMPTY: {nm or 'symtab'} is present but size 0 (strip 済み)")

    print(f"symtab_like_sections={symtab_like}")


if __name__ == "__main__":
    main()
