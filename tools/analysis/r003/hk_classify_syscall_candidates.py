import re
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
GEN = ROOT / "scratch" / "ps2recomp_out_analyzer_jump_tables" / "ps2_recompiled_functions.cpp"
CANDIDATES = ROOT / "scratch" / "hk_syscall_v1_candidates.txt"
OUT = ROOT / "scratch" / "hk_syscall_v1_classification.txt"

positive_map = {
    0: ("RFU000_FullReset", "other symbol"),
    1: ("ResetEE", "ps2sdk"),
    2: ("SetGsCrt", "ps2sdk"),
    3: ("RFU003", "wiki other"),
    4: ("KExit", "ps2sdk"),
    5: ("ResumeIntrDispatch", "ps2sdk arbitrary"),
    6: ("_LoadExecPS2", "ps2sdk"),
    7: ("_ExecPS2", "ps2sdk"),
    8: ("ResumeT3IntrDispatch", "ps2sdk arbitrary"),
    9: ("RFU009", "ps2sdk RFU"),
    10: ("AddSbusIntcHandler", "ps2sdk"),
    11: ("RemoveSbusIntcHandler", "ps2sdk"),
    12: ("Interrupt2Iop", "ps2sdk"),
    13: ("SetVTLBRefillHandler", "ps2sdk"),
    14: ("SetVCommonHandler", "ps2sdk"),
    15: ("SetVInterruptHandler", "ps2sdk"),
    16: ("AddIntcHandler", "ps2sdk"),
    17: ("RemoveIntcHandler", "ps2sdk"),
    18: ("AddDmacHandler", "ps2sdk"),
    19: ("RemoveDmacHandler", "ps2sdk"),
    20: ("_EnableIntc", "ps2sdk"),
    21: ("_DisableIntc", "ps2sdk"),
    22: ("_EnableDmac", "ps2sdk"),
    23: ("_DisableDmac", "ps2sdk"),
    24: ("_SetAlarm", "ps2sdk"),
    25: ("_ReleaseAlarm", "ps2sdk"),
    252: ("SetAlarm", "ps2sdk"),
    32: ("CreateThread", "ps2sdk"),
    33: ("DeleteThread", "ps2sdk"),
    34: ("StartThread", "ps2sdk"),
    35: ("ExitThread", "ps2sdk"),
    36: ("ExitDeleteThread", "ps2sdk"),
    37: ("TerminateThread", "ps2sdk"),
    39: ("DisableDispatchThread", "ps2sdk"),
    40: ("EnableDispatchThread", "ps2sdk"),
    41: ("ChangeThreadPriority", "ps2sdk"),
    43: ("RotateThreadReadyQueue", "ps2sdk"),
    45: ("ReleaseWaitThread", "ps2sdk"),
    47: ("GetThreadId", "ps2sdk"),
    48: ("ReferThreadStatus", "ps2sdk"),
    50: ("SleepThread", "ps2sdk"),
    51: ("WakeupThread", "ps2sdk"),
    53: ("CancelWakeupThread", "ps2sdk"),
    55: ("SuspendThread", "ps2sdk"),
    57: ("ResumeThread", "ps2sdk"),
    59: ("RFU059 / JoinThread", "wiki other"),
    60: ("SetupThread", "ps2sdk alias RFU060"),
    61: ("SetupHeap", "ps2sdk alias RFU061"),
    62: ("EndOfHeap", "ps2sdk"),
    63: ("RFU063", "wiki other"),
    64: ("CreateSema", "ps2sdk"),
    65: ("DeleteSema", "ps2sdk"),
    66: ("SignalSema", "ps2sdk"),
    68: ("WaitSema", "ps2sdk"),
    69: ("PollSema", "ps2sdk"),
    71: ("ReferSemaStatus", "ps2sdk"),
    73: ("RFU073", "wiki other"),
    74: ("SetOsdConfigParam", "ps2sdk"),
    75: ("GetOsdConfigParam", "ps2sdk"),
    76: ("GetGsHParam", "ps2sdk"),
    77: ("GetGsVParam", "ps2sdk"),
    78: ("SetGsHParam", "ps2sdk"),
    79: ("SetGsVParam", "ps2sdk"),
    80: ("CreateEventFlag", "ps2sdk"),
    81: ("DeleteEventFlag", "ps2sdk"),
    82: ("SetEventFlag", "ps2sdk"),
    83: ("iSetEventFlag", "ps2sdk"),
    84: ("xlaunch / ClearEventFlag", "ps2sdk/wiki other"),
    85: ("PutTLBEntry / iClearEventFlag?", "uncertain wiki collision"),
    86: ("_SetTLBEntry / WaitEventFlag?", "uncertain wiki collision"),
    87: ("GetTLBEntry / PollEventFlag?", "uncertain wiki collision"),
    88: ("ProbeTLBEntry / iPollEventFlag?", "uncertain wiki collision"),
    89: ("ExpandScratchPad / ReferEventFlagStatus?", "uncertain wiki collision"),
    90: ("Copy", "ps2sdk"),
    91: ("GetEntryAddress", "ps2sdk"),
    92: ("EnableIntcHandler", "ps2sdk"),
    93: ("DisableIntcHandler", "ps2sdk"),
    94: ("EnableDmacHandler", "ps2sdk"),
    95: ("DisableDmacHandler", "ps2sdk"),
    96: ("KSeg0", "ps2sdk"),
    97: ("EnableCache", "ps2sdk"),
    98: ("DisableCache", "ps2sdk"),
    99: ("GetCop0", "ps2sdk"),
    100: ("FlushCache", "ps2sdk"),
    102: ("CpuConfig", "ps2sdk"),
    105: ("RFU105", "ps2sdk"),
    107: ("SifStopDma", "ps2sdk"),
    108: ("SetCPUTimerHandler", "ps2sdk"),
    109: ("SetCPUTimer", "ps2sdk"),
    110: ("SetOsdConfigParam2 / ForceRead?", "wiki other collision"),
    111: ("GetOsdConfigParam2 / ForceWrite?", "wiki other collision"),
    112: ("GsGetIMR", "ps2sdk"),
    113: ("GsPutIMR", "ps2sdk"),
    114: ("SetPgifHandler", "ps2sdk"),
    115: ("SetVSyncFlag", "ps2sdk"),
    116: ("SetSyscall", "ps2sdk"),
    117: ("_print / print", "ps2sdk/wiki other"),
    118: ("SifDmaStat", "ps2sdk"),
    119: ("SifSetDma", "ps2sdk"),
    120: ("SifSetDChain", "ps2sdk"),
    121: ("SifSetReg", "ps2sdk"),
    122: ("SifGetReg", "ps2sdk"),
    123: ("_ExecOSD / ExecOSD", "ps2sdk/wiki other"),
    124: ("Deci2Call", "ps2sdk"),
    125: ("PSMode", "ps2sdk"),
    126: ("MachineType", "ps2sdk"),
    127: ("GetMemorySize", "ps2sdk"),
    128: ("_GetGsDxDyOffset", "ps2sdk"),
    130: ("_InitTLB", "ps2sdk"),
    131: ("FindAddress", "ps2sdk"),
    133: ("SetMemoryMode", "ps2sdk"),
    134: ("GetMemoryMode", "ps2sdk"),
    135: ("ExecPSX", "ps2sdk"),
}

