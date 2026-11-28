import re
import sys
from collections import Counter, defaultdict

log_path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\r004_gen_diag6_run48.log"
out_path = sys.argv[2] if len(sys.argv) > 2 else r"scratch\r004_gen_diag6_run48_summary.txt"

dispatch_entry_counts = Counter()
dispatch_entry_samples = defaultdict(list)
dispatch_entry_obj_values = defaultdict(Counter)
dispatch_entry_state_values = defaultdict(Counter)
dispatch_entry_source_values = defaultdict(Counter)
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
        if line.startswith("[r004:dispatch-entry]"):
            obj = re.search(r"a0=0x([0-9a-fA-F]+)", line)
            state = re.search(r"\+8=0x([0-9a-fA-F]+)", line)
            source = re.search(r"source=0x([0-9a-fA-F]+)", line)
            dispatch_entry_counts["sub_002A45D0_0x2a45d0"] += 1
            if len(dispatch_entry_samples["sub_002A45D0_0x2a45d0"]) < 32:
                dispatch_entry_samples["sub_002A45D0_0x2a45d0"].append(line.rstrip())
            if obj:
                dispatch_entry_obj_values["sub_002A45D0_0x2a45d0"][obj.group(1).lower()] += 1
            if state:
                dispatch_entry_state_values["sub_002A45D0_0x2a45d0"][state.group(1).lower()] += 1
            if source:
                dispatch_entry_source_values["sub_002A45D0_0x2a45d0"][source.group(1).lower()] += 1

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"log={log_path}\n")
    out.write(f"max_tick={max_tick}\n")
    for key, value in counts.items():
        out.write(f"{key}={value}\n")
    out.write("dispatch_entry_counts:\n")
    for func, count in dispatch_entry_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("dispatch_entry_obj_values:\n")
    for func, values in dispatch_entry_obj_values.items():
        out.write(f"  {func}:\n")
        for value, count in values.most_common(16):
            out.write(f"    a0=0x{value} count={count}\n")
    out.write("dispatch_entry_state_values:\n")
    for func, values in dispatch_entry_state_values.items():
        out.write(f"  {func}:\n")
        for value, count in values.most_common(16):
            out.write(f"    +8=0x{value} count={count}\n")
    out.write("dispatch_entry_source_values:\n")
    for func, values in dispatch_entry_source_values.items():
        out.write(f"  {func}:\n")
        for value, count in values.most_common(16):
            out.write(f"    source=0x{value} count={count}\n")
    out.write("dispatch_entry_samples:\n")
    for func, lines in dispatch_entry_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write(f"last_tick={last_tick}\n")

print(out_path)
