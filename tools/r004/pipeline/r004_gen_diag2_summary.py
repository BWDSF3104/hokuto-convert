import re
import sys
from collections import Counter, defaultdict

log_path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\r004_gen_diag2_run44.log"
out_path = sys.argv[2] if len(sys.argv) > 2 else r"scratch\r004_gen_diag2_run44_summary.txt"

entry_counts = Counter()
obj_counts = Counter()
dispatch_counts = Counter()
dispatch_by_state = defaultdict(Counter)
obj_by_func = defaultdict(list)
dispatch_by_func = defaultdict(list)
last_tick = ""
tick_re = re.compile(r"\[run:tick\] tick=(\d+)")
max_tick = 0
counts = {
    "target_candidates": 0,
    "dl_returns": 0,
    "mgr_create": 0,
    "alloc_fails": 0,
    "heap_guards": 0,
}

with open(log_path, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        if "[guestMalloc:target-candidate]" in line:
            counts["target_candidates"] += 1
        if "[r010:dl-return]" in line:
            counts["dl_returns"] += 1
        if "[r010:mgr-create]" in line:
            counts["mgr_create"] += 1
        if "[r010:alloc-fail]" in line:
            counts["alloc_fails"] += 1
        if "[r010:heap-guard]" in line:
            counts["heap_guards"] += 1
        if line.startswith("[run:tick]"):
            last_tick = line.rstrip()
            m = tick_re.search(line)
            if m:
                max_tick = max(max_tick, int(m.group(1)))
        if line.startswith("[r004:gen-entry]"):
            m = re.search(r"func=([^\s]+)", line)
            if m:
                entry_counts[m.group(1)] += 1
        if line.startswith("[r004:gen-obj]"):
            m = re.search(r"func=([^\s]+)", line)
            if m:
                obj_counts[m.group(1)] += 1
                if len(obj_by_func[m.group(1)]) < 8:
                    obj_by_func[m.group(1)].append(line.rstrip())
        if line.startswith("[r004:gen-dispatch]"):
            m = re.search(r"func=([^\s]+)", line)
            v = re.search(r"\+8=0x([0-9a-fA-F]+)", line)
            if m:
                dispatch_counts[m.group(1)] += 1
                if len(dispatch_by_func[m.group(1)]) < 8:
                    dispatch_by_func[m.group(1)].append(line.rstrip())
            if m and v:
                dispatch_by_state[m.group(1)][v.group(1).lower()] += 1

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"log={log_path}\n")
    out.write(f"max_tick={max_tick}\n")
    for key, value in counts.items():
        out.write(f"{key}={value}\n")
    out.write("gen_entry_counts:\n")
    for func, count in entry_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("gen_obj_counts:\n")
    for func, count in obj_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("gen_dispatch_counts:\n")
    for func, count in dispatch_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("gen_dispatch_by_plus8:\n")
    for func, states in dispatch_by_state.items():
        out.write(f"  {func}:\n")
        for state, count in states.most_common():
            out.write(f"    +8=0x{state} count={count}\n")
    out.write("gen_obj_samples:\n")
    for func, lines in obj_by_func.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write("gen_dispatch_samples:\n")
    for func, lines in dispatch_by_func.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write(f"last_tick={last_tick}\n")

print(out_path)
