from pathlib import Path
import re

SCRATCH = Path(r"S:\Documents\Kilo_Commons\HokutoConvert\scratch")
LOGS = [
    SCRATCH / "r004_caseb_obj_diag_run42.log",
    SCRATCH / "r004_caseb_watch_run40.log",
]

OUT = SCRATCH / "r010_run42_heap_summary.txt"

HEX = re.compile(r"0x([0-9a-fA-F]+)")


def parse_hex(line: str, key: str) -> int | None:
    m = re.search(rf"{key}=0x([0-9a-fA-F]+)", line)
    if not m:
        return None
    return int(m.group(1), 16)


def summarize(log_path: Path) -> list[str]:
    if not log_path.exists():
        return [f"missing: {log_path.name}"]

    target_candidates = []
    dl_returns = []
    callback_reserves = []
    alloc_fails = 0
    heap_guards = 0
    max_tick = 0
    last_tick_line = ""
    heap_end_max = 0
    callback_top_min = 0xFFFFFFFF

    with log_path.open("r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            if "[guestMalloc:target-candidate]" in line:
                addr = parse_hex(line, "addr")
                size = parse_hex(line, "size")
                heap_end = parse_hex(line, "heapEnd")
                if addr is not None and size is not None and heap_end is not None:
                    target_candidates.append((addr, size, heap_end))
                    heap_end_max = max(heap_end_max, heap_end)
            elif "[r010:dl-return]" in line:
                v0 = parse_hex(line, "v0")
                if v0 is not None:
                    dl_returns.append(v0)
            elif "[callback-stack:reserve]" in line:
                new_top = parse_hex(line, "newTop")
                if new_top is not None:
                    callback_reserves.append(new_top)
                    callback_top_min = min(callback_top_min, new_top)
            elif "[r010:alloc-fail]" in line:
                alloc_fails += 1
            elif "[r010:heap-guard]" in line:
                heap_guards += 1
            elif "[run:tick]" in line:
                m = re.search(r"tick=(\d+)", line)
                if m:
                    tick = int(m.group(1))
                    if tick >= max_tick:
                        max_tick = tick
                        last_tick_line = line.strip()

    lines = [
        f"log={log_path.name}",
        f"target_candidates={len(target_candidates)}",
        f"dl_returns={len(dl_returns)}",
        f"callback_reserves={len(callback_reserves)}",
        f"alloc_fails={alloc_fails}",
        f"heap_guards={heap_guards}",
        f"max_tick={max_tick}",
        f"heap_end_max=0x{heap_end_max:08x}" if heap_end_max else "heap_end_max=none",
        f"callback_top_min=0x{callback_top_min:08x}" if callback_top_min != 0xFFFFFFFF else "callback_top_min=none",
    ]
    if heap_end_max and callback_top_min != 0xFFFFFFFF:
        margin = callback_top_min - heap_end_max
        lines.append(f"callback_top_minus_heap_end=0x{margin:08x}")
    if target_candidates:
        addr, size, heap_end = target_candidates[0]
        lines.append(f"first_target=addr=0x{addr:08x} size=0x{size:08x} heapEnd=0x{heap_end:08x}")
    if last_tick_line:
        lines.append(f"last_tick={last_tick_line}")
    return lines


def main() -> None:
    out_lines: list[str] = []
    for log in LOGS:
        out_lines.extend(summarize(log))
        out_lines.append("")
    OUT.write_text("\n".join(out_lines), encoding="utf-8")
    print(f"output={OUT}")


if __name__ == "__main__":
    main()
