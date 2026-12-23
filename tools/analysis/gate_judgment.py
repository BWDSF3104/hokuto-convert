#!/usr/bin/env python3
"""One-shot hot-cluster exclusive-share gate judgment.

Chains the existing pieces into a single entry point:

  fill_crosscheck.py (battle-window pc_excl_top -> excl_us / share_pct /
  sampled dyn_call_count, seat-averaged x61)
    -> static fill from the generated parts (read-only):
       GPR read/write counts, blocks (label_ split), direct-call edges,
       dispatch_safe (dispatchGuestBranch outside STRICT regions),
       boundary sites (direct calls + dispatch + returns + eeCheckpointDue)
       -> materialize_boundary_freq (static sites per invocation; proxy,
       not used by the gate)
       spills via apply_gpr_shadow.py on trial copies (top --top by excl_us)
       max_live_gpr via gpr_liveness_estimate.py (top --top by excl_us)
    -> hot_cluster_crosscheck.py (eligibility + exclusive-share gate)

Writes the filled CSV (default docs/ai/tmp/hot_cluster_crosscheck_filled.csv)
and propagates the judge exit code (0 = PASS/MARGINAL, 2 = STOP).

Usage:
  python tools/analysis/gate_judgment.py <generated_dir> <seat1_err.log> [seat2_err.log] [--out FILE] [--top N] [--skip-transform]

--skip-transform skips the spill/liveness estimation (spills=0,
max_live_gpr=0) for dry runs on dummy data only; real judgments must
run without it.

Live generated is never modified: spill trials are copies in
docs/ai/tmp and are deleted afterwards.
"""
import ast, csv, io, re, shutil, subprocess, sys
from collections import defaultdict
from pathlib import Path

HDR = re.compile(r"^(__declspec\(noinline\) )?void ((?:sub_|entry_)[0-9A-Fa-f]+_0x[0-9A-Fa-f]+)\(")
LABEL = re.compile(r"^(\s*)(label_[0-9A-Fa-f]+):")
DIRECT = re.compile(r"^\s*((?:sub_|entry_)[0-9A-Fa-f]+_0x[0-9A-Fa-f]+)\(rdram, ctx, runtime\);")
READ_MACRO = re.compile(r"\bGPR_(?:VEC|U32|S32|U64|S64|F32|F64)\s*\(\s*ctx\s*,")
WRITE_MACRO = re.compile(r"\bSET_GPR_(?:VEC|U32|S32|U64|S64|F32|F64|ZE32|Z64)\s*\(\s*ctx\s*,")
DISPATCH = re.compile(r"\bdispatchGuestBranch\s*\(")
RETURN = re.compile(r"^\s*return\s*;")
CHECKPOINT = re.compile(r"\beeCheckpointDue\b")
TMP = Path("docs/ai/tmp")


def split_functions(text):
    funcs, name, body = {}, None, []
    for line in text.splitlines():
        m = HDR.match(line)
        if m:
            if name is not None:
                funcs[name] = body
            name, body = m.group(2), []
        elif name is not None:
            body.append(line)
    if name is not None:
        funcs[name] = body
    return funcs


def load_bodies(gen_dir):
    """function name -> (part filename, body lines)."""
    out = {}
    for part in sorted(Path(gen_dir).glob("ps2_recompiled_functions_part_*.cpp")):
        for name, body in split_functions(part.read_text(encoding="utf-8", errors="replace")).items():
            out[name] = (part.name, body)
    return out


def dispatch_outside_strict(body):
    in_strict = False
    for line in body:
        s = line.strip()
        if s.startswith("#if") and "PS2X_STRICT_RETURN_DIAGNOSTICS" in s:
            in_strict = True
        elif in_strict and (s.startswith("#else") or s.startswith("#elif")):
            in_strict = False
        elif in_strict and s.startswith("#endif"):
            in_strict = False
        elif not in_strict and "dispatchGuestBranch" in line:
            return True
    return False


def block_count(body):
    n, cur = 0, []
    for ln in body:
        if LABEL.match(ln) and cur:
            n += 1
            cur = [ln]
        else:
            cur.append(ln)
    return n + (1 if cur else 0)


def static_fill(body):
    text = "\n".join(body)
    reads = len(READ_MACRO.findall(text))
    writes = len(WRITE_MACRO.findall(text))
    edges = len([ln for ln in body if DIRECT.match(ln)])
    boundary = edges + len(DISPATCH.findall(text)) + len([ln for ln in body if RETURN.match(ln)]) + len(CHECKPOINT.findall(text))
    return {
        "gpr_read_count": reads,
        "gpr_write_count": writes,
        "blocks": block_count(body),
        "direct_call_edge_count": edges,
        "dispatch_safe": 0 if dispatch_outside_strict(body) else 1,
        "materialize_boundary_freq": boundary,
    }


