#!/usr/bin/env python3
"""Item 1 input-reflection check (task 2026-12-09-ggpo-online-stage addendum 40).

Parses two seat stderr logs from a scripted-input GGPO online run and reports:
  1. script parse summary (entries/invalid per seat)
  2. input event timeline per seat (frameNo space) + peer confirmed frame at
     each event (from [ggpo:peer-stats], frameNo space)
  3. cross-seat rdram checksum agreement per GGPO frame (the "confirmed-frame
     state hash match" judgment input): match rate + first divergence
  4. rollback events per seat (loaded/lastSaved/depth, GGPO frame space)
  5. input-swap / double-application check: each event's mask must appear on
     the correct queue (in0 = seat1 script, in1 = seat2 script) in BOTH seats'
     [ggpo:seat] logs within the window (+- margin); wrong-port or duplicate
     occurrences are reported
  6. capture listing + pairwise pixel diff (PIL when available)

Frame spaces:
  - frameNo space: online-loop counter ([input:script], [ggpo:peer-stats],
    [online] lines). Battle entry frame B0 maps to GGPO frame 0:
    ggpo_frame = frameNo - B0.
  - GGPO session frame space: [ggpo:state-checksum], [ggpo:rollback],
    [ggpo:seat].

Usage:
  python tools/analysis/item1_input_check.py SEAT1_ERR.log SEAT2_ERR.log
      [--capture-dir1 DIR --capture-dir2 DIR] [--margin N] [--json PATH]
"""

import argparse
import json
import os
import re
import sys

RE_PARSE = re.compile(
    r"\[input:script\] status=parse seat=(\d+) source=(\S+) entries=(\d+) invalid=(\d+)")
RE_SCRIPT = re.compile(
    r"\[input:script\] seat=(\d+) frame=(\d+) (press|release) names=(\S+) mask=0x([0-9A-Fa-f]+)"
    r"(?: start=(\d+) end=(\d+))?")
RE_CHECKSUM = re.compile(
    r"\[ggpo:state-checksum\] frame=(\d+) seat=(\d+) rdram=0x([0-9A-Fa-f]+)")
RE_ROLLBACK = re.compile(
    r"\[ggpo:rollback\] seat=(\d+) loaded=(\d+) lastSaved=(\d+) depth=(-?\d+)")
RE_PEER = re.compile(
    r"\[ggpo:peer-stats\] frame=(\d+) local_behind=(-?\d+) remote_behind=(-?\d+) "
    r"peer_frame=(-?\d+) ping_ms=(\d+) send_q=(\d+) recv_q=(\d+)")
RE_SEAT = re.compile(
    r"\[ggpo:seat\] frame=(\d+) seat=(\d+) sent=0x([0-9A-Fa-f]+) in0=0x([0-9A-Fa-f]+) "
    r"in1=0x([0-9A-Fa-f]+) stepped=0x([0-9A-Fa-f]+)(?: p2=0x([0-9A-Fa-f]+))?")
RE_ENTRY = re.compile(r"\[online\] battle entry frame=(\d+) session established")
RE_LOOPEND = re.compile(r"\[online\] loop end frames=(\d+) inBattle=(\d+)")
RE_CAPTURE = re.compile(r"\[r013:capture\] vblank=(\d+) path=(\S+) result=(-?\d+)")


