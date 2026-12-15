import argparse, pathlib, re, glob

GEN_DEFAULT = pathlib.Path("scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated")
REG_DEFAULT = pathlib.Path("scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
jr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): 0x3e00008\s+jr\s+\$ra")
target_re = re.compile(r"target=(0x[0-9a-fA-F]+)")
reg_re = re.compile(r"// (0x[0-9a-fA-F]+)\s*$")

ap = argparse.ArgumentParser()
ap.add_argument("--gen", default=str(GEN_DEFAULT))
ap.add_argument("--register", default=str(REG_DEFAULT))
ap.add_argument("--logs", default="scratch/main_capture_fullenv_*_run*.log")
ap.add_argument("--out", required=True)
args = ap.parse_args()

jr_addrs = set()
part_of = {}
for part in sorted(pathlib.Path(args.gen).glob("ps2_recompiled_functions_part_*.cpp")):
    for line in part.read_text(encoding="utf-8", errors="replace").splitlines():
        m = jr_re.match(line)
        if m:
            a = int(m.group(1), 16)
            jr_addrs.add(a)
            part_of[a] = part.name

registered = set()
for line in pathlib.Path(args.register).read_text(encoding="utf-8", errors="replace").splitlines():
    m = reg_re.search(line)
    if m:
        registered.add(int(m.group(1), 16))

targets = {}
for log_path in sorted(glob.glob(args.logs)):
    for line in pathlib.Path(log_path).read_text(encoding="utf-8", errors="replace").splitlines():
        if "missing-target" in line:
            for m in target_re.finditer(line):
                a = int(m.group(1), 16)
                rec = targets.setdefault(a, {"hits": 0, "logs": set(), "kinds": set()})
                rec["hits"] += 1
                rec["logs"].add(pathlib.Path(log_path).name)
                km = re.search(r"kind=([A-Za-z]+)", line)
                if km:
                    rec["kinds"].add(km.group(1))

historical = sorted([(a, part_of.get(a, ""), rec["hits"], sorted(rec["logs"]), sorted(rec["kinds"]), a in registered) for a, rec in targets.items() if a in jr_addrs])
out = pathlib.Path(args.out)
lines = [
    f"logs={args.logs}",
    f"runtime_return_stub_historical_count={len(historical)}",
    f"runtime_missing_target_count={len(targets)}",
    f"current_unregistered_runtime_return_stub_count={sum(1 for a, *_ in historical if not a in registered)}",
    "",
    *[f"0x{a:08x} part={p} hits={h} registered={r} logs={','.join(logs)} kinds={','.join(kinds)}" for a, p, h, logs, kinds, r in historical],
]
out.write_text("\n".join(lines) + "\n", encoding="utf-8")
print("\n".join(lines[:6]))
