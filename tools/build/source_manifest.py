#!/usr/bin/env python3
"""Generate a source manifest for a build (source-management condition 3, 2026-12-14).

Provenance WITHOUT game-derived data in the repo (hashes/paths only):
- main repo: branch, HEAD, dirty state + diff hash
- vendor tree: HEAD, dirty state + diff hash (the no-uncommitted-diff build gate is
  enforced by the build wrapper, not here)
- generated code: aggregate sha256 over ps2xRuntime/src/runner/generated
- third_party: aggregate sha256 over ps2xRuntime/third_party
- extracted input: sha256 of the ELF (scratch/extracted/SLPM_666.60)
- build config: generator, build type, key compile/link flags, PS2X options (CMakeCache)
- mechanical flag check (preventive gate 3): /GL, /LTCG, arch:AVX2, fp:fast verified
  against generated command-line sources (vcxproj raw tokens / structured elements,
  or root build.ninja FLAGS). Regex excludes negations like SDL's /GL-.
- exe: sha256, size, mtime

Outputs:
- sidecar next to the exe: <exeDir>/ps2EntryRunner.manifest.json (run gates read it)
- repo copy: build-manifests/<slug>.json (hashes only, safe to commit)
Prints the manifest id (sha256 of canonical manifest content, first 16 hex chars).
Run AFTER the build completes (needs the exe).
"""
import argparse
import hashlib
import json
import platform
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

REQUIRED_FLAGS = ["/GL", "/LTCG", "arch:AVX2", "fp:fast"]
FLAG_PATTERNS = {
    "/GL": re.compile(r"/GL(?![\w-])"),
    "/LTCG": re.compile(r"/LTCG(?![\w-])"),
    "arch:AVX2": re.compile(r"arch:AVX2(?![\w-])"),
    "fp:fast": re.compile(r"fp:fast(?![\w-])"),
}
STRUCTURED_EQUIVALENTS = {
    "/GL": ["<WholeProgramOptimization>true</WholeProgramOptimization>"],
    "/LTCG": ["<LinkTimeCodeGeneration>UseLinkTimeCodeGeneration</LinkTimeCodeGeneration>"],
    "arch:AVX2": ["<EnableEnhancedInstructionSet>AdvancedVectorExtensions2</EnableEnhancedInstructionSet>"],
    "fp:fast": ["<FloatingPointModel>Fast</FloatingPointModel>"],
}


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            chunk = f.read(1 << 20)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def aggregate_hash(root: Path):
    entries = []
    for p in sorted(root.rglob("*")):
        if p.is_file():
            entries.append(f"{p.relative_to(root).as_posix()} {sha256_file(p)}")
    blob = "\n".join(entries).encode("utf-8")
    return hashlib.sha256(blob).hexdigest(), len(entries)


def git(root: Path, *args):
    p = subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True)
    return p.stdout.strip()


def git_info(root: Path) -> dict:
    if not root.exists():
        return {}
    status = git(root, "status", "--porcelain", "--untracked-files=no")
    diff = git(root, "diff", "HEAD")
    return {
        "branch": git(root, "branch", "--show-current"),
        "head": git(root, "rev-parse", "HEAD"),
        "dirty": bool(status),
        "diff_sha256": hashlib.sha256(diff.encode("utf-8")).hexdigest() if diff else "",
    }


def parse_cache(build_dir: Path) -> dict:
    cache = {}
    cf = build_dir / "CMakeCache.txt"
    if not cf.exists():
        return cache
    for line in cf.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("//") or "=" not in line:
            continue
        left, _, right = line.partition("=")
        if ":" in left:
            cache[left.split(":", 1)[0]] = right
    return cache


