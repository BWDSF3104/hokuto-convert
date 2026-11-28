import re
import sys

# Validate dispatch-table candidate addresses against the generated code.
# usage: r004_validate_candidates.py <dump1.txt> [dump2.txt ...] <out.txt>
# Each dump is an r004_dump_jump_table.py output with lines like:
#   idx=.. addr=0x.. value=0x.. registered=yes|no

if len(sys.argv) < 3:
    raise SystemExit("usage: r004_validate_candidates.py <dump...> <out.txt>")

dumps = sys.argv[1:-1]
out_path = sys.argv[-1]
gen_path = r"scratch\r004_gen_diag45_combined_generated.cpp"

# Collect candidate values (unregistered) from dumps.
candidates = {}
for dp in dumps:
    with open(dp, "r", encoding="utf-8", errors="replace") as f:
        for line in f:
            m = re.search(r"value=0x([0-9a-fA-F]{1,8})\s+registered=(yes|no)", line)
            if not m:
                continue
            val = int(m.group(1), 16)
            reg = m.group(2) == "yes"
            candidates.setdefault(val, {"registered": reg, "sources": []})["sources"].append(dp)

# Parse generated combined: function ranges, instruction-boundary comments, existing cases/labels.
func_ranges = []          # (lo, hi)
func_starts = set()
code_locs = set()
case_addrs = set()
label_addrs = set()

range_re = re.compile(r"// Address: 0x([0-9a-fA-F]{1,8}) - 0x([0-9a-fA-F]{1,8})")
loc_re = re.compile(r"// 0x([0-9a-fA-F]{1,8}): 0x")
case_re = re.compile(r"case 0x([0-9a-fA-F]{1,8})u: goto")
label_re = re.compile(r"label_([0-9a-fA-F]{1,8}):")

with open(gen_path, "r", encoding="utf-8", errors="replace") as f:
    for line in f:
        m = range_re.search(line)
        if m:
            lo = int(m.group(1), 16)
            hi = int(m.group(2), 16)
            func_ranges.append((lo, hi))
            func_starts.add(lo)
            continue
        m = loc_re.search(line)
        if m:
            code_locs.add(int(m.group(1), 16))
            continue
        m = case_re.search(line)
        if m:
            case_addrs.add(int(m.group(1), 16))
            continue
        m = label_re.search(line)
        if m:
            try:
                label_addrs.add(int(m.group(1), 16))
            except ValueError:
                pass

def in_func_range(addr):
    for lo, hi in func_ranges:
        if lo <= addr <= hi:
            return lo, hi
    return None

def looks_like_data(addr):
    if addr == 0:
        return True
    if addr < 0x1000:
        return True
    # printable ascii packed words (e.g. 0x50434947 == 'GICP') are data
    b = [(addr >> (8 * i)) & 0xFF for i in range(4)]
    if all(0x20 <= x < 0x7F for x in b):
        return True
    return False

rows = []
for val, info in sorted(candidates.items()):
    rng = in_func_range(val)
    is_code_loc = val in code_locs
    is_func_start = val in func_starts
    has_case = val in case_addrs
    has_label = val in label_addrs
    data = looks_like_data(val)
    if data:
        verdict = "DATA_OR_INVALID"
    elif rng is None:
        verdict = "NOT_IN_CODE_REGION"
    elif not is_code_loc:
        verdict = "NOT_INSTRUCTION_BOUNDARY"
    elif info["registered"] and has_case and has_label:
        verdict = "ALREADY_REGISTERED"
    elif is_func_start:
        verdict = "REGISTER_FUNC_START"
    else:
        verdict = "REGISTER_BLOCK_ENTRY"
    rows.append((val, info["registered"], rng, is_code_loc, is_func_start, has_case, has_label, verdict))

with open(out_path, "w", encoding="utf-8") as out:
    out.write(f"gen={gen_path}\n")
    out.write(f"candidate_count={len(rows)}\n")
    counts = {}
    for r in rows:
        counts[r[7]] = counts.get(r[7], 0) + 1
    out.write("verdict_counts=" + str(counts) + "\n\n")
    for val, reg, rng, code, fstart, case, label, verdict in rows:
        rng_s = f"0x{rng[0]:08X}-0x{rng[1]:08X}" if rng else "none"
        out.write(
            f"0x{val:08X} registered={reg} range={rng_s} code_loc={code} func_start={fstart} "
            f"case={case} label={label} verdict={verdict}\n"
        )

print(out_path)
