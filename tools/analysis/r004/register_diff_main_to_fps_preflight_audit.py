import argparse, pathlib, re

reg_re = re.compile(r"g_ps2RecompiledFunctionTable\[\d+\] = ((?:sub_|FUN_)[0-9A-Za-z_]+_0x[0-9A-Fa-f]+); // (0x[0-9a-fA-F]+)")
cand_re = re.compile(r"^(0x[0-9a-fA-F]{1,8}).*part=(ps2_recompiled_functions_part_\d+\.cpp).*main_symbol=((?:sub_|FUN_)[0-9A-Za-z_]+_0x[0-9A-Fa-f]+)")
switch_re = re.compile(r"switch\s*\(ctx->pc\)\s*\{")
header_re = re.compile(r"^void ((?:sub_|FUN_)[0-9A-Za-z_]+_0x([0-9A-Fa-f]+))\(uint8_t\* rdram")
instr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}):")


def registered(path):
    out = {}
    for line in pathlib.Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        m = reg_re.search(line)
        if m:
            out[int(m.group(2), 16)] = m.group(1)
    return out


def part_func_info(part):
    if not part.exists():
        return None
    headers = []
    instrs = []
    switch_seen_for_header = {}
    for i, line in enumerate(part.read_text(encoding="utf-8", errors="replace").splitlines()):
        m = header_re.match(line)
        if m:
            headers.append((i, m.group(1), int(m.group(2), 16)))
            switch_seen_for_header[i] = False
            continue
        if switch_re.search(line) and headers:
            switch_seen_for_header[headers[-1][0]] = True
            continue
        m = instr_re.match(line)
        if m:
            instrs.append((i, int(m.group(1), 16)))
    return {"headers": headers, "instrs": instrs, "switch": switch_seen_for_header}


def containing_header(info, instr_idx):
    best = None
    for idx, symbol, start in info["headers"]:
        if idx < instr_idx:
            best = (idx, symbol, start)
        else:
            break
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--candidate", required=True)
    ap.add_argument("--fps-register", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
    ap.add_argument("--fps-gen", default="scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated")
    ap.add_argument("--out", required=True)
    ap.add_argument("--excluded-out", required=True)
    ap.add_argument("--summary-out", required=True)
    args = ap.parse_args()

    fps_reg = registered(args.fps_register)
    gen = pathlib.Path(args.fps_gen)
    caches = {}
    candidates = []
    excluded = []
    counts = {}

    for line in pathlib.Path(args.candidate).read_text(encoding="utf-8", errors="replace").splitlines():
        m = cand_re.search(line)
        if not m:
            continue
        addr = int(m.group(1), 16)
        part_name = m.group(2)
        main_symbol = m.group(3)
        main_symbol_start = int(main_symbol.rsplit("_0x", 1)[1], 16)

        if addr % 4:
            excluded.append((addr, part_name, main_symbol, "UNALIGNED"))
            continue
        if addr in fps_reg:
            excluded.append((addr, part_name, main_symbol, "ALREADY_REGISTERED"))
            continue

        info = caches.get(part_name)
        if info is None:
            info = part_func_info(gen / part_name)
            caches[part_name] = info

        if info is None:
            excluded.append((addr, part_name, main_symbol, "PART_MISSING"))
            continue

        instr_idx = None
        for i, a in info["instrs"]:
            if a == addr:
                instr_idx = i
                break
        if instr_idx is None:
            excluded.append((addr, part_name, main_symbol, "NO_INSTRUCTION_COMMENT"))
            continue

        h = containing_header(info, instr_idx)
        if h is None:
            excluded.append((addr, part_name, main_symbol, "NO_CONTAINING_FUNCTION"))
            continue

        header_idx, fps_symbol, fps_start = h
        if fps_start != main_symbol_start:
            excluded.append((addr, part_name, main_symbol, f"BLOCK_START_MISMATCH fps_start=0x{fps_start:x}"))
            continue
        if not info["switch"].get(header_idx, False):
            excluded.append((addr, part_name, main_symbol, "SWITCH_MISSING"))
            continue

        candidates.append((addr, part_name, main_symbol, fps_symbol))

    candidates.sort(key=lambda x: x[0])
    excluded.sort(key=lambda x: x[0])

    out = pathlib.Path(args.out)
    header = (
        f"gen={args.fps_gen}\n"
        "run=register_diff_main_to_fps_preflight_audit\n"
        f"candidate_count={len(candidates)}\n"
        "verdict_counts={'REGISTER_BLOCK_ENTRY': %d}\n" % len(candidates)
        + "\n"
    )
    body = []
    for addr, part_name, main_symbol, fps_symbol in candidates:
        body.append(
            f"0x{addr:08X} registered=False code_loc=True func_start=False case=False label=False "
            f"verdict=REGISTER_BLOCK_ENTRY source=register_diff_main_to_fps_preflight_audit "
            f"confirmed_by_runtime_target=False hits=0 part={part_name} main_symbol={main_symbol} fps_symbol={fps_symbol}"
        )
    out.write_text(header + "\n".join(body) + "\n", encoding="utf-8")

    ex = pathlib.Path(args.excluded_out)
    ex_lines = [
        f"excluded_count={len(excluded)}",
        *[f"EXCLUDED 0x{addr:08x} part={part_name} main_symbol={main_symbol} reason={reason}" for addr, part_name, main_symbol, reason in excluded]
    ]
    ex.write_text("\n".join(ex_lines) + "\n", encoding="utf-8")

    summary = pathlib.Path(args.summary_out)
    summary_lines = [
        f"candidate_in={len(candidates) + len(excluded)}",
        f"eligible_count={len(candidates)}",
        f"excluded_count={len(excluded)}",
    ]
    by_reason = {}
    for _, _, _, reason in excluded:
        by_reason[reason.split()[0]] = by_reason.get(reason.split()[0], 0) + 1
    for reason, count in sorted(by_reason.items()):
        summary_lines.append(f"excluded_reason {reason} {count}")
    summary.write_text("\n".join(summary_lines) + "\n", encoding="utf-8")

    print(f"candidate_in={len(candidates) + len(excluded)}")
    print(f"eligible_count={len(candidates)}")
    print(f"excluded_count={len(excluded)}")
    for reason, count in sorted(by_reason.items()):
        print(f"excluded_reason={reason} {count}")
    print(f"out={out}")
    print(f"excluded_out={ex}")
    print(f"summary_out={summary}")


if __name__ == "__main__":
    main()
