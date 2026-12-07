import re
import sys

path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp"

targets = {
    "sub_00281720_0x281720": """    if (ps2_log::callback_stack_diag_enabled()) {
        static uint32_t r004GenEntryReports = 0u;
        if (r004GenEntryReports < 32u) {
            ++r004GenEntryReports;
            const uint32_t gp = GPR_U32(ctx, 28);
            const uint32_t stateObjPtrAddr = gp - 0x7A78u;
            const uint32_t stateObj = READ32(ADD32(stateObjPtrAddr, 0));
            std::cerr << "[r004:gen-entry] func=sub_00281720_0x281720 pc=0x" << std::hex << ctx->pc
                      << " ra=0x" << GPR_U32(ctx, 31)
                      << " sp=0x" << GPR_U32(ctx, 29)
                      << " gp=0x" << gp
                      << " a0=0x" << GPR_U32(ctx, 4)
                      << " v0=0x" << GPR_U32(ctx, 2)
                      << " s0=0x" << GPR_U32(ctx, 16)
                      << std::dec << std::endl;
            if (stateObj >= 0x00100000u && stateObj <= PS2_RAM_SIZE - 0x40u) {
                std::cerr << "[r004:gen-state] func=sub_00281720_0x281720 obj=0x" << std::hex << stateObj
                          << " +0=0x" << (READ32(ADD32(stateObj, 0x00)) & 0xFFFFu)
                          << " +2=0x" << (READ32(ADD32(stateObj, 0x02)) & 0xFFFFu)
                          << " +4=0x" << (READ32(ADD32(stateObj, 0x04)) & 0xFFFFu)
                          << " +6=0x" << (READ32(ADD32(stateObj, 0x06)) & 0xFFFFu)
                          << " +8=0x" << (READ32(ADD32(stateObj, 0x08)) & 0xFFFFu)
                          << " +C=0x" << READ32(ADD32(stateObj, 0x0C))
                          << " +10=0x" << READ32(ADD32(stateObj, 0x10))
                          << " +24=0x" << READ32(ADD32(stateObj, 0x24))
                          << " +30=0x" << READ32(ADD32(stateObj, 0x30))
                          << std::dec << std::endl;
                const uint32_t handler = READ32(ADD32(stateObj, 0x30));
                if (handler >= 0x00100000u && handler <= PS2_RAM_SIZE - 0x04u) {
                    std::cerr << "[r004:gen-handler] func=sub_00281720_0x281720 handler=0x" << std::hex << handler
                              << " handler+0=0x" << READ32(ADD32(handler, 0x00))
                              << std::dec << std::endl;
                }
            }
        }
    }
""",
    "sub_00281A50_0x281a50": """    if (ps2_log::callback_stack_diag_enabled()) {
        static uint32_t r004GenEntryReports = 0u;
        if (r004GenEntryReports < 32u) {
            ++r004GenEntryReports;
            const uint32_t gp = GPR_U32(ctx, 28);
            const uint32_t stateObjPtrAddr = gp - 0x7A78u;
            const uint32_t stateObj = READ32(ADD32(stateObjPtrAddr, 0));
            std::cerr << "[r004:gen-entry] func=sub_00281A50_0x281a50 pc=0x" << std::hex << ctx->pc
                      << " ra=0x" << GPR_U32(ctx, 31)
                      << " sp=0x" << GPR_U32(ctx, 29)
                      << " gp=0x" << gp
                      << " a0=0x" << GPR_U32(ctx, 4)
                      << " v0=0x" << GPR_U32(ctx, 2)
                      << std::dec << std::endl;
            if (stateObj >= 0x00100000u && stateObj <= PS2_RAM_SIZE - 0x40u) {
                std::cerr << "[r004:gen-state] func=sub_00281A50_0x281a50 obj=0x" << std::hex << stateObj
                          << " +0=0x" << (READ32(ADD32(stateObj, 0x00)) & 0xFFFFu)
                          << " +2=0x" << (READ32(ADD32(stateObj, 0x02)) & 0xFFFFu)
                          << " +4=0x" << (READ32(ADD32(stateObj, 0x04)) & 0xFFFFu)
                          << " +6=0x" << (READ32(ADD32(stateObj, 0x06)) & 0xFFFFu)
                          << " +8=0x" << (READ32(ADD32(stateObj, 0x08)) & 0xFFFFu)
                          << " +C=0x" << READ32(ADD32(stateObj, 0x0C))
                          << " +10=0x" << READ32(ADD32(stateObj, 0x10))
                          << " +24=0x" << READ32(ADD32(stateObj, 0x24))
                          << " +30=0x" << READ32(ADD32(stateObj, 0x30))
                          << std::dec << std::endl;
            }
        }
    }
""",
}

with open(path, "r", encoding="utf-8", newline="") as f:
    text = f.read()

for func, block in targets.items():
    pattern = re.compile(r"(void " + re.escape(func) + r"\([^)]*\) \{\r?\n#ifdef PS2_FUNCTION_LOG_TRACKER\r?\n    PS_LOG_ENTRY\(\"" + re.escape(func) + r"\"\);\r?\n#endif\r?\n)", re.MULTILINE)
    match = pattern.search(text)
    if not match:
        raise SystemExit(f"insert target not found: {func}")
    text = text[:match.end()] + block + text[match.end():]

with open(path, "w", encoding="utf-8", newline="") as f:
    f.write(text)

print(path)
