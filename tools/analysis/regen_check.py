"""Regeneration fidelity check for a ps2_recomp build (bisect pipeline).

Runs ps2_recomp.exe with a copy of a generation config whose output dir is
redirected, then splits the combined output with tools/analysis/
split_parts.py and compares against the live generated parts with
tools/analysis/generated_equiv_gate.py.

Usage:
    python tools/analysis/regen_check.py <ps2_recomp.exe> <config.toml> <out_dir> <split_out_dir> [baseline_dir] [--shadow-targets "name1,name2,..."]

baseline_dir defaults to scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated.
--shadow-targets inserts a shadowTargets array into [general].
Exit code: 0 if the equiv gate passes, 1 if it fails (regen exit code is
reported but does not alone fail the script: older runs wrote outputs and
then crashed with 0xC0000005).
"""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def run(cmd, log_path):
    with open(log_path, "w", encoding="utf-8", errors="replace") as log:
        proc = subprocess.run(cmd, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
    return proc.returncode


def main(argv):
    shadow_targets = []
    if "--shadow-targets" in argv:
        idx = argv.index("--shadow-targets")
        shadow_targets = [s for s in argv[idx + 1].split(",") if s]
        argv = argv[:idx] + argv[idx + 2:]
    if len(argv) not in (5, 6):
        print('usage: regen_check.py <ps2_recomp.exe> <config.toml> <out_dir> <split_out_dir> [baseline_dir] [--shadow-targets "name1,name2,..."]', file=sys.stderr)
        return 2
    exe, config, out_dir, split_out = Path(argv[1]), Path(argv[2]), Path(argv[3]), Path(argv[4])
    baseline = Path(argv[5]) if len(argv) == 6 else ROOT / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
    out_dir.mkdir(parents=True, exist_ok=True)
    # Redirect the config output dir to out_dir (repo-root relative).
    rel_out = out_dir.as_posix()
    text = config.read_text(encoding="utf-8")
    text2, n = re.subn(r'^output = ".*"$', f'output = "{rel_out}"', text, count=1, flags=re.M)
    if n != 1:
        print("FAIL: config has no output = line to redirect", file=sys.stderr)
        return 2
    if shadow_targets:
        arr = ", ".join(f'"{s}"' for s in shadow_targets)
        text2, n = re.subn(r'^(output_worker_threads = \d+)$', rf'\1\nshadowTargets = [{arr}]', text2, count=1, flags=re.M)
        if n != 1:
            print("FAIL: no output_worker_threads line to anchor shadowTargets", file=sys.stderr)
            return 2
    tmp_config = ROOT / "docs/ai/tmp/regen_check_config.toml"
    tmp_config.write_text(text2, encoding="utf-8", newline="\n")
    print(f"regen: {exe} {tmp_config} -> {rel_out}")
    rc = run([str(exe), str(tmp_config)], ROOT / "scratch/regen_check_regen.log")
    print(f"ps2_recomp exit code: {rc}")
    combined = out_dir / "ps2_recompiled_functions.cpp"
    if not combined.exists():
        print(f"FAIL: combined output missing: {combined}", file=sys.stderr)
        return 1
    print(f"combined: {combined} ({combined.stat().st_size} bytes)")
    rc = run([sys.executable, "tools/analysis/split_parts.py", str(combined), str(baseline), str(split_out)], ROOT / "scratch/regen_check_split.log")
    print(f"split_parts exit code: {rc}")
    if rc != 0:
        return 1
    rc = run([sys.executable, "tools/analysis/generated_equiv_gate.py", str(split_out), str(baseline)], ROOT / "scratch/regen_check_gate.log")
    print(f"generated_equiv_gate exit code: {rc}")
    print("see scratch/regen_check_gate.log for the metric table and failures")
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv))