def flagcheck(build_dir: Path) -> dict:
    """Mechanical required-flag verification against generated command-line sources."""
    corpus_files = sorted((build_dir / "ps2xRuntime").rglob("*.vcxproj"))
    root_ninja = build_dir / "build.ninja"
    if root_ninja.exists():
        corpus_files.append(root_ninja)
    texts = []
    for f in corpus_files:
        try:
            texts.append(f.read_text(encoding="utf-8", errors="replace"))
        except OSError:
            pass
    text = "\n".join(texts)
    results = {}
    for flag in REQUIRED_FLAGS:
        evidence = []
        if FLAG_PATTERNS[flag].search(text):
            evidence.append("raw-token")
        for eq in STRUCTURED_EQUIVALENTS.get(flag, []):
            if eq in text:
                evidence.append("structured")
                break
        results[flag] = {"pass": bool(evidence), "evidence": evidence}
    # LTCG mode detection (2026-12-14 incremental line): raw /LTCG:INCREMENTAL
    # in the generated project files = incremental variant; plain /LTCG (raw or
    # structured) = full variant. Used for class + manifest distinction (user
    # instruction item 5: manifest/run log must tell full vs incremental apart).
    ltcg_mode = "none"
    if "/LTCG:INCREMENTAL" in text:
        ltcg_mode = "incremental"
    elif results["/LTCG"]["pass"]:
        ltcg_mode = "full"
    return {
        "pass": all(r["pass"] for r in results.values()),
        "flags": results,
        "ltcg_mode": ltcg_mode,
        "sources": {"vcxproj_or_ninja_files": len(corpus_files)},
    }


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("-BuildDir", required=True)
    ap.add_argument("-Slug", required=True)
    ap.add_argument("--root", default=None)
    ap.add_argument("--skip-third-party", action="store_true")
    args = ap.parse_args()

    root = Path(args.root or Path(__file__).resolve().parents[2])
    build_dir = Path(args.BuildDir)
    if not build_dir.is_absolute():
        build_dir = root / build_dir
    if not build_dir.exists():
        print(f"manifest: FAIL build dir missing: {build_dir}")
        sys.exit(1)

    vendor = root / "scratch" / "vendor_unified" / "PS2Recomp"
    generated = vendor / "ps2xRuntime" / "src" / "runner" / "generated"
    third_party = vendor / "ps2xRuntime" / "third_party"
    elf = root / "scratch" / "extracted" / "SLPM_666.60"

    cache = parse_cache(build_dir)
    exe = build_dir / "ps2xRuntime" / "Release" / "ps2EntryRunner.exe"
    if not exe.exists():
        exe = build_dir / "ps2xRuntime" / "ps2EntryRunner.exe"

    gen_hash, gen_count = aggregate_hash(generated) if generated.exists() else ("", 0)
    tp_hash, tp_count = ("", 0)
    if third_party.exists() and not args.skip_third_party:
        tp_hash, tp_count = aggregate_hash(third_party)

    build_type = cache.get("CMAKE_BUILD_TYPE", "")
    fc = flagcheck(build_dir)
    ltcg_mode = fc.get("ltcg_mode", "none")
    iobj = build_dir / "ps2xRuntime" / "ps2EntryRunner.dir" / "Release" / "ps2EntryRunner.iobj"
    if build_type == "Release" and fc["pass"]:
        cls = "release_ltcg_incremental" if ltcg_mode == "incremental" else "release_ltcg"
    else:
        cls = "dev"

    manifest = {
        "slug": args.Slug,
        "created_at": datetime.now(timezone.utc).isoformat(),
        "host": platform.node(),
        "main": git_info(root),
        "vendor": git_info(vendor),
        "generated": {"dir": str(generated), "files": gen_count, "aggregate_sha256": gen_hash},
        "third_party": {"dir": str(third_party), "files": tp_count, "aggregate_sha256": tp_hash},
        "extracted": {
            "path": str(elf),
            "sha256": sha256_file(elf) if elf.exists() else "",
            "size": elf.stat().st_size if elf.exists() else 0,
        },
        "build": {
            "build_dir": str(build_dir),
            "generator": cache.get("CMAKE_GENERATOR", ""),
            "build_type": build_type,
            "cxx_flags": cache.get("CMAKE_CXX_FLAGS", ""),
            "cxx_flags_release": cache.get("CMAKE_CXX_FLAGS_RELEASE", ""),
            "exe_linker_flags_release": cache.get("CMAKE_EXE_LINKER_FLAGS_RELEASE", ""),
            "lto": cache.get("PS2X_ENABLE_LTO", ""),
            "unity": cache.get("PS2X_ENABLE_RUNNER_UNITY_BUILD", ""),
            "compiler": cache.get("CMAKE_CXX_COMPILER", ""),
            "compiler_version": cache.get("CMAKE_CXX_COMPILER_VERSION", ""),
        },
        "flagcheck": fc,
        "ltcg": {
            "mode": ltcg_mode,
            "iobj_path": str(iobj),
            "iobj_exists": iobj.exists(),
            "iobj_size": iobj.stat().st_size if iobj.exists() else 0,
        },
        "class": cls,
        "exe": {
            "path": str(exe),
            "sha256": sha256_file(exe) if exe.exists() else "",
            "size": exe.stat().st_size if exe.exists() else 0,
            "mtime": datetime.fromtimestamp(exe.stat().st_mtime).isoformat() if exe.exists() else "",
        },
    }
    canonical = json.dumps(manifest, sort_keys=True, ensure_ascii=False)
    manifest["manifest_id"] = hashlib.sha256(canonical.encode("utf-8")).hexdigest()[:16]

    out_repo = root / "build-manifests"
    out_repo.mkdir(exist_ok=True)
    repo_copy = out_repo / f"{args.Slug}.json"
    repo_copy.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    sidecar = None
    if exe.exists():
        sidecar = exe.parent / "ps2EntryRunner.manifest.json"
        sidecar.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    print(f"manifest_id={manifest['manifest_id']} class={cls} ltcg_mode={ltcg_mode} flagcheck={'PASS' if fc['pass'] else 'FAIL'}")
    print(f"repo_copy={repo_copy}")
    if sidecar:
        print(f"sidecar={sidecar}")
    else:
        print("WARNING: exe not found; sidecar not written (repo copy only)")

    index_script = root / "tools" / "analysis" / "artifact_index.py"
    if index_script.is_file():
        index_result = subprocess.run(
            [sys.executable, str(index_script), "--root", str(root)],
            capture_output=True, text=True,
        )
        if index_result.returncode != 0:
            print(f"artifact-index: FAIL {index_result.stderr.strip()}", file=sys.stderr)
            sys.exit(index_result.returncode)
        if index_result.stdout.strip():
            print(index_result.stdout.strip())
    else:
        print(f"artifact-index: SKIP missing {index_script}")


if __name__ == "__main__":
    main()