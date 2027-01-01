#!/usr/bin/env python3
"""Augment re-entry cases in split parts from a stage-1 template.

The stage-1 pipeline added `switch (ctx->pc)` cases for interior
dispatchGuestBranch targets; fresh generator output may lack them, in
which case an interior dispatch falls to `default: break` and runs the
function from its head. This script unions template case lines into the
split output for functions present in both, only where the unify body
already has a switch block and the target label exists in the unify body.

Usage: python tools/analysis/apply_entry_case_augment.py <parts_dir> <template_dir>
Modifies <parts_dir> in place. Reports added cases and anomalies.
"""
import re
import sys
from pathlib import Path

HDR = re.compile(r"^(__declspec\(noinline\) )?void (sub_[0-9A-Fa-f]+_0x[0-9A-Fa-f]+)\(")
CASE = re.compile(r"^(\s*case (0x[0-9A-Fa-f]+u): goto label_([0-9A-Fa-f]+);)\s*$")


def split_functions(text: str):
    """Return (preamble_lines, [(name, header_line, body_lines)])."""
    preamble: list[str] = []
    functions: list[tuple[str, str, list[str]]] = []
    name = None
    header = ""
    body: list[str] = []
    for line in text.splitlines():
        m = HDR.match(line)
        if m:
            if name is not None:
                functions.append((name, header, body))
            name, header, body = m.group(2), line, []
        elif name is None:
            preamble.append(line)
        else:
            body.append(line)
    if name is not None:
        functions.append((name, header, body))
    return preamble, functions


def join_functions(preamble, functions) -> str:
    out = list(preamble)
    for _name, header, body in functions:
        out.append("")
        out.append(header)
        out.extend(body)
    return "\n".join(out) + "\n"


def cases_and_labels(body: list[str]):
    cases: dict[str, str] = {}
    for line in body:
        m = CASE.match(line)
        if m:
            cases[m.group(2)] = m.group(1)
    labels = {line.strip() for line in body if line.strip().startswith("label_") and line.strip().endswith(":")}
    return cases, labels


def augment(unify_body: list[str], template_body: list[str]):
    """Return (new_body, added_count, problems).

    Missing cases get their `label_<addr>:` inserted immediately before
    the `// 0x<addr>:` instruction comment when the label is absent
    (stage-1 placement convention); cases are inserted before `default:`.
    """
    u_cases, u_labels = cases_and_labels(unify_body)
    t_cases, _ = cases_and_labels(template_body)
    missing = {k: v for k, v in t_cases.items() if k not in u_cases}
    if not missing:
        return unify_body, 0, []
    has_switch = any(line.strip() == "switch (ctx->pc) {" for line in unify_body)
    problems = []
    additions = []
    label_inserts: dict[str, str] = {}  # addr -> label line
    for addr, case_line in sorted(missing.items()):
        label = f"label_{addr[2:-1]}:"
        if label not in u_labels:
            comment = f"// {addr[:-1]}:"
            if any(line.strip().startswith(comment) for line in unify_body):
                label_inserts[addr] = label
            else:
                problems.append(f"missing case {addr}: no instruction comment to anchor label")
                continue
        additions.append(case_line)
    if not additions:
        return unify_body, 0, problems
    out = []
    inserted = False
    for line in unify_body:
        for addr in [a for a in list(label_inserts) if line.strip().startswith(f"// {a[:-1]}:")]:
            out.append(label_inserts.pop(addr))
        if has_switch and not inserted and line.strip() == "default: break;":
            out.extend(additions)
            inserted = True
        out.append(line)
    if label_inserts:
        problems.append(f"label anchors not found: {sorted(label_inserts)}")
    if has_switch and not inserted:  # no default: append before the switch closing brace
        for i in range(len(out) - 1, -1, -1):
            if out[i].strip() == "}":
                out[i:i] = additions
                break
    if not has_switch:
        # Create the entry switch after the PS_LOG_ENTRY block (or at the
        # top of the body); `default: break;` falls through to normal entry.
        switch_block = ["", "    switch (ctx->pc) {"] + [f"        {a}" for a in additions] + \
            ["        default: break;", "    }"]
        insert_at = 0
        for i, line in enumerate(out):
            if line.strip() == "#endif":
                insert_at = i + 1
                break
        out[insert_at:insert_at] = switch_block
    return out, len(additions), problems


def main() -> int:
    parts_dir, template_dir = Path(sys.argv[1]), Path(sys.argv[2])
    total_added = 0
    for part in sorted(parts_dir.glob("ps2_recompiled_functions_part_*.cpp")):
        preamble, funcs = split_functions(part.read_text(encoding="utf-8"))
        _, t_funcs = split_functions((template_dir / part.name).read_text(encoding="utf-8"))
        t_by_name = {name: body for name, _h, body in t_funcs}
        new_funcs = []
        for name, header, body in funcs:
            if name in t_by_name:
                body, added, problems = augment(body, t_by_name[name])
                total_added += added
                for p in problems:
                    print(f"ANOMALY {part.name} {name}: {p}")
            new_funcs.append((name, header, body))
        part.write_text(join_functions(preamble, new_funcs), encoding="utf-8", newline="\n")
        print(f"{part.name}: done")
    print(f"total cases added: {total_added}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
