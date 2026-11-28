import re
import sys
from collections import Counter, defaultdict

log_path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\r004_gen_diag3_run45.log"
out_path = sys.argv[2] if len(sys.argv) > 2 else r"scratch\r004_gen_diag3_run45_summary.txt"

entry_counts = Counter()
state_counts = Counter()
handler_counts = Counter()
entry_samples = defaultdict(list)
state_samples = defaultdict(list)
handler_samples = defaultdict(list)
state_field_values = defaultdict(lambda: defaultdict(Counter))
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

field_re = re.compile(r"(\+[0-9A-Fa-f]+)=0x([0-9a-fA-F]+)")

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
                if len(entry_samples[m.group(1)]) < 8:
                    entry_samples[m.group(1)].append(line.rstrip())
        if line.startswith("[r004:gen-state]"):
            m = re.search(r"func=([^\s]+)", line)
            if m:
                func = m.group(1)
                state_counts[func] += 1
                if len(state_samples[func]) < 8:
                    state_samples[func].append(line.rstrip())
                for field, value in field_re.findall(line):
                    state_field_values[func][field][value.lower()] += 1
        if line.startswith("[r004:gen-handler]"):
            m = re.search(r"func=([^\s]+)", line)
            h = re.search(r"handler=0x([0-9a-fA-F]+)", line)
            if m:
                func = m.group(1)
                handler_counts[func] += 1
                if len(handler_samples[func]) < 8:
                    handler_samples[func].append(line.rstrip())
                if h:
                    state_field_values[func]["handler"][h.group(1).lower()] += 1

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"log={log_path}\n")
    out.write(f"max_tick={max_tick}\n")
    for key, value in counts.items():
        out.write(f"{key}={value}\n")
    out.write("gen_entry_counts:\n")
    for func, count in entry_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("gen_state_counts:\n")
    for func, count in state_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("gen_handler_counts:\n")
    for func, count in handler_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("gen_state_field_values:\n")
    for func, fields in state_field_values.items():
        out.write(f"  {func}:\n")
        for field, values in fields.items():
            out.write(f"    {field}:\n")
            for value, count in values.most_common(16):
                out.write(f"      0x{value} count={count}\n")
    out.write("gen_entry_samples:\n")
    for func, lines in entry_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write("gen_state_samples:\n")
    for func, lines in state_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write("gen_handler_samples:\n")
    for func, lines in handler_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write(f"last_tick={last_tick}\n")

print(out_path)