def estimate_spills(gen_dir, name, part_name):
    """Run apply_gpr_shadow on a trial copy; return spill count or None."""
    src = Path(gen_dir) / part_name
    trial = TMP / f"gate_trial_{name}.cpp"
    shutil.copyfile(src, trial)
    try:
        r = subprocess.run(["python", "docs/ai/tmp/apply_gpr_shadow.py", str(trial), name],
                           capture_output=True, text=True, timeout=300)
        if r.returncode != 0:
            print(f"WARN: shadow transform failed for {name}: {r.stdout.strip()} {r.stderr.strip()[:160]}", file=sys.stderr)
            return None
        m = re.search(r":\s*(\{.*\})\s*$", r.stdout.strip())
        if not m:
            print(f"WARN: unparsable shadow stats for {name}: {r.stdout.strip()[:160]}", file=sys.stderr)
            return None
        return int(ast.literal_eval(m.group(1))["spills"])
    except subprocess.TimeoutExpired:
        print(f"WARN: shadow transform timeout for {name}", file=sys.stderr)
        return None
    finally:
        trial.unlink(missing_ok=True)


def estimate_max_live(gen_dir, targets_by_part):
    """targets_by_part: part filename -> [function names]. Returns {name: max_live}."""
    out = {}
    for part_name, names in targets_by_part.items():
        if not names:
            continue
        r = subprocess.run(["python", "docs/ai/tmp/gpr_liveness_estimate.py",
                            str(Path(gen_dir) / part_name), *names],
                           capture_output=True, text=True, timeout=300)
        current = None
        for ln in r.stdout.splitlines():
            if ln.startswith("=== "):
                current = ln[4:].rstrip("=").strip()
            m = re.search(r"max live_in=(\d+).*max live_out=(\d+)", ln)
            if m and current:
                out[current] = max(int(m.group(1)), int(m.group(2)))
        for n in names:
            out.setdefault(n, 0)
    return out


def main(argv):
    args, opts, i = [], {}, 1
    while i < len(argv):
        a = argv[i]
        if a.startswith("--"):
            if "=" in a:
                k, v = a.split("=", 1)
                opts[k] = v
            elif i + 1 < len(argv) and not argv[i + 1].startswith("--"):
                opts[a] = argv[i + 1]
                i += 1
            else:
                opts[a] = True
        else:
            args.append(a)
        i += 1
    if len(args) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    gen_dir, logs = args[0], args[1:]
    out_path = Path(opts.get("--out", "docs/ai/tmp/hot_cluster_crosscheck_filled.csv"))
    top_n = int(opts.get("--top", 10))
    skip_transform = bool(opts.get("--skip-transform"))

    r = subprocess.run(["python", "docs/ai/tmp/fill_crosscheck.py", gen_dir, *logs],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print("fill_crosscheck.py failed:\n" + r.stderr, file=sys.stderr)
        return 2
    rows = list(csv.DictReader(io.StringIO(r.stdout)))
    if not rows:
        print("no pc_excl_top rows found in seat logs", file=sys.stderr)
        return 2

    bodies = load_bodies(gen_dir)
    for row in rows:
        if row["function"] in bodies:
            row.update({k: v for k, v in static_fill(bodies[row["function"]][1]).items()})
        else:
            print(f"WARN: {row['function']} not found in generated parts", file=sys.stderr)
            row.update({"gpr_read_count": 0, "gpr_write_count": 0, "blocks": 0,
                        "direct_call_edge_count": 0, "dispatch_safe": 0, "materialize_boundary_freq": 0})
        row["spills"] = 0
        row["max_live_gpr"] = 0
        row["direct_call_edge_us"] = 0

    if not skip_transform and top_n > 0:
        top = rows[:top_n]
        for row in top:
            if row["function"] in bodies:
                spills = estimate_spills(gen_dir, row["function"], bodies[row["function"]][0])
                row["spills"] = 999 if spills is None else spills  # unmeasurable -> ineligible
        by_part = defaultdict(list)
        for row in top:
            if row["function"] in bodies:
                by_part[bodies[row["function"]][0]].append(row["function"])
        for name, val in estimate_max_live(gen_dir, by_part).items():
            for row in rows:
                if row["function"] == name:
                    row["max_live_gpr"] = val

    fields = ["function", "part", "excl_us", "share_pct", "dyn_call_count", "gpr_read_count",
              "gpr_write_count", "materialize_boundary_freq", "max_live_gpr",
              "direct_call_edge_count", "direct_call_edge_us", "dispatch_safe", "blocks", "spills"]
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", newline="", encoding="utf-8") as fh:
        w = csv.DictWriter(fh, fieldnames=fields, extrasaction="ignore")
        w.writeheader()
        w.writerows(rows)
    print(f"filled_csv={out_path} rows={len(rows)}", file=sys.stderr)
    judge = subprocess.run(["python", "docs/ai/tmp/hot_cluster_crosscheck.py", str(out_path)])
    return judge.returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv))
