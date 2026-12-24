"""Split a combined ps2_recompiled_functions.cpp into part files using the
function-name ranges of a template parts directory (e.g. the live generated
dir). Each part gets the combined file's preamble header. Read-only w.r.t.
inputs; writes to the output directory.
Usage: python tools/analysis/split_parts.py <combined.cpp> <template_parts_dir> <out_dir>
Requires exactly 3 arguments; exits 2 with usage on misuse.
"""
import re
import sys
from pathlib import Path

FUNC_RE = re.compile(
    r"^(__declspec\(noinline\) )?void ([A-Za-z_]\w*)\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{"
)


def parse_functions(path):
    """Return (preamble_lines, [(name, [lines])]) for a C++ source file."""
    lines = Path(path).read_text(errors="replace").replace("\r\n", "\n").split("\n")
    preamble = []
    functions = []
    current = None
    for line in lines:
        m = FUNC_RE.match(line)
        if m:
            if current is not None:
                functions.append(current)
            current = (m.group(2), [line])
        elif current is not None:
            current[1].append(line)
        else:
            preamble.append(line)
    if current is not None:
        functions.append(current)
    return preamble, functions


def main():
    if len(sys.argv) != 4:
        print("usage: python tools/analysis/split_parts.py <combined.cpp> <template_parts_dir> <out_dir>", file=sys.stderr)
        return 2
    combined = Path(sys.argv[1])
    template = Path(sys.argv[2])
    out_dir = Path(sys.argv[3])
    preamble, functions = parse_functions(combined)
    by_name = {name: body for name, body in functions}
    out_dir.mkdir(parents=True, exist_ok=True)
    carried = []
    for part in sorted(template.glob("ps2_recompiled_functions_part_*.cpp")):
        template_preamble, template_funcs = parse_functions(part)
        names = [name for name, _ in template_funcs]
        with open(out_dir / part.name, "w", encoding="utf-8", newline="\n") as f:
            # Combined preamble: the genproof combined output's include
            # set (includes ps2_etw.h, which the perf/ETW code in the
            # function bodies requires). The template (live) preamble
            # omits ps2_etw.h and produced uncompilable splits.
            f.write("\n".join(preamble))
            f.write("\n\n")
            for name, template_body in template_funcs:
                # Stub overlay (unify-fix-design.md): a template body that
                # calls ps2_stubs:: / ps2_syscalls:: is a hand-written stub
                # replacement and wins over the combined full body, not only
                # when the function is absent from the combined output.
                if any("ps2_stubs::" in ln or "ps2_syscalls::" in ln for ln in template_body):
                    carried.append(name)
                    f.write("\n".join(template_body))
                elif name in by_name:
                    f.write("\n".join(by_name[name]))
                else:
                    # Hand-written stub replacement: carry over the template body.
                    carried.append(name)
                    f.write("\n".join(template_body))
                f.write("\n")
        print(f"{part.name}: {len(names)} functions")
    print(f"carried over from template (stub replacements): {len(carried)}")
    print(f"split OK: {len(functions)} combined functions -> "
          f"{len(list(out_dir.glob('*.cpp')))} parts")
    return 0


if __name__ == "__main__":
    sys.exit(main())
