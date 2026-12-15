import argparse, pathlib, re, glob

GEN_DEFAULT = pathlib.Path("scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated")
REG_DEFAULT = pathlib.Path("scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp")
instr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): (\S+)\s+(.*)$")
jr_re = re.compile(r"^\s*// 0x([0-9a-fA-F]{1,8}): 0x3e00008\s+jr\s+\$ra")
target_re = re.compile(r"target=(0x[0-9a-fA-F]+)")
reg_re = re.compile(r"// (0x[0-9a-fA-F]{1,8})\s*$")

ap = argparse.ArgumentParser()
ap.add_argument("--gen", default=str(GEN_DEFAULT))
ap.add_argument("--register", default=str(REG_DEFAULT))
ap.add_argument("--logs", default="scratch/main_capture_fullenv_*_run*.log")
ap.add_argument("--out", required=True)
args = ap.parse_args()

gen = pathlib.Path(args.gen)
jr_addrs = set()
func_start = {}
for part in sorted(gen.glob("ps2_recompiled_functions_part_*.cpp")):
    cur = None
    for line in part.read_text(encoding="utf-8", errors="replace").splitlines():
        fm = re.match(r"^void ((?:sub_|FUN_)[0-9A-Za-z_]+_0x([0-9A-Fa-f]+))\(uint8_t\* rdram", line)
        if fm:
            cur = int(fm.group(2), 16)
        m = jr_re.match(line)
        if m:
            addr = int(m.group(1), 16)
            jr_addrs.add(addr)
            func_start[addr] = (part.name, cur)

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
                addr = int(m.group(1), 16)
                rec = targets.setdefault(addr, {"hits": 0, "logs": set(), "kind": set()})
                rec["hits"] += 1
                rec["logs"].add(pathlib.Path(log_path).name)
                if "kind=" in line:
                    kind_m = re.search(r"kind=([A-Za-z]+)", line)
                    if kind_m:
                        rec["kind"].add(kind_m.group(1))

unregistered_runtime_return_stub = []
for addr, rec in sorted(targets.items()):
    if addr in registered:
        continue
    if addr in jr_addrs:
        part, fs = func_start.get(addr, ("", None))
        unregistered_runtime_return_stub.append((addr, part, fs, rec["hits"], sorted(rec["logs"]), sorted(rec["kind"])))

out = pathlib.Path(args.out)
out.write_text("\n".join([
    f"logs={args.logs}",
    f"runtime_return_stub_candidates_count={len(unregistered_runtime_return_stub)}",
    f"runtime_missing_targets_count={len(targets)}",
    "",
    *[
        "0x{a:08x} registered=False verdict=REGISTER_BLOCK_ENTRY source=runtime_missing_target+static_return_stub confirmed_by_runtime_target=True hits={h} part={p} func_start=0x{f:x} logs={logs} kinds={kinds}".format(
            a=a, h=h, p=p, f=f if f is not None else 0, logs=",".join(logs), kinds=",".join(kinds)
        )
        for a, p, f, h, logs, kinds in unregistered_runtime_return_stub
    ]
]) + "\n", encoding="utf-8")
print(f"runtime_return_stub_candidates_count={len(unregistered_runtime_return_stub)}")
print(f"runtime_missing_targets_count={len(targets)}")
print(f"out={out}")
