import re
import sys
from pathlib import Path

RUN_TICK_RE = re.compile(r"\[run:tick\] tick=(\d+)")
PERF_RE = re.compile(r"vsync=(\d+) guest_vps=([0-9.]+) host_fps=([0-9.]+) black_frames=(\d+) last_black\(tick=(\d+) dispfbp=0x[0-9a-fA-F]+ srcfbp=0x[0-9a-fA-F]+\) audio_rate=([0-9.]+) audio_underruns=\+(\d+) audio_dropped_frames=\+(\d+)")
GS_TIME_RE = re.compile(r"tracked=([0-9.]+)% untracked=([0-9.]+)% serialBatch=([0-9.]+)% alone=([0-9.]+)%.*idle=([0-9.]+)%")
MISSING_RE = re.compile(r"\[EeScheduler:missing-target\]")
DISPATCH_RE = re.compile(r"\[r004:dispatch-entry\] target=0x([0-9a-fA-F]+)")

def safe_float(value):
    try:
        return float(value)
    except Exception:
        return 0.0

def analyze(path):
    p = Path(path)
    if not p.exists():
        return f"log={path}\nexists=no\n"
    max_tick = 0
    missing_count = 0
    watch_count = 0
    r010_walk_count = 0
    perf_count = 0
    gs_time_count = 0
    dispatch_counts = {}
    guest_values = []
    host_values = []
    audio_values = []
    underrun_delta_sum = 0
    first_perf = None
    last_perf = None
    first_gs = None
    last_gs = None
    last_tick_line = None

    with p.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = RUN_TICK_RE.search(line)
            if m:
                max_tick = max(max_tick, int(m.group(1)))
                last_tick_line = line.rstrip()
            if line.find("[dispatch:watch-call]") >= 0:
                watch_count += 1
            if line.find("[r010:walk]") >= 0:
                r010_walk_count += 1
            if line.find("[perf]") >= 0:
                perf_count += 1
                m = PERF_RE.search(line)
                if m:
                    guest_values.append(safe_float(m.group(2)))
                    host_values.append(safe_float(m.group(3)))
                    audio_values.append(safe_float(m.group(6)))
                    underrun_delta_sum += int(m.group(7))
                    if first_perf is None:
                        first_perf = m
                    last_perf = m
            if line.find("[gsstats] gs-thread time") >= 0:
                gs_time_count += 1
                m = GS_TIME_RE.search(line)
                if m:
                    if first_gs is None:
                        first_gs = m
                    last_gs = m
            if MISSING_RE.search(line):
                missing_count += 1
            m = DISPATCH_RE.search(line)
            if m:
                target = m.group(1).lower()
                dispatch_counts[target] = dispatch_counts.get(target, 0) + 1

    out = []
    out.append(f"log={path}")
    out.append(f"exists=yes")
    out.append(f"max_tick={max_tick}")
    out.append(f"watch_call_count={watch_count}")
    out.append(f"r010_walk_count={r010_walk_count}")
    out.append(f"perf_count={perf_count}")
    out.append(f"gs_time_count={gs_time_count}")
    out.append(f"scheduler_missing_count={missing_count}")
    out.append("dispatch_entry_targets:")
    if dispatch_counts:
        for target, count in sorted(dispatch_counts.items(), key=lambda item: item[1], reverse=True):
            out.append(f"  0x{target} count={count}")
    else:
        out.append("  none")
    if guest_values:
        out.append(f"guest_vps_min={min(guest_values):.1f} max={max(guest_values):.1f} last={guest_values[-1]:.1f}")
    if host_values:
        out.append(f"host_fps_min={min(host_values):.1f} max={max(host_values):.1f} last={host_values[-1]:.1f}")
    if audio_values:
        out.append(f"audio_rate_min={min(audio_values):.0f} max={max(audio_values):.0f} last={audio_values[-1]:.0f}")
    if perf_count:
        out.append(f"audio_underrun_delta_sum={underrun_delta_sum}")
    if first_perf:
        out.append(f"first_perf=vsync={first_perf.group(1)} guest_vps={first_perf.group(2)} host_fps={first_perf.group(3)}")
    if last_perf:
        out.append(f"last_perf=vsync={last_perf.group(1)} guest_vps={last_perf.group(2)} host_fps={last_perf.group(3)} audio_rate={last_perf.group(6)}")
    if first_gs:
        out.append(f"first_gs=tracked={first_gs.group(1)}% untracked={first_gs.group(2)}% alone={first_gs.group(4)}% idle={first_gs.group(5)}%")
    if last_gs:
        out.append(f"last_gs=tracked={last_gs.group(1)}% untracked={last_gs.group(2)}% alone={last_gs.group(4)}% idle={last_gs.group(5)}%")
    if last_tick_line:
        out.append(f"last_tick={last_tick_line}")
    out.append("")
    return "\n".join(out) + "\n"

def main():
    if len(sys.argv) < 3:
        raise SystemExit("usage: r004_compare_run_logs.py <output_path> <log1> <log2> ...")
    out_path = sys.argv[1]
    blocks = [analyze(path) for path in sys.argv[2:]]
    Path(out_path).write_text("\n".join(blocks), encoding="utf-8")
    print(out_path)

if __name__ == "__main__":
    main()
