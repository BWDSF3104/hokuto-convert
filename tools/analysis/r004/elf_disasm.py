import struct
from collections import Counter
from capstone import Cs, CS_ARCH_MIPS, CS_MODE_MIPS32, CS_MODE_LITTLE_ENDIAN

path = "scratch/extracted/SLPM_666.60"
out_path = "scratch/elf_disasm_report.txt"

with open(path, "rb") as f:
    data = f.read()

e_phoff = struct.unpack_from("<I", data, 28)[0]
e_phentsize = struct.unpack_from("<H", data, 42)[0]
e_phnum = struct.unpack_from("<H", data, 44)[0]
code = None
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    p_type, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, off)
    if p_type == 1 and p_filesz > 0 and (p_flags & 1):
        code = (p_offset, p_vaddr, p_filesz)
        break

if code is None:
    raise SystemExit("no executable PT_LOAD")

p_offset, p_vaddr, p_filesz = code
lines = [f"CODE offset={p_offset} vaddr=0x{p_vaddr:08x} filesz={p_filesz}"]

md = Cs(CS_ARCH_MIPS, CS_MODE_MIPS32 | CS_MODE_LITTLE_ENDIAN)
md.detail = False
mnemonics = Counter()
primary = Counter()
cop0 = Counter()
cop1 = Counter()
cop2 = Counter()
mmi = Counter()
invalid = 0
decoded = 0
words = p_filesz // 4
for i in range(words):
    off = p_offset + i * 4
    word = struct.unpack_from("<I", data, off)[0]
    op = word >> 26
    primary[op] += 1
    if op == 0x10:
        cop0[(word >> 21) & 0x1F] += 1
    elif op == 0x11:
        cop1[(word >> 21) & 0x1F] += 1
    elif op == 0x12:
        cop2[(word >> 21) & 0x1F] += 1
    elif op == 0x1C:
        mmi[word & 0x3F] += 1
    decoded_here = 0
    for insn in md.disasm(data[off:off + 4], p_vaddr + i * 4):
        decoded_here += 1
        mnemonics[insn.mnemonic] += 1
    if decoded_here == 0:
        invalid += 1
    decoded += decoded_here

lines.append(f"WORDS={words}")
lines.append(f"DECODED={decoded}")
lines.append(f"INVALID={invalid}")
lines.append("TOP_MNEMONICS")
for name, count in mnemonics.most_common(100):
    lines.append(f"{count:8d} {name}")
lines.append("PRIMARY_OPCODES")
for op, count in sorted(primary.items()):
    lines.append(f"0x{op:02x} {count:8d}")
lines.append("COP0_FUNCS")
for op, count in sorted(cop0.items()):
    lines.append(f"0x{op:02x} {count:8d}")
lines.append("COP1_FUNCS")
for op, count in sorted(cop1.items()):
    lines.append(f"0x{op:02x} {count:8d}")
lines.append("COP2_FUNCS")
for op, count in sorted(cop2.items()):
    lines.append(f"0x{op:02x} {count:8d}")
lines.append("MMI_FUNCS")
for op, count in sorted(mmi.items()):
    lines.append(f"0x{op:02x} {count:8d}")

with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print(out_path)
print(f"WORDS={words} DECODED={decoded} INVALID={invalid}")
