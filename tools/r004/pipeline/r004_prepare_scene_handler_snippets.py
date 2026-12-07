import re

TABLE_REG_PATH = r"scratch\r004_scene_handler_table_registration.txt"
GEN_PATH = r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"
OUT_PATH = r"scratch\r004_scene_handler_snippets.txt"

FUNC_COMMENT_RE = re.compile(r"^// Function: (?P<short>[A-Za-z0-9_]+)\n")
FUNC_ADDR_RE = re.compile(r"^// Address: 0x(?P<start>[0-9a-fA-F]+) - 0x(?P<end>[0-9a-fA-F]+)\n")
FUNC_DEF_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")
CASE_RE = re.compile(r"^\s+case 0x(?P<pc>[0-9a-fA-F]+)u: goto label_(?P<pc2>[0-9a-fA-F]+);\n")

def main():
    with open(TABLE_REG_PATH, "r", encoding="utf-8") as f:
        unregistered = []
        for line in f:
            m = re.match(r"0x([0-9A-F]{8}) registered=no", line)
            if m:
                addr = int(m.group(1), 16)
                if addr >= 0x100008 and addr not in unregistered:
                    unregistered.append(addr)

    with open(GEN_PATH, "r", encoding="utf-8", errors="replace") as f:
        lines = f.readlines()

    funcs = []
    i = 0
    while i < len(lines):
        if FUNC_COMMENT_RE.match(lines[i]) and i + 2 < len(lines):
            short = FUNC_COMMENT_RE.match(lines[i]).group("short")
            addr_m = FUNC_ADDR_RE.match(lines[i + 1])
            def_m = FUNC_DEF_RE.match(lines[i + 2])
            if addr_m and def_m:
                start = int(addr_m.group("start"), 16)
                end = int(addr_m.group("end"), 16)
                name = def_m.group("name")
                def_line = i + 2
                funcs.append((start, end, name, def_line))
        i += 1

    with open(OUT_PATH, "w", encoding="utf-8") as out:
        out.write("scene handler table unregistered candidate snippets\n")
        for addr in unregistered:
            func = None
            for start, end, name, def_line in funcs:
                if start <= addr < end:
                    func = (start, end, name, def_line)
                    break
            if not func:
                out.write(f"\naddr=0x{addr:08X} containing function not found\n")
                continue
            start, end, name, def_line = func
            slot = (addr - 0x100008) // 4
            out.write(f"\naddr=0x{addr:08X} function={name} range=0x{start:08X}-0x{end:08X} slot={slot}\n")
            out.write(f"register: g_ps2RecompiledFunctionTable[{slot}] = {name}; // 0x{addr:x}\n")
            # find switch cases
            switch_line = None
            for j in range(def_line, min(def_line + 200, len(lines))):
                if lines[j].strip() == "switch (ctx->pc) {":
                    switch_line = j
                    break
            if switch_line is not None:
                cases = []
                for j in range(switch_line + 1, len(lines)):
                    m = CASE_RE.match(lines[j])
                    if not m:
                        if lines[j].strip() == "default: break;":
                            break
                        continue
                    cases.append((int(m.group("pc"), 16), j))
                prev = None
                nxt = None
                for pc, line_idx in cases:
                    if pc < addr:
                        prev = (pc, line_idx)
                    elif pc > addr:
                        nxt = (pc, line_idx)
                        break
                if prev:
                    out.write(f"insert case after line {prev[1] + 1}: case 0x{prev[0]:x}u\n")
                if nxt:
                    out.write(f"insert case before line {nxt[1] + 1}: case 0x{nxt[0]:x}u\n")
                out.write(f"case: case 0x{addr:x}u: goto label_{addr:x};\n")
            # find instruction line
            instr_line = None
            for j in range(def_line, min(def_line + 5000, len(lines))):
                if lines[j].strip().startswith(f"// 0x{addr:x}:"):
                    instr_line = j
                    break
            if instr_line is not None:
                out.write(f"label before line {instr_line + 1}: label_{addr:x}:\n")
                out.write("context:\n")
                for k in range(max(def_line, instr_line - 3), min(len(lines), instr_line + 3)):
                    out.write(f"  {k + 1}: {lines[k].rstrip()}\n")
            else:
                out.write("instruction comment line not found\n")

    print(OUT_PATH)

if __name__ == "__main__":
    main()