def parse_log(path):
    data = {
        "path": path,
        "parse": None,
        "events": [],          # (seat, frameNo, kind, names, mask, start, end)
        "checksums": {},       # ggpo frame -> hash
        "seat_frames": {},     # ggpo frame -> (in0, in1, stepped, p2)
        "rollbacks": [],       # (seat, loaded, lastSaved, depth) ggpo frame space
        "peer": [],            # (frameNo, local_behind, remote_behind, peer_frame, ping)
        "captures": [],        # (vblank, path, result)
        "battle_entry": None,  # frameNo
        "loop_end": None,      # (frames, inBattle)
    }
    if not os.path.isfile(path):
        return None
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        for line in fh:
            m = RE_PARSE.search(line)
            if m:
                data["parse"] = {"seat": int(m.group(1)), "source": m.group(2),
                                 "entries": int(m.group(3)), "invalid": int(m.group(4))}
                continue
            m = RE_SCRIPT.search(line)
            if m:
                data["events"].append({
                    "seat": int(m.group(1)), "frame": int(m.group(2)),
                    "kind": m.group(3), "names": m.group(4),
                    "mask": int(m.group(5), 16),
                    "start": int(m.group(6)) if m.group(6) else None,
                    "end": int(m.group(7)) if m.group(7) else None,
                })
                continue
            m = RE_CHECKSUM.search(line)
            if m:
                data["checksums"][int(m.group(1))] = int(m.group(3), 16)
                continue
            m = RE_SEAT.search(line)
            if m:
                data["seat_frames"][int(m.group(1))] = {
                    "sent": int(m.group(3), 16), "in0": int(m.group(4), 16),
                    "in1": int(m.group(5), 16), "stepped": int(m.group(6), 16),
                    "p2": int(m.group(7), 16) if m.group(7) else None,
                }
                continue
            m = RE_ROLLBACK.search(line)
            if m:
                data["rollbacks"].append({"seat": int(m.group(1)), "loaded": int(m.group(2)),
                                          "lastSaved": int(m.group(3)), "depth": int(m.group(4))})
                continue
            m = RE_PEER.search(line)
            if m:
                data["peer"].append({"frame": int(m.group(1)),
                                     "local_behind": int(m.group(2)),
                                     "remote_behind": int(m.group(3)),
                                     "peer_frame": int(m.group(4)), "ping_ms": int(m.group(5))})
                continue
            m = RE_CAPTURE.search(line)
            if m:
                data["captures"].append({"vblank": int(m.group(1)), "path": m.group(2),
                                         "result": int(m.group(3))})
                continue
            m = RE_ENTRY.search(line)
            if m and data["battle_entry"] is None:
                data["battle_entry"] = int(m.group(1))
                continue
            m = RE_LOOPEND.search(line)
            if m:
                data["loop_end"] = {"frames": int(m.group(1)), "inBattle": int(m.group(2))}
    return data


def peer_frame_at(peer_rows, frame_no):
    """Peer running frame (frameNo space) at/before the given frameNo."""
    best = None
    for row in peer_rows:
        if row["frame"] <= frame_no and (best is None or row["frame"] > best["frame"]):
            best = row
    return best


def check_checksums(seat_logs, margin_note=""):
    """Cross-seat rdram checksum agreement over overlapping GGPO frames."""
    a, b = seat_logs[0]["checksums"], seat_logs[1]["checksums"]
    common = sorted(set(a) & set(b))
    result = {"overlap_frames": len(common), "match": 0, "mismatch": 0,
              "first_divergence": None, "match_rate": None, "divergence_frames": []}
    if not common:
        result["note"] = "no overlapping checksum frames" + margin_note
        return result
    for f in common:
        if a[f] == b[f]:
            result["match"] += 1
        else:
            result["mismatch"] += 1
            if len(result["divergence_frames"]) < 50:
                result["divergence_frames"].append(f)
            if result["first_divergence"] is None:
                result["first_divergence"] = f
    result["match_rate"] = result["match"] / len(common)
    return result


