#!/usr/bin/env python3
"""Page-level rdram dump diff for Step 2 scenario runs.

Task 2026-12-17-semantic-state-extraction-probe (Step 2, dynamic anchor
identification). Compares 4KB pages between two rdram_<frame>.bin dumps and
separates common fluctuation (idle/no-input baseline pair: timer tick, idle
animation) from scenario-specific candidate pages.

Constraints (user instruction 2026-12-17):
- Page-level narrowing only; meanings are NOT asserted here.
- Candidate address fluctuation is NOT hit evidence (hit evidence = screen
  health-bar drop + hit reaction from PNG captures, judged separately).
- Lightweight sequential processing (chunked memcmp, per-page detail only for
  changed chunks); no parallelism, no foreground waits.

Usage:
  python tools/analysis/step2_dump_diff.py --dump-dir scratch/runs/step2_A_dump \
      --pairs 6200:6500:S6_idle_baseline 6500:7000:S1_approach 7100:7200:S2_attack \
      --baseline S6_idle_baseline --out scratch/runs/step2_A_diff_report.txt
"""
import argparse
import os

PAGE = 4096
RAM = 32 * 1024 * 1024
CHUNK = PAGE * 16  # 64KB memcmp chunks; per-page detail only on mismatch
HOT_PAGES = {
    0x1FEF000 // PAGE: "0x1fef000 (heap end neighbor, Step1 dirty 38%)",
    0x2FC000 // PAGE: "0x2fc000 (record manager, Step1 dirty 4.2%)",
    0xA8D000 // PAGE: "0xa8d000 (Step1 dirty 2.7%)",
    0x317000 // PAGE: "0x317000 (Step1 dirty 2.4%)",
}


def changed_pages(path_a, path_b):
    """Return {page_index: changed_byte_count} between two rdram dumps."""
    for p in (path_a, path_b):
        if os.path.getsize(p) != RAM:
            raise SystemExit(f"unexpected dump size: {p}={os.path.getsize(p)}")
    result = {}
    with open(path_a, "rb") as fa, open(path_b, "rb") as fb:
        off = 0
        while off < RAM:
            ba = fa.read(CHUNK)
            bb = fb.read(CHUNK)
            if ba != bb:
                for i in range(CHUNK // PAGE):
                    pa = ba[i * PAGE:(i + 1) * PAGE]
                    pb = bb[i * PAGE:(i + 1) * PAGE]
                    if pa != pb:
                        idx = (off + i * PAGE) // PAGE
                        result[idx] = sum(1 for x, y in zip(pa, pb) if x != y)
            off += CHUNK
    return result


def fmt_page(idx):
    return "0x{:07x}".format(idx * PAGE)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dump-dir", required=True)
    ap.add_argument("--pairs", nargs="+", required=True,
                    help="before:after:label triples")
    ap.add_argument("--baseline", default="",
                    help="label of the idle/no-input baseline pair (common fluctuation)")
    ap.add_argument("--baseline-dir", default="",
                    help="directory of the baseline dumps (default: --dump-dir; "
                         "cross-run baseline is an approximation, note in report)")
    ap.add_argument("--baseline-frames", default="",
                    help="before:after frames of an external baseline pair, e.g. 6200:6500")
    ap.add_argument("--top", type=int, default=30)
    ap.add_argument("--out", default="")
    args = ap.parse_args()

    pairs = []
    for spec in args.pairs:
        before, after, label = spec.split(":")
        pairs.append((int(before), int(after), label))

    lines = []
    sets = {}
    for before, after, label in pairs:
        pa = os.path.join(args.dump_dir, "rdram_%d.bin" % before)
        pb = os.path.join(args.dump_dir, "rdram_%d.bin" % after)
        if not (os.path.exists(pa) and os.path.exists(pb)):
            raise SystemExit("dump missing: %s / %s" % (pa, pb))
        sets[label] = changed_pages(pa, pb)

    if args.baseline_frames:
        bfr, afr = args.baseline_frames.split(":")
        bdir = args.baseline_dir or args.dump_dir
        base_label = args.baseline or "baseline"
        sets[base_label] = changed_pages(
            os.path.join(bdir, "rdram_%s.bin" % bfr),
            os.path.join(bdir, "rdram_%s.bin" % afr))
    base = args.baseline
    base_set = set(sets.get(base, {}))  # page-index set of the baseline pair

    for before, after, label in pairs:
        ch = sets[label]
        lines.append("== pair %s (%d vs %d): changed pages = %d ==" %
                     (label, before, after, len(ch)))
        top = sorted(ch.items(), key=lambda kv: (-kv[1], kv[0]))[:args.top]
        for idx, n in top:
            lines.append("  %s  changed_bytes=%d" % (fmt_page(idx), n))
        hot = [name for idx, name in HOT_PAGES.items() if idx in ch]
        lines.append("  Step1 hot pages present: %s" % (", ".join(hot) if hot else "none"))
        lines.append("")

    if base and base in sets:
        lines.append("== common fluctuation baseline: %s (%d pages) ==" %
                     (base, len(base_set)))
        all_sets = [sets[l] for _, _, l in pairs]
        key_sets = [set(s) for s in all_sets]
        common_all = set.intersection(*key_sets) if len(key_sets) > 1 else set()
        lines.append("  pages changed in ALL pairs: %d" % len(common_all))
        for idx in sorted(common_all)[:args.top]:
            lines.append("  %s" % fmt_page(idx))
        lines.append("")
        for _, _, label in pairs:
            if label == base:
                continue
            ch = sets[label]
            unique = set(ch) - base_set
            overlap = set(ch) & base_set
            lines.append("== %s: scenario-specific (changed AND NOT in baseline) = %d pages =="
                         % (label, len(unique)))
            top = sorted(((idx, ch[idx]) for idx in unique),
                         key=lambda kv: (-kv[1], kv[0]))[:args.top]
            for idx, n in top:
                lines.append("  %s  changed_bytes=%d" % (fmt_page(idx), n))
            lines.append("  (baseline-overlap pages: %d = common fluctuation, not scenario-specific)"
                         % len(overlap))
            lines.append("")
        lines.append("LIMITATIONS (page-level only):")
        lines.append("  - window lengths differ per pair; idle fluctuation accumulates")
        lines.append("    unevenly, so baseline subtraction can under-subtract.")
        lines.append("  - idle animation phase is not aligned across pairs; some animation")
        lines.append("    pages enter every pair and cannot be separated here.")
        lines.append("  - page granularity cannot split multiple fields in one page.")
        lines.append("  - meanings are NOT asserted; any meaning is inference (Steps 3-4).")

    text = "\n".join(lines) + "\n"
    if args.out:
        with open(args.out, "w", encoding="utf-8") as f:
            f.write(text)
    print(text)


if __name__ == "__main__":
    main()