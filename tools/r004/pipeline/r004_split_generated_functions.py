import re
import sys
from pathlib import Path

GEN_PATH = Path(r"scratch\vendor\PS2Recomp_split\ps2xRuntime\src\runner\ps2_recompiled_functions.cpp")
for arg in sys.argv[1:]:
    if arg.startswith("--generated="):
        GEN_PATH = Path(arg.split("=", 1)[1])
OUT_DIR = GEN_PATH.parent / "generated"
PREAMBLE_LINES = 12
FUNC_RE = re.compile(r"^void (?P<name>[A-Za-z0-9_]+)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{\n")

def main():
    apply = "--apply" in sys.argv
    max_bytes = 6_000_000
    for arg in sys.argv[1:]:
        if arg.startswith("--max-bytes="):
            max_bytes = int(arg.split("=", 1)[1])

    if not GEN_PATH.exists():
        raise SystemExit(f"generated source not found: {GEN_PATH}")

    text = GEN_PATH.read_text(encoding="utf-8", errors="replace")
    lines = text.splitlines(keepends=True)
    first_func = None
    for i, line in enumerate(lines):
        if FUNC_RE.match(line):
            first_func = i
            break
    if first_func is None:
        raise SystemExit("no generated function start found")

    preamble = lines[:first_func]
    func_starts = [i for i, line in enumerate(lines[first_func:], start=first_func) if FUNC_RE.match(line)]
    if not func_starts:
        raise SystemExit("no function starts")

    groups = []
    for idx, start in enumerate(func_starts):
        end = func_starts[idx + 1] if idx + 1 < len(func_starts) else len(lines)
        groups.append((start, end, lines[start:end]))

    chunks = []
    current = []
    current_bytes = 0
    for start, end, block in groups:
        block_bytes = sum(len(line.encode("utf-8", errors="replace")) for line in block)
        if current and current_bytes + block_bytes > max_bytes:
            chunks.append(current)
            current = []
            current_bytes = 0
        current.append((start, end, block))
        current_bytes += block_bytes
    if current:
        chunks.append(current)

    dry_path = Path(r"scratch\r004_generated_split_dry_run.txt")
    out = []
    out.append(f"original_path={GEN_PATH}")
    out.append(f"original_bytes={len(text.encode('utf-8', errors='replace'))}")
    out.append(f"original_lines={len(lines)}")
    out.append(f"first_function_line={first_func + 1}")
    out.append(f"function_count={len(groups)}")
    out.append(f"chunk_count={len(chunks)}")
    out.append(f"target_max_chunk_bytes={max_bytes}")
    for idx, chunk in enumerate(chunks):
        chunk_lines = sum((end - start) for start, end, _ in chunk)
        chunk_bytes = sum(sum(len(line.encode("utf-8", errors="replace")) for line in block) for _, _, block in chunk)
        func_count = len(chunk)
        out.append(f"chunk={idx:03d} line_start={chunk[0][0] + 1} line_end={chunk[-1][1]} functions={func_count} lines={chunk_lines} bytes={chunk_bytes}")

    dry_path.write_text("\n".join(out) + "\n", encoding="utf-8")
    print(dry_path)

    if apply:
        if OUT_DIR.exists():
            existing = list(OUT_DIR.glob("ps2_recompiled_functions_part_*.cpp"))
            for p in existing:
                p.unlink()
        OUT_DIR.mkdir(parents=True, exist_ok=True)
        for idx, chunk in enumerate(chunks):
            part_path = OUT_DIR / f"ps2_recompiled_functions_part_{idx:03d}.cpp"
            body = []
            body.extend(preamble)
            for _, _, block in chunk:
                body.extend(block)
            part_path.write_text("".join(body), encoding="utf-8")
        GEN_PATH.write_text("// generated functions moved to generated/ps2_recompiled_functions_part_*.cpp\n", encoding="utf-8")

        cmake_path = GEN_PATH.parent.parent.parent / "CMakeLists.txt"
        cmake = cmake_path.read_text(encoding="utf-8", errors="replace")
        add_block = """
file(GLOB RUNNER_GENERATED_SRC_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/runner/generated/*.cpp"
)
list(APPEND RUNNER_SRC_FILES ${RUNNER_GENERATED_SRC_FILES})
foreach(RUNNER_GENERATED_SRC_FILE IN ITEMS ${RUNNER_GENERATED_SRC_FILES})
    set_source_files_properties(${RUNNER_GENERATED_SRC_FILE} PROPERTIES
        SKIP_UNITY_BUILD_INCLUSION TRUE
    )
endforeach()
"""
        marker = "set(RUNNER_MAIN_CPP"
        if "src/runner/generated" not in cmake:
            if marker not in cmake:
                raise SystemExit("CMakeLists marker not found: " + str(cmake_path))
            cmake_path.write_text(cmake.replace(marker, add_block + marker, 1), encoding="utf-8")
        print("applied split")

if __name__ == "__main__":
    main()
