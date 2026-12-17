import shutil
from pathlib import Path

# Snapshot the non-regenerable / hand-edited runner sources into MAIN-repo tracked dirs so they
# can be diffed and restored independently of the nested vendor clone. Low-value large regenerables
# (exe/lib/obj/build, *_combined_generated.cpp baselines, extracted ROM, runNN split snapshots)
# are intentionally NOT copied here.
#
# Re-run after editing vendor/scratch sources, then `git add -A` to capture the diff.

MAIN = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
VENDOR = MAIN / r"scratch\vendor_unified\PS2Recomp"

dest_gen = MAIN / "runner_sources" / "generated"
dest_runner = MAIN / "runner_sources" / "runner"
dest_lib = MAIN / "runner_sources" / "vendor_runtime"
dest_cfg = MAIN / "runner_config"
dest_watch = dest_cfg / "watch"
dest_harv = dest_cfg / "harvest"
dest_tools = MAIN / "tools" / "r004" / "pipeline"

# tools/r004/pipeline (dest_tools) is merge-preserved, NOT rmtree'd: its source
# (docs/ai/tmp r004_*.py / r010_*.py / ps2recomp_*.py) is ephemeral (7-day archive
# rule), so rmtree would destroy git-preserved pipeline scripts whose tmp source is
# already gone (KI-20261209-39). tmp scripts are still copied on top (merge below),
# but existing pipeline files are never deleted. The five scratch-sourced dirs keep
# full regenerate semantics (their sources are persistent scratch state).
REGEN_DIRS = (dest_gen, dest_runner, dest_lib, dest_watch, dest_harv)
for d in REGEN_DIRS:
    if d.exists():
        shutil.rmtree(d)
    d.mkdir(parents=True, exist_ok=True)
dest_tools.mkdir(parents=True, exist_ok=True)

# 1) generated dispatch parts (17)
gen_src = VENDOR / r"ps2xRuntime\src\runner\generated"
for p in sorted(gen_src.glob("ps2_recompiled_functions_part_*.cpp")):
    shutil.copy2(p, dest_gen / p.name)

# 2) register_functions.cpp (dispatch table)
shutil.copy2(VENDOR / r"ps2xRuntime\src\runner\register_functions.cpp", dest_runner / "register_functions.cpp")

# 2b) hand-edited runner feature sources (GGPO session/WSA + charselect sync + state_dump codec)
# — vendor-tracked, mirrored flat alongside register_functions.cpp. These live in src/runner/
# (not src/lib/), so the INSTRUMENT list below does not capture them; without this they would be
# missing from the snapshot (user requirement 2026-12-14: charselect/GGPO/roundtrip edits must be
# reflected in runner_sources/). state_dump.{h,cpp} (GameState file codec, vendor 3001122) joined
# in the HID-wiring audit mirror (2026-12-14, UNSAVED=0) but were missing from this list — the
# stale-list rmtree would have deleted them from the snapshot (fixed 2026-12-15).
RUNNER_SRCS = [
    r"ps2xRuntime\src\runner\ggpo_session.cpp",
    r"ps2xRuntime\src\runner\ggpo_session.h",
    r"ps2xRuntime\src\runner\ggpo_wsa.cpp",
    r"ps2xRuntime\src\runner\ggpo_wsa.h",
    r"ps2xRuntime\src\runner\charselect_sync.cpp",
    r"ps2xRuntime\src\runner\charselect_sync.h",
    r"ps2xRuntime\src\runner\state_dump.cpp",
    r"ps2xRuntime\src\runner\state_dump.h",
    r"ps2xRuntime\src\runner\ggpo_nat.cpp",
    r"ps2xRuntime\src\runner\ggpo_nat.h",
]
for rel in RUNNER_SRCS:
    src = VENDOR / rel
    if src.exists():
        shutil.copy2(src, dest_runner / Path(rel).name)

