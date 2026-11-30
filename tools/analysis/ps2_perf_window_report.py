#!/usr/bin/env python3
import argparse
import re
from pathlib import Path
import statistics

PERF_RE = re.compile(r"\[perf\] vsync=(\d+) guest_vps=([0-9.]+) host_fps=([0-9.]+) black_frames=(\d+)")
AUDIO_RATE_RE = re.compile(r"audio_rate=([0-9.]+)")
UNDERRUNS_RE = re.compile(r"audio_underruns=\+(\d+)")
MPX_RE = re.compile(r"\[gsstats\] Mpx/s box=([0-9.]+)")
GS_ALONE_RE = re.compile(r"\[gsstats\] gs-thread time.*?alone=([0-9.]+)%")
GS_TRANSFER_RE = re.compile(r"\[gsstats\] gs-thread time.*?transfer=([0-9.]+)%")
GS_UPLOAD_RE = re.compile(r"\[gsstats\] gs-thread time.*?upload=([0-9.]+)%")
GS_IDLE_RE = re.compile(r"\[gsstats\] gs-thread time.*?idle=([0-9.]+)%")
GS_CLUT_RE = re.compile(r"\[gsstats\] gs-thread time.*?clut=([0-9.]+)%")
GS_CAPTURE_RE = re.compile(r"\[gsstats\] gs-thread time.*?capture=([0-9.]+)%")
GS_CLEAR_RE = re.compile(r"\[gsstats\] gs-thread time.*?clear=([0-9.]+)%")
GS_SUBMIT_OTHER_RE = re.compile(r"\[gsstats\] gs-thread time.*?submitOther=([0-9.]+)%")
GS_OTHER_RE = re.compile(r"\[gsstats\] gs-thread time.*?other=([0-9.]+)%")
TRACKED_BATCH_RE = re.compile(r"\[gsstats\] batches.*?tracked/s=([0-9.]+)")
UNTRACKED_BATCH_RE = re.compile(r"\[gsstats\] batches.*?untracked/s=([0-9.]+)")
PRIMS_BATCH_RE = re.compile(r"\[gsstats\] batches.*?prims/batch=([0-9.]+)")
BOXPX_BATCH_RE = re.compile(r"boxpx/batch=([0-9.]+)")
FLUSH_HEADER_RE = re.compile(r"\[gsstats\] flushes/s(.+)")
FLUSH_KV_RE = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)=([0-9.]+)")


def parse_range(value):
    label, bounds = value.split(":", 1)
    start, end = bounds.split("-")
    return label, int(start), int(end)


def new_bucket():
    return {
        "guest": [],
        "host": [],
        "black": [],
        "audio": [],
        "underruns": [],
        "mpx": [],
        "alone": [],
        "upload": [],
        "transfer": [],
        "idle": [],
        "tracked": [],
        "untracked": [],
        "prims": [],
        "boxpx": [],
        "clut": [],
        "capture": [],
        "clear": [],
        "submit_other": [],
        "other": [],
        "flushes": {},
    }


