from pathlib import Path

GEN_PATH = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp")

TARGETS = {
    "sub_00253F90_0x253f90": ["a1", "a0", "s0"],
    "sub_00242E80_0x242e80": ["a0", "s1"],
    "sub_001330A0_0x1330a0": ["s4"],
    "sub_00137000_0x137000": ["a0", "a1", "s0", "s1", "s2", "s4"],
    "sub_0013F940_0x13f940": ["s2"],
    "sub_00123710_0x123710": ["a0", "a1", "a2"],
    "sub_00123FD0_0x123fd0": ["a0", "a1", "s0", "s1"],
    "sub_0012FEA0_0x12fea0": ["s3", "s0", "s1", "s2"],
    "sub_001500A0_0x1500a0": ["s4"],
    "sub_00123A30_0x123a30": ["a0", "s0"],
    "sub_00289160_0x289160": ["a0", "a1", "s0", "s1"],
    "sub_002C0CD0_0x2c0cd0": ["a0", "a1", "s0", "s1"],
    "sub_00292250_0x292250": ["a0", "a1", "a2", "s0", "s1"],
    "sub_00297FE0_0x297fe0": ["a0", "a1", "a2", "s0", "s1"],
}

REGS = {
    "a0": 4,
    "a1": 5,
    "a2": 6,
    "v0": 2,
    "s0": 16,
    "s1": 17,
    "s2": 18,
    "s3": 19,
    "s4": 20,
}


def candidate_lines(func_name: str, candidates: list[str]) -> str:
    lines = []
    for name in candidates:
        reg = REGS[name]
        lines.append(f"            r004GenLogObj(\"{name}\", GPR_U32(ctx, {reg}));")
    if func_name == "sub_00123A30_0x123a30":
        lines.extend(
            [
                "            const uint32_t gp = GPR_U32(ctx, 28);",
                "            const uint32_t head = gp >= 0x7CC4u ? READ32(gp - 0x7CC4u) : 0u;",
                "            const uint32_t tail = gp >= 0x7CC0u ? READ32(gp - 0x7CC0u) : 0u;",
                "            std::cerr << \"[r004:gen-task] func=\" << \"" + func_name + "\"",
                "                      << \" gp=0x\" << std::hex << gp",
                "                      << \" head=0x\" << head",
                "                      << \" tail=0x\" << tail",
                "                      << std::dec << std::endl;",
                "            if (head >= 0x00100000u && head <= PS2_RAM_SIZE - 0x14u) {",
                "                std::cerr << \"[r004:gen-task-node] func=\" << \"" + func_name + "\"",
                "                          << \" head=0x\" << std::hex << head",
                "                          << \" +0=0x\" << READ32(head)",
                "                          << \" +4=0x\" << READ32(ADD32(head, 4))",
                "                          << \" +8=0x\" << READ32(ADD32(head, 8))",
                "                          << \" +c=0x\" << READ32(ADD32(head, 12))",
                "                          << \" +10=0x\" << READ32(ADD32(head, 16))",
                "                          << std::dec << std::endl;",
                "            }",
            ]
        )
    return "\n".join(lines)


def block_for(func_name: str, candidates: list[str]) -> str:
    return f"""    if (ps2_log::callback_stack_diag_enabled()) {{
        static uint32_t r004GenEntryReports = 0u;
        if (r004GenEntryReports < 32u) {{
            ++r004GenEntryReports;
            std::cerr << "[r004:gen-entry] func={func_name} pc=0x" << std::hex << ctx->pc
                      << " ra=0x" << GPR_U32(ctx, 31)
                      << " sp=0x" << GPR_U32(ctx, 29)
                      << " gp=0x" << GPR_U32(ctx, 28)
                      << " a0=0x" << GPR_U32(ctx, 4)
                      << " a1=0x" << GPR_U32(ctx, 5)
                      << " a2=0x" << GPR_U32(ctx, 6)
                      << " v0=0x" << GPR_U32(ctx, 2)
                      << " s0=0x" << GPR_U32(ctx, 16)
                      << " s1=0x" << GPR_U32(ctx, 17)
                      << " s2=0x" << GPR_U32(ctx, 18)
                      << " s3=0x" << GPR_U32(ctx, 19)
                      << " s4=0x" << GPR_U32(ctx, 20)
                      << std::dec << std::endl;
            auto r004GenLogObj = [&](const char *name, uint32_t obj) {{
                if (obj < 0x00100000u || obj > PS2_RAM_SIZE - 0xE4u) return;
                uint32_t w4 = READ32(ADD32(obj, 4)) & 0xFFFFu;
                uint32_t w50 = READ32(ADD32(obj, 0x50));
                uint32_t w5c = READ32(ADD32(obj, 0x5c));
                uint32_t w60 = READ32(ADD32(obj, 0x60));
                uint32_t w64 = READ32(ADD32(obj, 0x64));
                uint32_t w28 = 0u;
                uint32_t wE0 = READ32(ADD32(obj, 0xE0));
                if (w64 >= 0x00100000u && w64 <= PS2_RAM_SIZE - 0x28u) w28 = READ32(ADD32(w64, 0x28));
                std::cerr << "[r004:gen-obj] func={func_name} " << name << "=0x" << std::hex << obj
                          << " type=0x" << w4 << " +50=0x" << w50 << " +5c=0x" << w5c
                          << " +60=0x" << w60 << " +64=0x" << w64 << " +64+28=0x" << w28
                          << " +e0=0x" << wE0 << std::dec << std::endl;
            }};
{candidate_lines(func_name, candidates)}
        }}
    }}
"""


def main() -> None:
    text = GEN_PATH.read_text(encoding="utf-8")
    lines = text.splitlines(keepends=True)
    out: list[str] = []
    i = 0
    inserted = 0
    skipped = 0

    while i < len(lines):
        line = lines[i]
        matched = None
        for func_name in TARGETS:
            if line.startswith(f"void {func_name}("):
                matched = func_name
                break

        if matched is None:
            out.append(line)
            i += 1
            continue

        out.append(line)
        j = i + 1
        while j < len(lines) and j < i + 12:
            out.append(lines[j])
            if lines[j].strip() == "#endif":
                break
            j += 1

        if j >= len(lines) or lines[j].strip() != "#endif":
            i += 1
            continue

        already = False
        for k in range(j + 1, min(j + 80, len(lines))):
            if f"[r004:gen-entry] func={matched}" in lines[k]:
                already = True
                break

        if already:
            skipped += 1
            i = j + 1
            continue

        out.append(block_for(matched, TARGETS[matched]))
        inserted += 1
        i = j + 1

    GEN_PATH.write_text("".join(out), encoding="utf-8")
    print(f"inserted={inserted} skipped={skipped}")


if __name__ == "__main__":
    main()
