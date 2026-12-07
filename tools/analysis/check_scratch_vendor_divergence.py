#!/usr/bin/env python3
"""Compare scratch/vendor_unified/PS2Recomp vs vendor/unified/PS2Recomp.

third_party is excluded (provenance + SHA256 byte-identity verified 378/378).
Compares tracked source files AND generated artifacts on disk; lists files that
differ or exist in only one tree. Run before every scratch->vendor sync (task
2026-12-05-main-wall section (a)/(b)); record results in the task file.

Exit 0 = no divergence; 1 = divergence found.
"""
import os
import sys
import filecmp

SCRATCH = os.path.join("scratch", "vendor_unified", "PS2Recomp")
VENDOR = os.path.join("vendor", "unified", "PS2Recomp")
EXCLUDE_DIRS = {".git", "third_party"}


def walk(root):
    out = {}
    if not os.path.isdir(root):
        return out
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in EXCLUDE_DIRS]
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            rel = os.path.relpath(full, root).replace("\\", "/")
            out[rel] = full
    return out


def main():
    s = walk(SCRATCH)
    v = walk(VENDOR)
    diffs = []
    for rel, full in sorted(s.items()):
        if rel not in v:
            diffs.append(("only-in-scratch", rel))
        elif not filecmp.cmp(full, v[rel], shallow=False):
            diffs.append(("differs", rel))
    for rel in sorted(v.keys() - s.keys()):
        diffs.append(("only-in-vendor", rel))
    for kind, rel in diffs:
        print(f"{kind}\t{rel}")
    print(f"# total_divergent={len(diffs)}")
    return 1 if diffs else 0


if __name__ == "__main__":
    sys.exit(main())