def summarize(bucket, high_fps):
    host = bucket["host"]
    out = {
        "perf_samples": len(host),
        "guest_avg": statistics.fmean(bucket["guest"]) if bucket["guest"] else 0.0,
        "host_avg": statistics.fmean(host) if host else 0.0,
        "host_min": min(host) if host else 0.0,
        "host_max": max(host) if host else 0.0,
        "host_p5": statistics.quantiles(host, n=20)[0] if len(host) >= 2 else (host[0] if host else 0.0),
        "host_p50": statistics.quantiles(host, n=2)[0] if len(host) >= 2 else (host[0] if host else 0.0),
        "host_p95": statistics.quantiles(host, n=20)[18] if len(host) >= 2 else (host[0] if host else 0.0),
        "high_count": sum(1 for value in host if value >= high_fps),
        "low_count": sum(1 for value in host if value < 15.0),
        "audio_avg": statistics.fmean(bucket["audio"]) if bucket["audio"] else 0.0,
        "underruns_sum": sum(bucket["underruns"]),
        "black_max": max(bucket["black"]) if bucket["black"] else 0,
        "mpx_avg": statistics.fmean(bucket["mpx"]) if bucket["mpx"] else 0.0,
        "alone_avg": statistics.fmean(bucket["alone"]) if bucket["alone"] else 0.0,
        "upload_avg": statistics.fmean(bucket["upload"]) if bucket["upload"] else 0.0,
        "transfer_avg": statistics.fmean(bucket["transfer"]) if bucket["transfer"] else 0.0,
        "idle_avg": statistics.fmean(bucket["idle"]) if bucket["idle"] else 0.0,
        "tracked_avg": statistics.fmean(bucket["tracked"]) if bucket["tracked"] else 0.0,
        "untracked_avg": statistics.fmean(bucket["untracked"]) if bucket["untracked"] else 0.0,
        "prims_avg": statistics.fmean(bucket["prims"]) if bucket["prims"] else 0.0,
        "boxpx_avg": statistics.fmean(bucket["boxpx"]) if bucket["boxpx"] else 0.0,
        "clut_avg": statistics.fmean(bucket["clut"]) if bucket["clut"] else 0.0,
        "capture_avg": statistics.fmean(bucket["capture"]) if bucket["capture"] else 0.0,
        "clear_avg": statistics.fmean(bucket["clear"]) if bucket["clear"] else 0.0,
        "submit_other_avg": statistics.fmean(bucket["submit_other"]) if bucket["submit_other"] else 0.0,
        "other_avg": statistics.fmean(bucket["other"]) if bucket["other"] else 0.0,
        "flush_avg": {key: statistics.fmean(values) if values else 0.0 for key, values in bucket["flushes"].items()},
    }
    return out


def format_summary(name, s):
    flush_items = sorted(s.get("flush_avg", {}).items(), key=lambda item: item[1], reverse=True)
    flush_string = " " + " ".join(f"flush_{key}={value:.1f}" for key, value in flush_items) if flush_items else ""
    return (
        f"{name}: perf_samples={s['perf_samples']} "
        f"guest_avg={s['guest_avg']:.1f} host_avg={s['host_avg']:.1f} "
        f"host_min={s['host_min']:.1f} host_max={s['host_max']:.1f} "
        f"host_p5={s['host_p5']:.1f} host_p50={s['host_p50']:.1f} host_p95={s['host_p95']:.1f} "
        f"high={s['high_count']} low={s['low_count']} "
        f"audio_avg={s['audio_avg']:.1f} underruns={s['underruns_sum']} black_max={s['black_max']} "
        f"mpx={s['mpx_avg']:.1f} alone={s['alone_avg']:.1f} upload={s['upload_avg']:.1f} "
        f"transfer={s['transfer_avg']:.1f} idle={s['idle_avg']:.1f} "
        f"clut={s['clut_avg']:.1f} capture={s['capture_avg']:.1f} clear={s['clear_avg']:.1f} "
        f"submit_other={s['submit_other_avg']:.1f} other={s['other_avg']:.1f} "
        f"tracked={s['tracked_avg']:.2f} untracked={s['untracked_avg']:.2f} prims={s['prims_avg']:.1f} "
        f"boxpx={s['boxpx_avg']:.1f}{flush_string}"
    )


def append_match(rx, line, buckets, key):
    m = rx.search(line)
    if not m:
        return
    value = float(m.group(1))
    for bucket in buckets:
        bucket[key].append(value)