# 3) hand-edited vendor runtime instrumentation (25 files, mirror relative path).
# The last 10 entries (block-diag headers, Sync.cpp, pcsx2 GS backend, HID pad backend + header,
# rdram write-trace header, Support.h, vendor .gitignore with the src/runner exceptions) were
# mirrored by the HID-wiring audit commit (2026-12-14, UNSAVED=0) but were missing from this list
# — the stale-list rmtree would have deleted them from the snapshot (fixed 2026-12-15).
# 2026-12-17: ps2_settings.{h,cpp} (settings.ini mechanism, 7c0bd80) and ggpo_nat.{h,cpp} (NAT
# client, d437549 "untracked gap fix") were tracked in runner_sources but missing from these lists
# → the rmtree deleted them (regression). ps2_settings added to INSTRUMENT (now 27 files), ggpo_nat
# to RUNNER_SRCS so the snapshot preserves them.
INSTRUMENT = [
    r".gitignore",
    r"ps2xIOP\src\emulator\imports\iop_cdvd.cpp",
    r"ps2xRuntime\CMakeLists.txt",
    r"ps2xRuntime\include\ps2_log.h",
    r"ps2xRuntime\include\ps2_runtime.h",
    r"ps2xRuntime\include\runtime\block_diag.h",
    r"ps2xRuntime\include\runtime\ee_scheduler.h",
    r"ps2xRuntime\include\runtime\gs\gs_pcsx2_gs.h",
    r"ps2xRuntime\include\runtime\ps2_pad.h",
    r"ps2xRuntime\include\runtime\ps2_rdram_write_trace.h",
    r"ps2xRuntime\include\runtime\ps2_settings.h",
    r"ps2xRuntime\src\lib\ps2_settings.cpp",
    r"ps2xRuntime\src\lib\Kernel\EeScheduler.cpp",
    r"ps2xRuntime\src\lib\Kernel\Stubs\CD.cpp",
    r"ps2xRuntime\src\lib\Kernel\Stubs\Helpers\Support.h",
    r"ps2xRuntime\src\lib\Kernel\Stubs\MemoryCard.cpp",
    r"ps2xRuntime\src\lib\Kernel\Syscalls\Helpers\Runtime.h",
    r"ps2xRuntime\src\lib\Kernel\Syscalls\Sync.cpp",
    r"ps2xRuntime\src\lib\Kernel\Syscalls\System.cpp",
    r"ps2xRuntime\src\lib\gs\gs_cpu_backend.cpp",
    r"ps2xRuntime\src\lib\gs\gs_pcsx2_backend.cpp",
    r"ps2xRuntime\src\lib\gs\ps2_gs_memory.cpp",
    r"ps2xRuntime\src\lib\ps2_memory.cpp",
    r"ps2xRuntime\src\lib\ps2_pad.cpp",
    r"ps2xRuntime\src\lib\ps2_runtime.cpp",
    r"ps2xRuntime\src\lib\ps2_vfs.cpp",
    r"ps2xRuntime\src\main.cpp",
]
for rel in INSTRUMENT:
    src = VENDOR / rel
    if src.exists():
        out = dest_lib / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, out)

# 4) watch configs (small run/monitor definitions)
for p in sorted((MAIN / "scratch").glob("*.watch.json")):
    shutil.copy2(p, dest_watch / p.name)

# 5) address-table / candidate / target analysis outputs (regenerable only with scripts+ELF)
HARVEST_PATTERNS = (
    "r004_dispatch_candidates.txt",
    "r004_candidates_diag*.txt",
    "r004_handler_table_*.txt",
    "r004_scene_handler_table_*.txt",
    "r004_*_targets.txt",
    "r004_*jump_table*.txt",
    "r004_*state_table*.txt",
    "r004_*chain_targets.txt",
    "r004_*replacement_targets.txt",
    "r004_unregistered_prologue_candidates.txt",
    "r004_*candidate*gap*estimate.txt",
    "r004_*target*estimate.txt",
    "r004_handler_table_registration_gap.txt",
    "r006_*table*.txt",
    "r006_*candidates.txt",
    "r006_*callees.txt",
    "ps2recomp_analyzer_jump_tables*.toml",
    "ps2recomp_*jump_tables*.txt",
)
harvest_seen = set()
for pat in HARVEST_PATTERNS:
    for p in sorted((MAIN / "scratch").glob(pat)):
        if p.name in harvest_seen:
            continue
        harvest_seen.add(p.name)
        shutil.copy2(p, dest_harv / p.name)

# 6) core pipeline scripts from gitignored docs/ai/tmp (dispatch pipeline + summaries)
# Merge semantics (KI-20261209-39): copy on top of dest_tools, never delete.
# dest_tools is NOT rmtree'd above because tmp is ephemeral and git preserves
# the pipeline scripts whose tmp source has been archived away.
tmp = MAIN / r"docs\ai\tmp"
picked = []
for pat in ("r004_*.py", "r010_*.py", "ps2recomp_*.py"):
    for p in sorted(tmp.glob(pat)):
        shutil.copy2(p, dest_tools / p.name)
        picked.append(p.name)

total = 0
count = 0
for base in (dest_gen, dest_runner, dest_lib, dest_watch, dest_harv, dest_tools):
    for p in base.rglob("*"):
        if p.is_file():
            total += p.stat().st_size
            count += 1
print(f"snapshotted_files={count} total_bytes={total} total_MB={total/1048576:.2f} picked_scripts={len(picked)}")
