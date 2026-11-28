import re
import sys
from collections import Counter, defaultdict

log_path = sys.argv[1] if len(sys.argv) > 1 else r"scratch\r004_gen_diag4_run46.log"
out_path = sys.argv[2] if len(sys.argv) > 2 else r"scratch\r004_gen_diag4_run46_summary.txt"

entry_counts = Counter()
state_counts = Counter()
handler_counts = Counter()
call_site_counts = Counter()
call_handler_counts = Counter()
handler_store_counts = Counter()
call_site_samples = defaultdict(list)
call_handler_samples = defaultdict(list)
handler_store_samples = defaultdict(list)
call_handler_values = defaultdict(Counter)
handler_store_values = defaultdict(Counter)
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
        if line.startswith("[r004:gen-state]"):
            m = re.search(r"func=([^\s]+)", line)
            if m:
                state_counts[m.group(1)] += 1
        if line.startswith("[r004:gen-handler]"):
            m = re.search(r"func=([^\s]+)", line)
            if m:
                handler_counts[m.group(1)] += 1
        if line.startswith("[r004:call-site]"):
            m = re.search(r"func=([^\s]+)", line)
            if m:
                func = m.group(1)
                call_site_counts[func] += 1
                if len(call_site_samples[func]) < 16:
                    call_site_samples[func].append(line.rstrip())
        if line.startswith("[r004:call-handler]"):
            m = re.search(r"func=([^\s]+)", line)
            h = re.search(r"handler=0x([0-9a-fA-F]+)", line)
            if m:
                func = m.group(1)
                call_handler_counts[func] += 1
                if len(call_handler_samples[func]) < 16:
                    call_handler_samples[func].append(line.rstrip())
                if h:
                    call_handler_values[func][h.group(1).lower()] += 1
        if line.startswith("[r004:handler-store]"):
            m = re.search(r"func=([^\s]+)", line)
            t = re.search(r"tableEntry=0x([0-9a-fA-F]+)", line)
            if m:
                func = m.group(1)
                handler_store_counts[func] += 1
                if len(handler_store_samples[func]) < 16:
                    handler_store_samples[func].append(line.rstrip())
                if t:
                    handler_store_values[func][t.group(1).lower()] += 1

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
    out.write("call_site_counts:\n")
    for func, count in call_site_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("call_handler_counts:\n")
    for func, count in call_handler_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("handler_store_counts:\n")
    for func, count in handler_store_counts.most_common():
        out.write(f"  {func}={count}\n")
    out.write("call_handler_values:\n")
    for func, values in call_handler_values.items():
        out.write(f"  {func}:\n")
        for value, count in values.most_common(16):
            out.write(f"    0x{value} count={count}\n")
    out.write("handler_store_values:\n")
    for func, values in handler_store_values.items():
        out.write(f"  {func}:\n")
        for value, count in values.most_common(16):
            out.write(f"    0x{value} count={count}\n")
    out.write("call_site_samples:\n")
    for func, lines in call_site_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write("call_handler_samples:\n")
    for func, lines in call_handler_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write("handler_store_samples:\n")
    for func, lines in handler_store_samples.items():
        out.write(f"  {func}:\n")
        for line in lines:
            out.write(f"    {line}\n")
    out.write(f"last_tick={last_tick}\n")

print(out_path)