def append_flush(line, buckets):
    header = FLUSH_HEADER_RE.search(line)
    if not header:
        return
    for key, value in FLUSH_KV_RE.findall(header.group(1)):
        number = float(value)
        for bucket in buckets:
            bucket["flushes"].setdefault(key, []).append(number)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--log", required=True)
    parser.add_argument("--out", default=None)
    parser.add_argument("--window", type=int, default=1000)
    parser.add_argument("--high-fps", type=float, default=55.0)
    parser.add_argument("--range", dest="ranges", action="append", default=[])
    args = parser.parse_args()

    ranges = [parse_range(item) for item in args.ranges]
    log_path = Path(args.log)
    windows = {}
    custom = {}
    overall = new_bucket()
    current_window = None
    current_vsync = None
    line_count = 0

    with log_path.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            line_count += 1
            m = PERF_RE.search(line)
            if m:
                vsync = int(m.group(1))
                window_key = (vsync // args.window) * args.window
                current_window = window_key
                current_vsync = vsync
                bucket = windows.setdefault(window_key, new_bucket())
                bucket["guest"].append(float(m.group(2)))
                bucket["host"].append(float(m.group(3)))
                bucket["black"].append(int(m.group(4)))
                overall["guest"].append(float(m.group(2)))
                overall["host"].append(float(m.group(3)))
                overall["black"].append(int(m.group(4)))

                audio_m = AUDIO_RATE_RE.search(line)
                if audio_m:
                    value = float(audio_m.group(1))
                    bucket["audio"].append(value)
                    overall["audio"].append(value)

                underrun_m = UNDERRUNS_RE.search(line)
                if underrun_m:
                    value = int(underrun_m.group(1))
                    bucket["underruns"].append(value)
                    overall["underruns"].append(value)

                for label, start, end in ranges:
                    if start <= vsync < end:
                        rbucket = custom.setdefault(label, new_bucket())
                        rbucket["guest"].append(float(m.group(2)))
                        rbucket["host"].append(float(m.group(3)))
                        rbucket["black"].append(int(m.group(4)))
                        if audio_m:
                            rbucket["audio"].append(float(audio_m.group(1)))
                        if underrun_m:
                            rbucket["underruns"].append(int(underrun_m.group(1)))

            if current_window is None:
                continue

            if m is None:
                window_bucket = windows[current_window]
                custom_buckets = [custom[label] for label, start, end in ranges if start <= current_vsync < end]

                buckets = [window_bucket, overall] + custom_buckets
                append_match(MPX_RE, line, buckets, "mpx")
                append_match(GS_ALONE_RE, line, buckets, "alone")
                append_match(GS_TRANSFER_RE, line, buckets, "transfer")
                append_match(GS_UPLOAD_RE, line, buckets, "upload")
                append_match(GS_IDLE_RE, line, buckets, "idle")
                append_match(GS_CLUT_RE, line, buckets, "clut")
                append_match(GS_CAPTURE_RE, line, buckets, "capture")
                append_match(GS_CLEAR_RE, line, buckets, "clear")
                append_match(GS_SUBMIT_OTHER_RE, line, buckets, "submit_other")
                append_match(GS_OTHER_RE, line, buckets, "other")
                append_match(TRACKED_BATCH_RE, line, buckets, "tracked")
                append_match(UNTRACKED_BATCH_RE, line, buckets, "untracked")
                append_match(PRIMS_BATCH_RE, line, buckets, "prims")
                append_match(BOXPX_BATCH_RE, line, buckets, "boxpx")
                append_flush(line, buckets)

    lines = [
        f"log={log_path}",
        f"lines={line_count}",
        f"window={args.window}",
        f"high_fps_threshold={args.high_fps}",
        "overall " + format_summary("overall", summarize(overall, args.high_fps)),
    ]
    for key in sorted(windows):
        lines.append(f"window {key}-{key + args.window - 1} " + format_summary("", summarize(windows[key], args.high_fps)))
    for label, start, end in ranges:
        if label in custom:
            lines.append(f"range {label}:{start}-{end} " + format_summary("", summarize(custom[label], args.high_fps)))

    text = "\n".join(lines) + "\n"
    print(text, end="")
    if args.out:
        Path(args.out).write_text(text, encoding="utf-8")


if __name__ == "__main__":
    main()
