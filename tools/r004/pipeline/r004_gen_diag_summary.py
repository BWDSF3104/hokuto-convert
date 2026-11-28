from pathlib import Path
import re
from collections import Counter

LOG = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\r004_gen_diag_run43.log")
OUT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch\r004_gen_diag_run43_summary.txt")

entry_re = re.compile(r"\[r004:gen-entry\] func=([^ ]+)")
obj_re = re.compile(r"\[r004:gen-obj\] func=([^ ]+)")
task_re = re.compile(r"\[r004:gen-task\]")
tick_re = re.compile(r"tick=(\d+)")

def main() -> None:
    entries = Counter()
    objs = Counter()
    tasks = 0
    max_tick = 0
    last_tick = ""
    alloc_fails = 0
    heap_guards = 0
    target_candidates = 0
    dl_returns = 0
    mgr_create = 0

    with LOG.open("r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            m = entry_re.search(line)
            if m:
                entries[m.group(1)] += 1
            m = obj_re.search(line)
            if m:
                objs[m.group(1)] += 1
            if task_re.search(line):
                tasks += 1
            if "[r010:alloc-fail]" in line:
                alloc_fails += 1
            if "[r010:heap-guard]" in line:
                heap_guards += 1
            if "[guestMalloc:target-candidate]" in line:
                target_candidates += 1
            if "[r010:dl-return]" in line:
                dl_returns += 1
            if "[r010:mgr-create]" in line:
                mgr_create += 1
            m = tick_re.search(line)
            if m and "[run:tick]" in line:
                tick = int(m.group(1))
                if tick >= max_tick:
                    max_tick = tick
                    last_tick = line.strip()

    lines = [
        f"log={LOG.name}",
        f"max_tick={max_tick}",
        f"target_candidates={target_candidates}",
        f"dl_returns={dl_returns}",
        f"mgr_create={mgr_create}",
        f"alloc_fails={alloc_fails}",
        f"heap_guards={heap_guards}",
        f"gen_task_logs={tasks}",
        "gen_entry_counts:",
    ]
    for func, count in sorted(entries.items(), key=lambda x: (-x[1], x[0])):
        lines.append(f"  {func}={count}")
    lines.append("gen_obj_counts:")
    for func, count in sorted(objs.items(), key=lambda x: (-x[1], x[0])):
        lines.append(f"  {func}={count}")
    if last_tick:
        lines.append(f"last_tick={last_tick}")
    OUT.write_text("\n".join(lines), encoding="utf-8")
    print(f"output={OUT}")

if __name__ == "__main__":
    main()
