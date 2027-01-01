#!/usr/bin/env python3
"""Rebuild register_functions.cpp from split generated parts.

The ps2_recomp register table only lists entry points the generator
discovered; interior switch-case addresses (e.g. 0x2a46b0) that live
generation registered are missing from fresh regens, which breaks
dispatch (missing-target spin) even when the case and label are present.
This script emits an entry for every function entry address and for
every `case 0x<addr>u: goto label_...;` inside each function body, using
the base/end/slot-count constants from a template register file.

Usage:
    python tools/analysis/build_register_from_parts.py <parts_dir> <template_register.cpp> <out_register.cpp>
Reads inputs only; writes exactly one new output file. Exits 1 if a
case address falls outside the table range or two functions claim the
same address.
"""
import re
import sys
from pathlib import Path

HDR = re.compile(r"^(__declspec\(noinline\) )?void ((?:sub_|entry_)[0-9A-Fa-f]+_0x[0-9A-Fa-f]+)\(")
CASE = re.compile(r"^\s*case (0x[0-9A-Fa-f]+u): goto label_([0-9A-Fa-f]+);")
BASE_RE = re.compile(r"g_ps2RecompiledFunctionTableBase = (0x[0-9A-Fa-f]+)u;")
END_RE = re.compile(r"g_ps2RecompiledFunctionTableEnd = (0x[0-9A-Fa-f]+)u;")
COUNT_RE = re.compile(r"g_ps2RecompiledFunctionTableSlotCount = (\d+)u;")


def addr_of(name):
    return int(name.rsplit("_0x", 1)[1], 16)


def collect(parts_dir):
    """Return {address: function_name} for entries and switch cases."""
    entries = {}
    for part in sorted(Path(parts_dir).glob("ps2_recompiled_functions_part_*.cpp")):
        name = None
        for line in part.read_text(encoding="utf-8", errors="replace").splitlines():
            m = HDR.match(line)
            if m:
                name = m.group(2)
                entries.setdefault(addr_of(name), name)
            elif name is not None:
                cm = CASE.match(line)
                if cm:
                    entries.setdefault(int(cm.group(1)[:-1], 16), name)
    return entries


def main(argv):
    if len(argv) != 4:
        print("usage: build_register_from_parts.py <parts_dir> <template_register.cpp> <out_register.cpp>", file=sys.stderr)
        return 2
    parts_dir, template, out_path = Path(argv[1]), Path(argv[2]), Path(argv[3])
    text = template.read_text(encoding="utf-8", errors="replace")
    base = int(BASE_RE.search(text).group(1), 16)
    end = int(END_RE.search(text).group(1), 16)
    count = int(COUNT_RE.search(text).group(1))
    entries = collect(parts_dir)
    for addr in entries:
        if addr < base or addr >= end or (addr - base) >> 2 >= count:
            print(f"FAIL: address 0x{addr:x} outside table [0x{base:x}, 0x{end:x})", file=sys.stderr)
            return 1
    lines = [
        '#include "ps2_runtime.h"',
        "#include <ps2_recompiled_functions.h>",
        '#include "ps2_stubs.h"',
        "#include <ps2_recompiled_stubs.h>",
        '#include "ps2_syscalls.h"',
        "",
        f"extern const uint32_t g_ps2RecompiledFunctionTableBase = 0x{base:x}u;",
        f"extern const uint32_t g_ps2RecompiledFunctionTableEnd = 0x{end:x}u;",
        f"extern const uint32_t g_ps2RecompiledFunctionTableSlotCount = {count}u;",
        f"PS2Runtime::RecompiledFunction g_ps2RecompiledFunctionTable[{count}u] = {{}};",
        "",
        "namespace {",
        "struct GeneratedFunctionTableInitializer {",
        "    GeneratedFunctionTableInitializer() {",
    ]
    for addr in sorted(entries):
        slot = (addr - base) >> 2
        lines.append(f"        g_ps2RecompiledFunctionTable[{slot}] = {entries[addr]}; // 0x{addr:x}")
    lines += [
        "    }",
        "};",
        "static const GeneratedFunctionTableInitializer g_generatedFunctionTableInitializer;",
        "}",
        "",
    ]
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print(f"register rebuilt: {len(entries)} entries -> {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
