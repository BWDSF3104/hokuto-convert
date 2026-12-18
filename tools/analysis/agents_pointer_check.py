import os
import re
import sys
from pathlib import Path

ROOT = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
AGENTS = ROOT / "AGENTS.md"

# KI-20261207-34 fix: a backtick span may also refer to something that exists in
# the working tree (scratch/vendor_unified/PS2Recomp) instead of the repo root.
# Generated artifacts and third_party are intentionally not shipped in the repo,
# and bare names such as "generated/" resolve deeper inside the tree
# (ps2xRuntime/src/runner/generated), so the existence check uses two bases:
# repo root first, then the working tree as a path-suffix match. The worktree
# relative-path set is built lazily (only when a root miss occurs).
WORKTREE = ROOT / "scratch" / "vendor_unified" / "PS2Recomp"
_worktree_paths = None


def _worktree_relative_paths():
    global _worktree_paths
    if _worktree_paths is None:
        _worktree_paths = set()
        if WORKTREE.exists():
            for dirpath, _dirnames, filenames in os.walk(WORKTREE):
                rel = Path(dirpath).relative_to(WORKTREE).as_posix()
                if rel != ".":
                    _worktree_paths.add(rel)
                for name in filenames:
                    _worktree_paths.add(Path(dirpath, name).relative_to(WORKTREE).as_posix())
    return _worktree_paths


def _exists_in_worktree(span):
    needle = span.rstrip("/")
    if not needle:
        return False
    return any(rel == needle or rel.endswith("/" + needle) for rel in _worktree_relative_paths())

SKIP_EXACT = {
    "bin/", "docs/", "research/", "tools/", "docs/ai/", "external/", "scratch/", "output/",
    "build/", "vendor/**/build/", "imgui.ini", ".gitignore", "PATH", "JAVA_HOME",
    "background_process", "start", "status", "logs", "ctest", "python <script.py>",
    "pwsh -NoProfile -File <script.ps1>", "cmake", "Ninja", "CMake/Ninja", "task_manager",
    "dispatchGuestBranch", "ps2EntryRunner", "ps2_analyzer", "iso-analyzer", "Ghidra MCP",
    # Bare-name script reference (AGENTS.md build-rules line, present since 030bbc3
    # 2026-12-11): the script exists at tools/analysis/r004/ninja_main_dev_noltcg.ps1,
    # but the resolver (repo root + vendor-worktree suffix match) cannot see bare
    # tools/ names. Same category as "task_manager". Fixed 2026-12-15 (KI-20261215-48
    # follow-up): pre-existing FAIL masked verification of legitimate AGENTS.md edits.
    "ninja_main_dev_noltcg.ps1",
    # Common_Operations heavy-build scripts (AGENTS.md build-rules line, 2026-12-18):
    # exist at S:\Documents\Kilo_Commons\Common_Operations\scripts\ but the resolver
    # (repo root + vendor-worktree suffix match) cannot see bare names. Same category.
    "background_build_heavy.ps1", "heavy_build_run.ps1",
    "S:\\AppS\\Ghidra_PS2", "S:\\AppS\\Ghidra_PS2\\projects", "S:\\AppS\\Ghidra_PS2\\work",
    "C:\\Users\\fujim\\.config\\kilo\\AGENTS.md", "AGENTS.md", "README.md",
    "cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner",
    "scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe",
    "scratch/ps2recomp_out_skip/", "scratch/build/PS2Recomp/", "scratch/extracted/SLPM_666.60",
    "docs/ai/tmp/*.py", "scratch/*.txt", "scratch/ps2EntryRunner_run*.txt", "scratch/build_r010_*.log",
    "docs/ai/decisions/YYYY-MM-DD-<slug>.md", "docs/ai/known-issues/", "docs/ai/tasks/",
    "docs/ai/reference/", "docs/ai/rules/", "docs/ai/memory-bank-guide.md",
    "*.iso", "*.bin", "*.chd", "__pycache__/", "*.pyc", "build-*/", ".cache/",
    "CMakeCache.txt", "CMakeFiles", ".vs/", ".vscode/", "research/extracted/",
    "0x2C81E0", "0x2C81CC", "sub_001CDD40", "func_11A7C0", "func_119CB8",
}

ARCHIVE_BOUND = (
    "docs/ai/tasks/", "docs/ai/known-issues/", "docs/ai/tmp/",
    "scratch/", "output/", "research/extracted/", "external/",
)

STATE_LABELS = (
    "状態", "archive", "一時", "使い捨て", "git 管理外", "git 外", "未解決状態",
    "アーカイブ", "削除", ".gitignore", "移動",
)

LOOKBACK = 8

text = AGENTS.read_text(encoding="utf-8")
lines = text.splitlines()

missing = []
unlabeled = []
checked = 0
archive_refs = 0


def labeled(lineno):
    if any(label in lines[lineno - 1] for label in STATE_LABELS):
        return True
    i = lineno - 2
    while i >= 0:
        line = lines[i]
        stripped = line.strip()
        if not stripped:
            i -= 1
            continue
        if line.startswith("## ") or re.match(r"^- \S", line):
            return any(label in line for label in STATE_LABELS)
        if line.startswith("|") and (i == 0 or not lines[i - 1].startswith("|")):
            if any(label in line for label in STATE_LABELS):
                return True
            i -= 1
            continue
        if stripped.endswith(":") and not line.startswith("|"):
            return any(label in line for label in STATE_LABELS)
        i -= 1
    return False


for lineno, line in enumerate(lines, 1):
    for span in re.findall(r"`([^`\n]+)`", line):
        s = span.strip()
        if s in SKIP_EXACT:
            continue
        if "<" in s or "*" in s or " " in s:
            continue
        if not (s.endswith((".md", ".py", ".tsv", ".cpp", ".txt", ".h", ".ps1")) or s.endswith("/")):
            continue
        checked += 1
        # Two-base existence check (KI-20261207-34): repo root or working tree.
        if not (ROOT / s).exists() and not _exists_in_worktree(s):
            missing.append((lineno, s))
        if s.startswith(ARCHIVE_BOUND):
            archive_refs += 1
            if not labeled(lineno):
                unlabeled.append((lineno, s))

print(f"checked={checked}")
for lineno, s in missing:
    print(f"MISSING line {lineno}: {s}")
print(f"archive_bound_refs={archive_refs}")
for lineno, s in unlabeled:
    print(f"UNLABELED line {lineno}: {s}")

ok = not missing and not unlabeled
print("result=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
