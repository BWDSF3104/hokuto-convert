import re
import sys
from collections import Counter, defaultdict

log_path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\r004_gen_diag8_run50.log"
out_path = sys.argv[2] if len(sys.argv) > 2 else r"scratch\r004_gen_diag8_run50_summary.txt"

tick_counts = Counter()
tick_samples = defaultdict(list)
tick_gpobj_values = defaultdict(Counter)
tick_obj_values = defaultdict(Counter)
tick_state_values = defaultdict(Counter)
tick_c_values = defaultdict(Counter)
tick_14_values = defaultdict(Counter)
last_tick = ""
tick_re = re.compile(r"\[run:tick\] tick=(\d+)")
dispatch_entry_re = re.compile(r"\[r004:dispatch-entry\] target=0x([0-9a-fA-F]+)")
dispatch_entry_state_re = re.compile(r"\[r004:dispatch-entry\] target=0x([0-9a-fA-F]+).*\+8=0x([0-9a-fA-F]+)")
missing_target_re = re.compile(r"\[EeScheduler:missing-target\] thread=(\d+) entry=0x([0-9a-fA-F]+)(?: pc=0x([0-9a-fA-F]+))? branch_pc=0x([0-9a-fA-F]+) ra=0x([0-9a-fA-F]+)")
dispatch_entry_targets = Counter()
dispatch_entry_states = Counter()
missing_target_samples = []
max_tick = 0
counts = {
    "target_candidates": 0,
    "dl_returns": 0,
    "mgr_create": 0,
    "alloc_fails": 0,
    "heap_guards": 0,
    "dispatch_entries": 0,
    "scheduler_missing_targets": 0,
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
        if line.startswith("[r004:dispatch-entry]"):
            counts["dispatch_entries"] += 1
            m = dispatch_entry_re.search(line)
            if m:
                dispatch_entry_targets[m.group(1).lower()] += 1
            m = dispatch_entry_state_re.search(line)
            if m:
                dispatch_entry_states[f"target=0x{m.group(1).lower()} +8=0x{m.group(2).lower()}"] += 1
        if line.startswith("[EeScheduler:missing-target]"):
            counts["scheduler_missing_targets"] += 1
            if len(missing_target_samples) < 10:
                m = missing_target_re.search(line)
                if m:
                    pc = f" pc=0x{m.group(3)}" if m.group(3) else ""
                    missing_target_samples.append(f"thread={m.group(1)} entry=0x{m.group(2)}{pc} branch_pc=0x{m.group(4)} ra=0x{m.group(5)}")
                else:
                    missing_target_samples.append(line.rstrip())
        if line.startswith("[run:tick]"):
            last_tick = line.rstrip()
            m = tick_re.search(line)
            if m:
                max_tick = max(max_tick, int(m.group(1)))
        if line.startswith("[r004:dispatch-tick]"):
            key = "sub_002A45D0_0x2a46b0"
            tick_counts[key] += 1
            if len(tick_samples[key]) < 64:
                tick_samples[key].append(line.rstrip())
            gpobj = re.search(r"gpObj=0x([0-9a-fA-F]+)", line)
            obj = re.search(r"obj=0x([0-9a-fA-F]+)", line)
            state = re.search(r"\+8=0x([0-9a-fA-F]+)", line)
            c = re.search(r"\+C=0x([0-9a-fA-F]+)", line)
            v14 = re.search(r"\+14=0x([0-9a-fA-F]+)", line)
            if gpobj:
                tick_gpobj_values[key][gpobj.group(1).lower()] += 1
            if obj:
                tick_obj_values[key][obj.group(1).lower()] += 1
            if state:
                tick_state_values[key][state.group(1).lower()] += 1
            if c:
                tick_c_values[key][c.group(1).lower()] += 1
            if v14:
                tick_14_values[key][v14.group(1).lower()] += 1

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"log={log_path}\n")
    out.write(f"max_tick={max_tick}\n")
    for key, value in counts.items():
        out.write(f"{key}={value}\n")
    out.write("dispatch_entry_targets:\n")
    for target, count in dispatch_entry_targets.most_common():
        out.write(f"  target=0x{target} count={count}\n")
    out.write("dispatch_entry_states:\n")
    for state, count in dispatch_entry_states.most_common():
        out.write(f"  {state} count={count}\n")
    out.write("missing_target_samples:\n")
    for sample in missing_target_samples:
        out.write(f"  {sample}\n")
    out.write("dispatch_tick_counts:\n")
    for key, count in tick_counts.most_common():
        out.write(f"  {key}={count}\n")
    out.write("dispatch_tick_gpobj_values:\n")
    for key, values in tick_gpobj_values.items():
        out.write(f"  {key}:\n")
        for value, count in values.most_common(16):
            out.write(f"    gpObj=0x{value} count={count}\n")
    out.write("dispatch_tick_obj_values:\n")
    for key, values in tick_obj_values.items():
        out.write(f"  {key}:\n")
        for value, count in values.most_common(16):
            out.write(f"    obj=0x{value} count={count}\n")
    out.write("dispatch_tick_state_values:\n")
    for key, values in tick_state_values.items():
        out.write(f"  {key}:\n")
        for value, count in values.most_common(16):
            out.write(f"    +8=0x{value} count={count}\n")
    out.write("dispatch_tick_plusC_values:\n")
    for key, values in tick_c_values.items():
        out.write(f"  {key}:\n")
        for value, count in values.most_common(16):
            out.write(f"    +C=0x{value} count={count}\n")
    out.write("dispatch_tick_plus14_values:\n")
    for key, values in tick_14_values.items():
        out.write(f"  {key}:\n")
        for value, count in values.most_common(16):
            out.write(f"    +14=0x{value} count={count}\n")
    out.write("dispatch_tick_samples:\n")
    for key, lines in tick_samples.items():
        out.write(f"  {key}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write(f"last_tick={last_tick}\n")

print(out_path)
