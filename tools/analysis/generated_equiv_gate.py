#!/usr/bin/env python3
"""Generated-artifact equivalence gate for generated-part switches.

Before any generated-artifact switch (default-ON flip, generator change,
part replacement), compare the new parts directory against the current
baseline and fail fast on any difference that is not an explicitly
explained intentional change. This is the permanent regression guard
against the 2026-12-22 unify incident (100 ps2_stubs stub replacements
lost and 165 functions missing re-entry cases passed the harness and
were only caught by a 2-seat verify run with inBattle=0).

Hard gates (any failure exits 1):
- function set equality (names, per part and total)
- stub function set equality (bodies calling ps2_stubs::, per part)
- re-entry case coverage: new cases must cover every baseline case
- noinline count equality

Count-drift gate (checkpoint_due / direct-call counts): reported and
exits 1 unless --allow-count-drift "<reason>" is given; the reason is
printed so the intentional change is recorded in the run log.

Usage:
    python tools/analysis/generated_equiv_gate.py <new_dir> <baseline_dir> [--allow-count-drift "<reason>"]
"""
import re
import sys
from pathlib import Path

HDR = re.compile(r"^(__declspec\(noinline\) )?void ((?:sub_|entry_)[0-9A-Fa-f]+_0x[0-9A-Fa-f]+)\(")
CASE = re.compile(r"^\s*case (0x[0-9A-Fa-f]+u): goto label_([0-9A-Fa-f]+);")
DIRECT_CALL = re.compile(r"^\s*(?:sub_|entry_)[0-9A-Fa-f]+_0x[0-9A-Fa-f]+\(rdram, ctx, runtime\);")
GUARD = re.compile(r"eeCheckpointDue\(8u\)")


def split_functions(text: str):
    funcs = {}
    name = None
    noinline = False
    body = []
    for line in text.splitlines():
        m = HDR.match(line)
        if m:
            if name is not None:
                funcs[name] = (noinline, body)
            name, noinline, body = m.group(2), bool(m.group(1)), []
        elif name is not None:
            body.append(line)
    if name is not None:
        funcs[name] = (noinline, body)
    return funcs


def is_stub(body):
    return any("ps2_stubs::" in ln or "ps2_syscalls::" in ln for ln in body)


def cases_of(body):
    return {m.group(1) for line in body if (m := CASE.match(line))}


def direct_calls_of(body):
    return sum(1 for line in body if DIRECT_CALL.match(line))


def stats(funcs):
    return {
        "functions": len(funcs),
        "noinline": sum(1 for n, b in funcs.values() if n),
        "stubs": sorted(name for name, (_ni, b) in funcs.items() if is_stub(b)),
        "cases": sum(len(cases_of(b)) for _ni, b in funcs.values()),
        "direct_calls": sum(direct_calls_of(b) for _ni, b in funcs.values()),
        "checkpoint_due": sum(len(GUARD.findall("\n".join(b))) for _ni, b in funcs.values()),
    }


def main(argv):
    allow_reason = None
    if "--allow-count-drift" in argv:
        idx = argv.index("--allow-count-drift")
        allow_reason = argv[idx + 1] if idx + 1 < len(argv) else ""
        argv = argv[:idx] + argv[idx + 2:]
    args = argv
    if len(args) != 2:
        print("usage: generated_equiv_gate.py <new_dir> <baseline_dir> [--allow-count-drift \"<reason>\"]")
        return 2
    new_dir, base_dir = Path(args[0]), Path(args[1])
    failures = []
    total_new, total_base = {}, {}
    for part in sorted(new_dir.glob("ps2_recompiled_functions_part_*.cpp")):
        fn = split_functions(part.read_text(encoding="utf-8", errors="replace"))
        fb = split_functions((base_dir / part.name).read_text(encoding="utf-8", errors="replace"))
        sn, sb = stats(fn), stats(fb)
        for key in ("functions", "noinline", "cases", "direct_calls", "checkpoint_due"):
            total_new[key] = total_new.get(key, 0) + sn[key]
            total_base[key] = total_base.get(key, 0) + sb[key]
        if set(fn) != set(fb):
            failures.append(f"{part.name}: function set differs (new-only {sorted(set(fn)-set(fb))[:5]}, base-only {sorted(set(fb)-set(fn))[:5]})")
        if set(sn["stubs"]) != set(sb["stubs"]):
            failures.append(f"{part.name}: stub set differs (new-only {sorted(set(sn['stubs'])-set(sb['stubs']))[:5]}, base-only {sorted(set(sb['stubs'])-set(sn['stubs']))[:5]})")
        if sn["noinline"] != sb["noinline"]:
            failures.append(f"{part.name}: noinline {sn['noinline']} != baseline {sb['noinline']}")
        for name in sorted(set(fn) & set(fb)):
            missing = cases_of(fb[name][1]) - cases_of(fn[name][1])
            if missing:
                failures.append(f"{part.name} {name}: missing re-entry cases {sorted(missing)}")
    print(f"{'metric':<16} {'new':>8} {'baseline':>10} {'delta':>7}")
    count_drift = False
    for key in ("functions", "noinline", "cases", "direct_calls", "checkpoint_due"):
        delta = total_new.get(key, 0) - total_base.get(key, 0)
        if delta:
            count_drift = True
        print(f"{key:<16} {total_new.get(key, 0):>8} {total_base.get(key, 0):>10} {delta:>+7}")
    if count_drift and allow_reason is None:
        failures.append("checkpoint_due/direct_calls count drift without --allow-count-drift reason")
    if allow_reason is not None:
        print(f"count drift allowed: {allow_reason}")
    if failures:
        print(f"FAIL: {len(failures)} unexplained difference(s):")
        for f in failures[:30]:
            print(f"  - {f}")
        return 1
    print("PASS: generated parts equivalent to baseline (or count drift explicitly allowed).")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