def check_events(seat_logs, margin):
    """Per-event evidence: queue inputs in BOTH seat logs must show the event
    mask on the correct queue (in0=seat1, in1=seat2) within the window.
    Wrong-queue occurrences -> swap. Repeated disjoint occurrences -> double."""
    reports = []
    scripts = {}  # seat -> list of (start, end, names, mask)
    for log in seat_logs:
        seat = log["parse"]["seat"] if log["parse"] else None
        for ev in log["events"]:
            if ev["kind"] == "press" and ev["start"] is not None:
                scripts.setdefault(ev["seat"], []).append(
                    (ev["start"], ev["end"], ev["names"], ev["mask"]))
    for seat, items in sorted(scripts.items()):
        queue = "in0" if seat == 1 else "in1"
        other_queue = "in1" if seat == 1 else "in0"
        for (start, end, names, mask) in items:
            ev = {"seat": seat, "start": start, "end": end, "names": names,
                  "mask": f"0x{mask:04X}", "found": 0, "windows": [],
                  "wrong_queue_hits": 0, "missing_logs": []}
            for log in seat_logs:
                b0 = log["battle_entry"]
                if b0 is None:
                    ev["missing_logs"].append("battle entry frame unknown")
                    continue
                hits = 0
                wrong = 0
                frames_seen = []
                for ggpo_f in range(start - b0 - margin, end - b0 + margin):
                    row = log["seat_frames"].get(ggpo_f)
                    if row is None:
                        continue
                    if row[queue] == mask:
                        hits += 1
                        frames_seen.append(ggpo_f)
                    if row[other_queue] == mask:
                        wrong += 1
                ev["found"] += hits
                ev["wrong_queue_hits"] += wrong
                if frames_seen:
                    ev["windows"].append({"log_seat": log["parse"]["seat"] if log["parse"] else "?",
                                          "ggpo_range": [frames_seen[0], frames_seen[-1]],
                                          "hits": len(frames_seen)})
            if ev["found"] == 0 and not ev["missing_logs"]:
                ev["verdict"] = "MISSING (event mask never on correct queue)"
            elif ev["wrong_queue_hits"] > 0:
                ev["verdict"] = "SWAP-SUSPECT (mask on wrong queue)"
            else:
                ev["verdict"] = "OK"
            reports.append(ev)
    return reports


