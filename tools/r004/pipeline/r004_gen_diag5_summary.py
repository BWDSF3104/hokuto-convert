import re
import sys
from collections import Counter, defaultdict

log_path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\r004_gen_diag5_run47.log"
out_path = sys.argv[2] if len(sys.argv) > 2 else r"scratch\r004_gen_diag5_run47_summary.txt"

dispatch_counts = Counter()
dispatch_samples = defaultdict(list)
dispatch_state_values = defaultdict(Counter)
dispatch_obj_values = defaultdict(Counter)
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
        if line.startswith("[r004:dispatch-block]"):
            m = re.search(r"func=([^\s]+)", line)
            obj = re.search(r"obj=0x([0-9a-fA-F]+)", line)
            state = re.search(r"\+8=0x([0-9a-fA-F]+)", line)
            if m:
                func = m.group(1)
                dispatch_counts[func] += 1
                if len(dispatch_samples[func]) < 32:
                    dispatch_samples[func].append(line.rstrip())
                if obj:
                    dispatch_obj_values[func][obj.group(1).lower()] += 1
                if state:
                    dispatch_state_values[func][state.group(1).lower()] += 1

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"log={log_path}\n")
    out.write(f"max_tick={max_tick}\n")
    for key, value in counts.items():
        out.write(f"{key}={value}\n")
    out.write("dispatch_block_counts:\n")
    for func, count in dispatch_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("dispatch_block_obj_values:\n")
    for func, values in dispatch_obj_values.items():
        out.write(f"  {func}:\n")
        for value, count in values.most_common(16):
            out.write(f"    0x{value} count={count}\n")
    out.write("dispatch_block_state_values:\n")
    for func, values in dispatch_state_values.items():
        out.write(f"  {func}:\n")
        for value, count in values.most_common(16):
            out.write(f"    +8=0x{value} count={count}\n")
    out.write("dispatch_block_samples:\n")
    for func, lines in dispatch_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write(f"last_tick={last_tick}\n")

print(out_path)