negative_map = {
    -26: "_iEnableIntc",
    -27: "_iDisableIntc",
    -28: "_iEnableDmac",
    -29: "_iDisableDmac",
    -30: "_iSetAlarm",
    -31: "_iReleaseAlarm",
    -253: "iSetAlarm",
    -255: "iReleaseAlarm",
    -38: "iTerminateThread",
    -42: "iChangeThreadPriority",
    -44: "_iRotateThreadReadyQueue",
    -46: "iReleaseWaitThread",
    -47: "_iGetThreadId",
    -49: "iReferThreadStatus",
    -52: "_iWakeupThread",
    -54: "iCancelWakeupThread",
    -56: "_iSuspendThread",
    -58: "iResumeThread",
    -67: "iSignalSema",
    -70: "iPollSema",
    -72: "iReferSemaStatus",
    -73: "iDeleteSema",
    -85: "iPutTLBEntry",
    -86: "iSetTLBEntry",
    -87: "iGetTLBEntry",
    -88: "iProbeTLBEntry",
    -92: "iEnableIntcHandler",
    -93: "iDisableIntcHandler",
    -94: "iEnableDmacHandler",
    -95: "iDisableDmacHandler",
    -103: "iGetCop0",
    -104: "iFlushCache",
    -106: "iCpuConfig",
    -112: "iGsGetIMR",
    -113: "iGsPutIMR",
    -118: "iSifDmaStat / isceSifDmaStat",
    -119: "iSifSetDma",
    -120: "iSifSetDChain / isceSifSetDChain"
}

