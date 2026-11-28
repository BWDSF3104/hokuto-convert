import shutil
from pathlib import Path

# Snapshot the non-regenerable / hand-edited runner sources into MAIN-repo tracked dirs so they
# can be diffed and restored independently of the nested vendor clone. Low-value large regenerables
# (exe/lib/obj/build, *_combined_generated.cpp baselines, extracted ROM, runNN split snapshots)
# are intentionally NOT copied here.
#
# Re-run after editing vendor/scratch sources, then `git add -A` to capture the diff.

MAIN = Path(r"S:\Documents\Kilo_Commons\HokutoConvert")
VENDOR = MAIN / r"scratch\vendor\PS2Recomp"

dest_gen = MAIN / "runner_sources" / "generated"
dest_runner = MAIN / "runner_sources" / "runner"
dest_lib = MAIN / "runner_sources" / "vendor_runtime"
dest_cfg = MAIN / "runner_config"
dest_watch = dest_cfg / "watch"
dest_harv = dest_cfg / "harvest"
dest_tools = MAIN / "tools" / "r004" / "pipeline"

for d in (dest_gen, dest_runner, dest_lib, dest_watch, dest_harv, dest_tools):
    if d.exists():
        shutil.rmtree(d)
    d.mkdir(parents=True, exist_ok=True)

# 1) generated dispatch parts (17)
gen_src = VENDOR / r"ps2xRuntime\src\runner\generated"
for p in sorted(gen_src.glob("ps2_recompiled_functions_part_*.cpp")):
    shutil.copy2(p, dest_gen / p.name)

# 2) register_functions.cpp (dispatch table)
shutil.copy2(VENDOR / r"ps2xRuntime\src\runner\register_functions.cpp", dest_runner / "register_functions.cpp")

# 3) hand-edited vendor runtime instrumentation (13 tracked-modified files, mirror relative path)
INSTRUMENT = [
    r"ps2xIOP\src\emulator\imports\iop_cdvd.cpp",
    r"ps2xRuntime\CMakeLists.txt",
    r"ps2xRuntime\include\ps2_log.h",
    r"ps2xRuntime\include\ps2_runtime.h",
    r"ps2xRuntime\src\lib\Kernel\EeScheduler.cpp",
    r"ps2xRuntime\src\lib\Kernel\Stubs\CD.cpp",
    r"ps2xRuntime\src\lib\Kernel\Syscalls\System.cpp",
    r"ps2xRuntime\src\lib\gs\gs_cpu_backend.cpp",
    r"ps2xRuntime\src\lib\gs\ps2_gs_memory.cpp",
    r"ps2xRuntime\src\lib\ps2_memory.cpp",
    r"ps2xRuntime\src\lib\ps2_runtime.cpp",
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

# 5) harvest / candidate / analysis outputs (regenerable only with scripts+ELF)
for pat in ("r004_dispatch_candidates.txt", "r004_candidates_diag49.txt", "r004_handler_table_*.txt"):
    for p in sorted((MAIN / "scratch").glob(pat)):
        shutil.copy2(p, dest_harv / p.name)

# 6) core pipeline scripts from gitignored docs/ai/tmp (dispatch pipeline + summaries)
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
