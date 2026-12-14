#!/usr/bin/env python3
"""Classify a runner exe for judgment-run eligibility (preventive gate, 2026-12-14).

Exit codes:
  0 = RELEASE_OK  (sidecar manifest class=release_ltcg or release_ltcg_incremental
                   with flagcheck pass, or sha256 found in the verified allowlist)
  3 = DEV         (dev_noltcg / Custom / no-LTCG class by path; blocked for
                   judgment runs unless the caller passes an explicit dev flag)
  4 = UNKNOWN     (no sidecar manifest, not in verified allowlist; blocked)

Classification order: sidecar manifest -> verified allowlist -> path class -> unknown.
Only hashes/paths are read; game-derived data is never copied or committed.
"""
import argparse
import hashlib
import json
import sys
from pathlib import Path


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            chunk = f.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("-ExePath", required=True)
    ap.add_argument("--root", default=None)
    args = ap.parse_args()

    root = Path(args.root or Path(__file__).resolve().parents[2])
    exe = Path(args.ExePath)
    if not exe.is_absolute():
        exe = root / exe
    if not exe.exists():
        print(f"run-exe-gate: FAIL exe missing: {exe}")
        sys.exit(4)

    digest = sha256_file(exe).lower()

    # 1. sidecar manifest next to the exe (written at build completion).
    sidecar = exe.parent / "ps2EntryRunner.manifest.json"
    if sidecar.exists():
        try:
            man = json.loads(sidecar.read_text(encoding="utf-8"))
        except Exception as exc:  # noqa: BLE001
            print(f"run-exe-gate: BLOCKED sidecar unreadable: {exc}")
            sys.exit(4)
        # Stale check (manifest-stale recurrence prevention, 2026-12-15): the
        # sidecar records the exe sha256 as of manifest generation. If the exe
        # was rebuilt afterwards (hash mismatch) the manifest no longer describes
        # this binary -> block instead of passing on stale provenance. Empty
        # recorded hash (legacy manifest) = check skipped.
        man_exe_sha = str(man.get("exe", {}).get("sha256", "")).lower()
        if man_exe_sha and man_exe_sha != digest:
            print(f"run-exe-gate: BLOCKED STALE sidecar manifest {man.get('manifest_id', '?')} "
                  f"(exe sha256 {digest[:16]}... != manifest record {man_exe_sha[:16]}...) - "
                  f"re-run tools/build/source_manifest.py for the current build, or rebuild")
            sys.exit(4)
        if man.get("class") == "dev":
            print(f"run-exe-gate: DEV (sidecar manifest {man.get('manifest_id', '?')} class=dev) - "
                  "blocked for judgment runs; -DevExe only for explicit development")
            sys.exit(3)
        cls = man.get("class")
        ok = cls in ("release_ltcg", "release_ltcg_incremental") and man.get("flagcheck", {}).get("pass") is True
        if ok:
            # release_ltcg_incremental = /LTCG:INCREMENTAL equivalence line
            # (user instruction 2026-12-14): allowed for EXPLICIT runs (the
            # equivalence tests need it); NOT the default for judgment runs
            # until equivalence PASS (wrapper defaults stay on the full line).
            note = ""
            if cls == "release_ltcg_incremental":
                note = "; incremental LTCG (equivalence phase - not default for judgment until PASS)"
            print(f"run-exe-gate: RELEASE_OK (sidecar manifest {man.get('manifest_id', '?')}, flagcheck PASS{note})")
            sys.exit(0)
        print("run-exe-gate: BLOCKED sidecar manifest present but class/flagcheck not PASS "
              f"(class={man.get('class')}, flagcheck={man.get('flagcheck', {}).get('pass')})")
        sys.exit(4)

    # 2. verified allowlist (audited provenance for exes built before the manifest system).
    allow = root / "tools" / "build" / "verified_release_exes.json"
    if allow.exists():
        for entry in json.loads(allow.read_text(encoding="utf-8")):
            if str(entry.get("sha256", "")).lower() == digest:
                print(f"run-exe-gate: RELEASE_OK (verified allowlist: {entry.get('note', '')})")
                sys.exit(0)

    # 3. dev class by path.
    p = str(exe).replace("\\", "/").lower()
    if "dev_noltcg" in p or "noltcg" in p:
        print(f"run-exe-gate: DEV (path class dev_noltcg, sha256 {digest[:16]}...) - "
              "blocked for judgment runs; -DevExe only for explicit development")
        sys.exit(3)

    # 4. unknown.
    print(f"run-exe-gate: UNKNOWN (no sidecar manifest, not in verified allowlist, sha256 {digest[:16]}...) - blocked")
    sys.exit(4)


if __name__ == "__main__":
    main()