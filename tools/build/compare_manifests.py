#!/usr/bin/env python3
"""Compare two source manifests (condition 4 + user supplement 2026-12-14).

Source axes must match for a run comparison to be VALID:
  main.head, vendor.head, vendor.diff_sha256, generated.aggregate_sha256,
  third_party.aggregate_sha256, extracted.sha256.
Config axes are the intended variable (informational):
  build.generator / build_type / flags / compiler_version, class, exe.sha256.

Verdict:
  INVALID_FOR_COMPARISON - a source axis differs; stop. Comparisons with
                           unintended source differences are invalid.
  OK_SOURCES_MATCH       - sources identical; config differences are the
                           intended variable.

For the .114 rule (user 2026-12-14): sync is NOT per-change. Only when building/
running on .114, compare manifests; differing source axes = the inputs needing
incremental sync; identical manifests -> skip sync.
Exit 0 = OK, 1 = INVALID.
"""
import argparse
import json
import sys


def source_axes(m):
    return [
        ("main.head", m.get("main", {}).get("head")),
        ("vendor.head", m.get("vendor", {}).get("head")),
        ("vendor.diff_sha256", m.get("vendor", {}).get("diff_sha256")),
        ("generated.aggregate_sha256", m.get("generated", {}).get("aggregate_sha256")),
        ("third_party.aggregate_sha256", m.get("third_party", {}).get("aggregate_sha256")),
        ("extracted.sha256", m.get("extracted", {}).get("sha256")),
    ]


def config_axes(m):
    b = m.get("build", {})
    return [
        ("build.generator", b.get("generator")),
        ("build.build_type", b.get("build_type")),
        ("build.cxx_flags_release", b.get("cxx_flags_release")),
        ("build.exe_linker_flags_release", b.get("exe_linker_flags_release")),
        ("build.compiler_version", b.get("compiler_version")),
        ("class", m.get("class")),
        ("exe.sha256", m.get("exe", {}).get("sha256")),
    ]


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("manifest_a")
    ap.add_argument("manifest_b")
    args = ap.parse_args()
    a, b = load(args.manifest_a), load(args.manifest_b)

    src_diff = [(n, va, vb) for (n, va), (_, vb) in zip(source_axes(a), source_axes(b)) if va != vb]
    cfg_diff = [(n, va, vb) for (n, va), (_, vb) in zip(config_axes(a), config_axes(b)) if va != vb]

    print(f"manifest A: {a.get('manifest_id', '?')} ({a.get('slug', '?')}) class={a.get('class')}")
    print(f"manifest B: {b.get('manifest_id', '?')} ({b.get('slug', '?')}) class={b.get('class')}")

    if src_diff:
        print("INVALID_FOR_COMPARISON - source axes differ (these are the .114 incremental-sync candidates):")
        for name, va, vb in src_diff:
            print(f"  {name}: A={va} B={vb}")
        sys.exit(1)

    print("OK_SOURCES_MATCH - all source axes identical.")
    if cfg_diff:
        print("config axes differ (intended variable):")
        for name, va, vb in cfg_diff:
            print(f"  {name}: A={va} B={vb}")
    sys.exit(0)


if __name__ == "__main__":
    main()