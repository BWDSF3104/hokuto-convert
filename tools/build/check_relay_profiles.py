#!/usr/bin/env python3
"""Drift check: live .114 relay profiles.json vs main-repo canonical copy (gate 4).

Canonical (committed): tools/build/profiles/relay-profiles.json
Live:                  \\\\192.168.2.114\\Build\\relay\\profiles.json

Detects manual/live edits: exit 0 = MATCH, exit 2 = DRIFT (review the diff, then
re-canonicalize live -> canonical + commit, or restore live from canonical).
Prints SHA256 + profile counts on both sides.
"""
import hashlib
import json
import sys
from pathlib import Path

CANON = Path(__file__).resolve().parent / "profiles" / "relay-profiles.json"
LIVE = Path(r"\\192.168.2.114\Build\relay\profiles.json")


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            chunk = f.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def profile_count(path: Path) -> int:
    try:
        return len(json.loads(path.read_text(encoding="utf-8")))
    except Exception:
        return -1


def main() -> None:
    if not CANON.exists():
        print(f"drift-check: FAIL canonical missing: {CANON}")
        sys.exit(2)
    hc = sha256_file(CANON)
    nc = profile_count(CANON)
    print(f"canonical: sha256={hc} profiles={nc}")
    if not LIVE.exists():
        print("drift-check: WARN live unreachable (canonical only; no comparison possible)")
        sys.exit(0)
    hl = sha256_file(LIVE)
    nl = profile_count(LIVE)
    print(f"live:      sha256={hl} profiles={nl}")
    if hc == hl:
        print("MATCH")
        sys.exit(0)
    print("DRIFT - live differs from canonical (manual/live edit detected). "
          "Review, then re-canonicalize (copy live -> canonical + commit) or restore live.")
    sys.exit(2)


if __name__ == "__main__":
    main()