import pathlib
import struct

ROOT = pathlib.Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
ELF = ROOT / "scratch" / "extracted" / "SLPM_666.60"
OUT = ROOT / "scratch" / "r003_syscall_raw_immediates.txt"

PHDR0_OFF = 0x80
PHDR0_VADDR = 0x100000

data = ELF.read_bytes()

targets = [0x102540, 0x102900, 0x10C754, 0x102890, 0x1024F0]

REG = ["$zero","$at","$v0","$v1","$a0","$a1","$a2","$a3"] + ["$t%d"%i for i in range(8)] + ["$s%d"%i for i in range(8)] + ["$t8","$t9","$k0","$k1","$gp","$sp","$fp","$ra"]


def decode(word: int) -> str:
    op = (word >> 26) & 0x3F
    rs = (word >> 21) & 0x1F
    rt = (word >> 16) & 0x1F
    rd = (word >> 11) & 0x1F
    sa = (word >> 6) & 0x1F
    fn = word & 0x3F
    imm = word & 0xFFFF
    simm = imm - 0x10000 if imm & 0x8000 else imm
    if op == 0:
        if fn == 0:
            return "sll %s, %s, %d" % (REG[rd], REG[rt], sa)
        if fn == 8:
            return "jr %s" % REG[rs]
        if fn == 9:
            return "jalr %s, %s" % (REG[rd], REG[rs])
        if fn == 24:
            return "mult %s, %s" % (REG[rs], REG[rt])
        if fn == 32:
            return "add %s, %s, %s" % (REG[rd], REG[rs], REG[rt])
        if fn == 34:
            return "sub %s, %s, %s" % (REG[rd], REG[rs], REG[rt])
        if fn == 36:
            return "and %s, %s, %s" % (REG[rd], REG[rs], REG[rt])
        if fn == 37:
            return "or %s, %s, %s" % (REG[rd], REG[rs], REG[rt])
        if fn == 42:
            return "slt %s, %s, %s" % (REG[rd], REG[rs], REG[rt])
        return "special fn=0x%02x" % fn
    if op == 0x23:
        return "addiu %s, %s, 0x%04x (%d)" % (REG[rt], REG[rs], imm, simm)
    if op == 0x0C:
        return "lui %s, 0x%04x" % (REG[rt], imm)
    if op == 0x0D:
        return "ori %s, %s, 0x%04x" % (REG[rt], REG[rs], imm)
    if op == 0x28:
        return "lbu %s, 0x%04x(%s)" % (REG[rt], imm, REG[rs])
    if op == 0x24:
        return "lw %s, 0x%04x(%s)" % (REG[rt], imm, REG[rs])
    if op == 0x2B:
        return "sw %s, 0x%04x(%s)" % (REG[rt], imm, REG[rs])
    if op == 0x0A:
        return "slti %s, %s, %d" % (REG[rt], REG[rs], simm)
    if op == 0x12:
        return "beq %s, %s, off=%d" % (REG[rs], REG[rt], simm * 4)
    if op == 0x13:
        return "bne %s, %s, off=%d" % (REG[rs], REG[rt], simm * 4)
    if op == 0x06:
        return "blez %s, off=%d" % (REG[rs], simm * 4)
    if op == 0x05:
        return "bgez %s, off=%d" % (REG[rs], simm * 4)
    if op == 0x02:
        return "j off=0x%x" % ((word & 0x3FFFFFF) * 4)
    return "op=0x%02x raw=0x%08x" % (op, word)


lines = []
for t in targets:
    off = PHDR0_OFF + (t - PHDR0_VADDR)
    lines.append("TARGET 0x%08x file_off=0x%08x" % (t, off))
    for i in range(-6, 4):
        a = t + i * 4
        o = PHDR0_OFF + (a - PHDR0_VADDR)
        w = struct.unpack_from("<I", data, o)[0]
        mark = " <== target" if i == 0 else ""
        lines.append("  0x%08x: 0x%08x  %s%s" % (a, w, decode(w), mark))
    lines.append("")

OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
print("targets=%d" % len(targets))
print("output=%s" % OUT)
