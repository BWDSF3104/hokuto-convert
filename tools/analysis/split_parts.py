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
    # Combined-only functions (e.g. synthesized stub entry points such as
    # scePad2End_0x29a200, present in the combined output and in the regen
    # register_functions.cpp but not as separate template functions) must
    # still be emitted, assigned to the part whose address range contains
    # them. Address is the _0x<hex> suffix of the function name.
    def _addr(name):
        try:
            return int(name.rsplit("_0x", 1)[1], 16)
        except (IndexError, ValueError):
            return None

    part_files = sorted(template.glob("ps2_recompiled_functions_part_*.cpp"))
    template_names = {}
    part_firsts = []
    for part in part_files:
        _pre, t_funcs = parse_functions(part)
        template_names[part] = {n for n, _ in t_funcs}
        part_firsts.append(next((_addr(n) for n, _ in t_funcs if _addr(n) is not None), None))
    # Owner of a combined-only function: the last part whose first address
    # is <= the function's address (first part if below all firsts).
    extras_by_part = {part: [] for part in part_files}
    for name in by_name:
        if any(name in names for names in template_names.values()):
            continue
        a = _addr(name)
        if a is None:
            continue
        owner = part_files[0]
        for part, first in zip(part_files, part_firsts):
            if first is not None and a >= first:
                owner = part
        extras_by_part[owner].append(name)
    for part in part_files:
        extras = sorted(extras_by_part[part], key=_addr)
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
                # Stub overlay (unify-fix-design.md): when exactly one side
                # is a stub body (calls ps2_stubs:: / ps2_syscalls::) the
                # template wins. A template stub is a hand-written stub
                # replacement over a combined full body; a combined stub
                # (config `stubs` synthesis, e.g. scePad2) over a template
                # full body likewise keeps the template body. When both
                # sides are stubs or both are full, the combined body is
                # used (fresh generation), as before.
                def _is_stub(lines):
                    return any("ps2_stubs::" in ln or "ps2_syscalls::" in ln for ln in lines)
                if name in by_name and _is_stub(template_body) != _is_stub(by_name[name]):
                    carried.append(name)
                    f.write("\n".join(template_body))
                elif name in by_name:
                    f.write("\n".join(by_name[name]))
                else:
                    # Hand-written stub replacement: carry over the template body.
                    carried.append(name)
                    f.write("\n".join(template_body))
                f.write("\n")
            for name in extras:
                f.write("\n".join(by_name[name]))
                f.write("\n")
        print(f"{part.name}: {len(names)} functions (+{len(extras)} combined-only)")
    print(f"carried over from template (stub replacements): {len(carried)}")
    print(f"split OK: {len(functions)} combined functions -> "
          f"{len(list(out_dir.glob('*.cpp')))} parts")
    return 0


if __name__ == "__main__":
    sys.exit(main())