candidate_re = re.compile(r"^addr=(?P<addr>0x[0-9A-Fa-f]+) v1=(?P<v1>-?\d+)$")
candidates = []
with CANDIDATES.open("r", encoding="utf-8") as f:
    for line in f:
        m = candidate_re.match(line.strip())
        if m:
            candidates.append((int(m.group("addr"), 16), int(m.group("v1"))))

syscalls = []
current_func = "unknown"
with GEN.open("r", encoding="utf-8", errors="replace") as f:
    lines = f.readlines()

for i, line in enumerate(lines):
    m = re.search(r"^// Function: (\S+)", line)
    if m:
        current_func = m.group(1)
    if "runtime->handleSyscall" not in line:
        continue
    addr = None
    v1_comment = ""
    for j in range(i, max(-1, i - 30), -1):
        cm = re.search(r"// 0x([0-9a-fA-F]+):", lines[j])
        if cm and addr is None:
            addr = int(cm.group(1), 16)
        if "$v1" in lines[j]:
            v1_comment = lines[j].strip()
            break
    candidate_v1 = next((v for a, v in candidates if a == addr), None)
    signed_v1 = candidate_v1 if candidate_v1 is not None else None
    if signed_v1 is not None and signed_v1 > 0x7FFFFFFF:
        signed_v1 -= 1 << 32
    name = None
    source = "unresolved"
    if signed_v1 is not None and signed_v1 >= 0 and signed_v1 in positive_map:
        name, source = positive_map[signed_v1]
    elif signed_v1 is not None and signed_v1 < 0 and signed_v1 in negative_map:
        name = negative_map[signed_v1]
        source = "ps2sdk"
    syscalls.append(
        {
            "addr": addr,
            "v1_unsigned": candidate_v1,
            "v1_signed": signed_v1,
            "func": current_func if addr is not None else "unknown",
            "v1_comment": v1_comment,
            "mapped_name": name or "",
            "source": source,
        }
    )

by_name = Counter(s["mapped_name"] for s in syscalls)
by_source = Counter(s["source"] for s in syscalls)
func_map = defaultdict(list)
for s in syscalls:
    func_map[s["func"]].append(s)

with OUT.open("w", encoding="utf-8") as out:
    out.write("R003 syscall $v1 classification\n")
    out.write(f"GEN={GEN}\nCANDIDATES={CANDIDATES}\n")
    out.write(f"CANDIDATE_COUNT={len(candidates)}\n")
    out.write(f"MATCHED_SYSCALL_CALLS={len(syscalls)}\n")
    out.write(f"UNMATCHED_CANDIDATE_ADDRESSES={sum(1 for c in candidates if c[0] not in {s['addr'] for s in syscalls})}\n")
    out.write("NOTE=PS2Runtime::handleSyscall() resolves syscall from $v1 when generated handleSyscall passes 0x0u.\n")
    out.write("\nBY_SOURCE\n")
    for source, count in by_source.most_common():
        out.write(f"{source}: {count}\n")
    out.write("\nBY_NAME_COUNTS\n")
    for name, count in by_name.most_common():
        out.write(f"{name or '<unresolved>'}: {count}\n")
    out.write("\nUNRESOLVED_VALUES\n")
    unresolved = [s for s in syscalls if not s["mapped_name"]]
    for s in sorted(unresolved, key=lambda x: (x["v1_signed"], x["addr"])):
        out.write(
            f"addr=0x{s['addr']:08X} func={s['func']} unsigned={s['v1_unsigned']} signed={s['v1_signed']} comment={s['v1_comment']}\n"
        )
    out.write("\nFUNCTION_SUMMARY_TOP\n")
    for func, items in sorted(func_map.items(), key=lambda kv: (-len(kv[1]), kv[0]))[:40]:
        names = Counter((x["mapped_name"] or f'<unresolved v1={x["v1_signed"]}>') for x in items)
        summaries = ", ".join(f"{name}:{cnt}" for name, cnt in names.most_common())
        out.write(f"{func} count={len(items)} {summaries}\n")

print(OUT)