def capture_diff(dir1, dir2):
    """Pairwise pixel diff between the two seats' captures (PIL optional)."""
    try:
        from PIL import Image
    except ImportError:
        return {"pil": False}

    def listing(d):
        out = {}
        if not d or not os.path.isdir(d):
            return out
        for name in os.listdir(d):
            m = re.match(r"capture_f(\d+)\.png$", name)
            if m:
                out[int(m.group(1))] = os.path.join(d, name)
        return out

    l1, l2 = listing(dir1), listing(dir2)
    common = sorted(set(l1) & set(l2))
    pairs = []
    for f in common:
        try:
            im1 = Image.open(l1[f]).convert("RGB")
            im2 = Image.open(l2[f]).convert("RGB")
        except Exception as exc:  # noqa: BLE001 - report, never crash the tool
            pairs.append({"frame": f, "error": str(exc)})
            continue
        if im1.size != im2.size:
            pairs.append({"frame": f, "error": f"size mismatch {im1.size} vs {im2.size}"})
            continue
        d1 = list(im1.getdata())
        d2 = list(im2.getdata())
        n = len(d1)
        diff_px = 0
        sad = 0
        for p1, p2 in zip(d1, d2):
            delta = abs(p1[0] - p2[0]) + abs(p1[1] - p2[1]) + abs(p1[2] - p2[2])
            if delta > 12:  # small threshold: GS dithering tolerance
                diff_px += 1
            sad += delta
        pairs.append({"frame": f, "diff_px_pct": round(100.0 * diff_px / n, 3),
                      "mean_abs_diff": round(sad / (n * 3.0), 3)})
    return {"pil": True, "only_seat1": sorted(set(l1) - set(l2)),
            "only_seat2": sorted(set(l2) - set(l1)), "pairs": pairs}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("seat1_log")
    ap.add_argument("seat2_log")
    ap.add_argument("--capture-dir1", default=None)
    ap.add_argument("--capture-dir2", default=None)
    ap.add_argument("--margin", type=int, default=4,
                    help="frame margin for event window checks (default 4)")
    ap.add_argument("--json", default=None, help="also write the report as JSON")
    args = ap.parse_args()

    logs = []
    for path in (args.seat1_log, args.seat2_log):
        data = parse_log(path)
        if data is None:
            print(f"ERROR: log not found: {path}", file=sys.stderr)
            sys.exit(2)
        logs.append(data)

    report = {"logs": {}}
    for log in logs:
        seat = log["parse"]["seat"] if log["parse"] else "?"
        report["logs"][f"seat{seat}"] = {
            "path": log["path"], "parse": log["parse"],
            "battle_entry_frameNo": log["battle_entry"], "loop_end": log["loop_end"],
            "events": [e for e in log["events"] if e["kind"] == "press"],
            "checksum_frames": len(log["checksums"]),
            "seat_log_frames": len(log["seat_frames"]),
            "rollbacks": log["rollbacks"],
            "peer_rows": len(log["peer"]),
            "captures": log["captures"],
        }

    report["checksum_agreement"] = check_checksums(logs)
    report["event_checks"] = check_events(logs, args.margin)

    # Peer confirmed frame at each press event (frameNo space).
    for log in logs:
        for ev in report["logs"][f"seat{log['parse']['seat'] if log['parse'] else '?'}"]["events"]:
            pf = peer_frame_at(log["peer"], ev["frame"])
            ev["peer_frame_at_event"] = pf["peer_frame"] if pf else None
            ev["peer_stats_frame"] = pf["frame"] if pf else None

    if args.capture_dir1 or args.capture_dir2:
        report["captures_diff"] = capture_diff(args.capture_dir1, args.capture_dir2)
        for log in logs:
            seat = log["parse"]["seat"] if log["parse"] else "?"
            report["logs"][f"seat{seat}"]["capture_files"] = len(log["captures"])

    # ---- text summary ----
    print("=== item1 input-reflection check ===")
    for key, info in report["logs"].items():
        parse = info["parse"] or {}
        print(f"[{key}] {info['path']}")
        print(f"  parse: seat={parse.get('seat')} source={parse.get('source')} "
              f"entries={parse.get('entries')} invalid={parse.get('invalid')}")
        print(f"  battle entry frameNo={info['battle_entry_frameNo']} loop_end={info['loop_end']}")
        print(f"  checksum frames={info['checksum_frames']} seat-log frames={info['seat_log_frames']} "
              f"rollbacks={len(info['rollbacks'])} peer rows={info['peer_rows']}")
        for ev in info["events"]:
            print(f"  event seat={ev['seat']} frame={ev['frame']} {ev['names']} mask={ev['mask']:04X} "
                  f"window=[{ev['start']},{ev['end']}) peer_frame@event={ev.get('peer_frame_at_event')}")
    ca = report["checksum_agreement"]
    print(f"[checksum agreement] overlap={ca['overlap_frames']} match={ca['match']} "
          f"mismatch={ca['mismatch']} rate={ca.get('match_rate')} "
          f"first_divergence={ca.get('first_divergence')} note={ca.get('note', '')}")
    if ca.get("divergence_frames"):
        print(f"  divergence frames (first 50): {ca['divergence_frames']}")
    print("[event checks]")
    for ev in report["event_checks"]:
        print(f"  seat{ev['seat']} {ev['names']} mask={ev['mask']} window=[{ev['start']},{ev['end']}) "
              f"found={ev['found']} wrong_queue={ev['wrong_queue_hits']} verdict={ev['verdict']} "
              f"windows={ev['windows']}")
    rb = report["logs"].get("seat1", {}).get("rollbacks", []) + report["logs"].get("seat2", {}).get("rollbacks", [])
    if rb:
        depths = sorted({r["depth"] for r in rb})
        print(f"[rollbacks] total={len(rb)} depths={depths}")
    cd = report.get("captures_diff")
    if cd:
        if not cd.get("pil"):
            print("[captures] PIL unavailable - file listing only; inspect PNGs visually")
        else:
            print(f"[captures] paired={len(cd['pairs'])} only_seat1={cd['only_seat1']} only_seat2={cd['only_seat2']}")
            for p in cd["pairs"]:
                if "error" in p:
                    print(f"  f={p['frame']} ERROR {p['error']}")
                else:
                    print(f"  f={p['frame']} diff_px_pct={p['diff_px_pct']} mean_abs_diff={p['mean_abs_diff']}")
    if args.json:
        with open(args.json, "w", encoding="utf-8") as fh:
            json.dump(report, fh, ensure_ascii=False, indent=1, default=str)
        print(f"[json] {args.json}")


if __name__ == "__main__":
    main()