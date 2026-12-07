"""PS2Recomp stub 分類監査.

現行 scratch build の generated code で `ps2_stubs::*` へ置換されている関数を列挙し、
  - stub 未適用版（`ps2recomp_out_skip`）の命令列
  - host 側 stub 実装の実体
  - ELF symtab のシンボル名・型・size
を照合して「正当なライブラリstub / ゲーム固有処理の誤分類候補 / 判定保留」へ分類する。

使い方:
    python tools/analysis/hk_stub_audit.py [--out-prefix scratch/hk_stub_audit]

生成するもの:
    <prefix>_report.txt   人間可読レポート（分類一覧・根拠）
    <prefix>.csv          機械可読（再監査・差分比較用）
"""

from __future__ import annotations

import argparse
import csv
import re
from pathlib import Path

MAIN = Path(__file__).resolve().parents[2]

GEN_DIR = MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated"
REF_FILE = MAIN / "scratch/ps2recomp_out_skip/ps2_recompiled_functions.cpp"
ELF_FILE = MAIN / "scratch/extracted/SLPM_666.60"
STUB_DIRS = (
    MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs",
    MAIN / "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls",
)
ANALYZER_CONFIG_DIR = MAIN / "tools/analysis/config"

FUNC_RE = re.compile(r"^void (\w+)_0x([0-9a-fA-F]{1,8})\(uint8_t\* rdram, R5900Context\* ctx, PS2Runtime \*runtime\) \{")
STUB_CALL_RE = re.compile(r"ps2_stubs::([A-Za-z0-9_]+)\(")
CALLEE_RE = re.compile(r"\b(?:sub_|func_)([0-9a-fA-F]{6})\b")
ABS_DATA_RE = re.compile(r"\b0x0*([1-3][0-9a-fA-F]{5,7})\b")
HOST_FUNC_RE = re.compile(r"^\s*void ([A-Za-z_][A-Za-z0-9_]*)\(uint8_t \*rdram, R5900Context \*ctx, PS2Runtime \*runtime\)")

# host stub 本体が「guest 制御・memory access・runtime API を伴わない定数返りだけ」かを判定する。
# 引数読取 (getReg*) と戻り値設定 (setReturn*) はどの stub でも現れるため substantive 数えない。
TRIVIAL_CALLS = {
    "setReturn", "setReturnU32", "setReturnS32", "setReturnU64", "setReturnS64",
    "getReg", "getRegU32", "getRegS32", "getRegU64", "getRegS64",
    "int32To128", "uint32To128", "int64To128", "uint64To128",
    "RUNTIME_LOG", "RUNTIME_ERROR", "PS_LOG_ENTRY", "flush",
}
SUBSTANTIVE_RE = re.compile(
    r"\b(if|for|while|switch|goto)\s*\(|"
    r"runtime\s*(\.|->)|"
    r"\bm_memory\b|\bgetRDRAM\b|\bguestMalloc\b|\bguestFree\b|\bguestCalloc\b|\bguestRealloc\b|"
    r"\b(read8|read16|read32|read64|write8|write16|write32|write64|memset|memcpy|memmove)\s*\("
)
CALL_RE = re.compile(r"\b([A-Za-z_][A-Za-z0-9_:]{1,})\s*\(")




LIBC_FAMILY = {
    "memcpy", "memset", "memmove", "memcmp", "memchr", "memclr", "bcopy", "bzero",
    "malloc", "free", "calloc", "realloc", "malloc_r", "free_r", "calloc_r", "realloc_r",
    "malloc_extend_top", "malloc_trim_r", "__malloc_lock", "__malloc_unlock",
    "strlen", "strcmp", "strcpy", "strncpy", "strcat", "strncat", "strncmp", "strcmp",
    "strstr", "strchr", "strrchr", "strdup", "strtok", "strtol", "strtoul", "atoi", "atof",
    "sprintf", "snprintf", "vsprintf", "vsnprintf", "printf", "puts", "fflush",
    "rand", "srand", "abs", "div", "qsort", "bsearch", "mbtowc", "mbtowc_r",
    "__divdi3", "__ieee754_rem_pio2f", "__kernel_cosf", "__kernel_sinf",
}


CALL_SITE_RE = re.compile(r"_0x([0-9a-fA-F]{1,8})\(")


def parse_generated_functions(path: Path, call_counter: dict[int, int] | None = None) -> dict[int, dict]:
    """1 関数単位で {addr: {name, stub, body_lines, callees, abs_refs}} を返す。"""
    out: dict[int, dict] = {}
    name = None
    addr = None
    body_lines = 0
    stubs: set[str] = set()
    callees: set[str] = set()
    abs_refs: set[int] = set()
    in_body = False

    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if call_counter is not None:
            for cm in CALL_SITE_RE.finditer(line):
                call_counter[int(cm.group(1), 16)] += 1
        m = FUNC_RE.match(line)
        if m:
            if in_body and addr is not None:
                out[addr] = {
                    "name": name,
                    "stubs": sorted(stubs),
                    "body_lines": body_lines,
                    "callees": sorted(callees),
                    "abs_refs": sorted(abs_refs),
                }
            name = m.group(1)
            addr = int(m.group(2), 16)
            body_lines = 0
            stubs = set()
            callees = set()
            abs_refs = set()
            in_body = True
            continue
        if not in_body:
            continue
        if line.startswith("}"):
            out[addr] = {
                "name": name,
                "stubs": sorted(stubs),
                "body_lines": body_lines,
                "callees": sorted(callees),
                "abs_refs": sorted(abs_refs),
            }
            in_body = False
            addr = None
            continue
        body_lines += 1
        for sm in STUB_CALL_RE.finditer(line):
            stubs.add(sm.group(1))
        for cm in CALLEE_RE.finditer(line):
            callees.add(cm.group(1).lower())
        for am in ABS_DATA_RE.finditer(line):
            abs_refs.add(int(am.group(1), 16))
    return out


def parse_host_stubs() -> dict[str, dict]:
    """ps2_stubs::* の host 実装を {name: {file, lines, kind}} へまとめる。"""
    out: dict[str, dict] = {}
    for d in STUB_DIRS:
        if not d.exists():
            continue
        for path in sorted(d.rglob("*.cpp")):
            text = path.read_text(encoding="utf-8", errors="replace").splitlines()
            i = 0
            while i < len(text):
                m = HOST_FUNC_RE.match(text[i])
                if not m:
                    i += 1
                    continue
                name = m.group(1)
                depth = 0
                body: list[str] = []
                j = i
                while j < len(text):
                    line = text[j]
                    depth += line.count("{") - line.count("}")
                    if j > i or depth:
                        body.append(line.strip())
                    j += 1
                    if depth == 0 and j > i + 1:
                        break
                meaningful = [b for b in body if b and not b.startswith(("//", "/*", "*"))]
                joined = " ".join(meaningful)
                callees = {c for c in CALL_RE.findall(joined) if c not in TRIVIAL_CALLS and not c.startswith("std::")}
                substantive = bool(SUBSTANTIVE_RE.search(joined))
                out[name] = {
                    "file": str(path.relative_to(MAIN)),
                    "lines": len(meaningful),
                    "kind": "IMPLEMENTED" if (substantive or callees) else "TRIVIAL",
                    "callees": sorted(callees)[:8],
                }
                i = j
    return out


def parse_toml_stubs() -> dict[Path, list[tuple[str, int]]]:
    """解析設定 TOML の stubs / entry_points / skip リストを読む。"""
    out: dict[Path, list[tuple[str, int]]] = {}
    for path in sorted(ANALYZER_CONFIG_DIR.glob("*.toml")):
        text = path.read_text(encoding="utf-8", errors="replace")
        m = re.search(r"stubs = \[(.*?)\]", text, re.S)
        if not m:
            continue
        entries = []
        for item in re.findall(r'"([^"]+)"', m.group(1)):
            nm = re.match(r"(.+)@0x([0-9a-fA-F]+)$", item)
            if nm:
                entries.append((nm.group(1), int(nm.group(2), 16)))
        out[path] = entries
    return out


def parse_elf_symbols(path: Path) -> dict[int, dict]:
    """ELF32 (PS2 EE) symtab / dynsym を address -> symbol へ変換する。"""
    out: dict[int, dict] = {}
    if not path.exists():
        return out
    data = path.read_bytes()
    if data[:4] != b"\x7fELF":
        return out
    ei_class = data[4]      # 1 = 32bit, 2 = 64bit
    endian = "little" if data[5] == 1 else "big"

    def u16(o: int) -> int:
        return int.from_bytes(data[o:o + 2], endian)

    def u32(o: int) -> int:
        return int.from_bytes(data[o:o + 4], endian)

    if ei_class == 1:
        e_shoff, e_shentsize_o, e_shnum_o = u32(0x20), 0x2E, 0x30
    else:
        e_shoff, e_shentsize_o, e_shnum_o = int.from_bytes(data[0x28:0x30], endian), 0x3A, 0x3C

    e_shentsize = u16(e_shentsize_o)
    e_shnum = u16(e_shnum_o)

    sections = []
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        if ei_class == 1:
            sh_type, sh_offset, sh_size, sh_link, sh_entsize = u32(off + 4), u32(off + 16), u32(off + 20), u32(off + 24), u32(off + 36)
        else:
            sh_type = u32(off + 4)
            sh_offset = int.from_bytes(data[off + 24:off + 32], endian)
            sh_size = int.from_bytes(data[off + 32:off + 40], endian)
            sh_link = u32(off + 40)
            sh_entsize = u32(off + 56)
        sections.append((sh_type, sh_offset, sh_size, sh_link, sh_entsize))

    for sh_type, sh_offset, sh_size, sh_link, sh_entsize in sections:
        if sh_type not in (2, 11):  # SHT_PROGBITS(.symtab) / SHT_dynsym
            continue
        if sh_link >= len(sections):
            continue
        strtab = sections[sh_link][1]
        entsize = sh_entsize or 16
        count = sh_size // entsize if entsize else 0
        for k in range(count):
            so = sh_offset + k * entsize
            st_name = u32(so)
            st_value = u32(so + 4)
            st_size = u32(so + 8)
            st_info = data[so + 12]
            end = data.find(b"\x00", strtab + st_name)
            if end < 0:
                continue
            name = data[strtab + st_name:end].decode("ascii", "replace")
            if not name:
                continue
            out.setdefault(st_value, {"name": name, "type": st_info & 0xF, "size": st_size, "section": sh_type})
    return out


def classify(entry: dict, host: dict | None, sym: dict | None, callers: int) -> tuple[str, list[str]]:
    stub_names = entry["stubs"]
    reason: list[str] = []
    if not stub_names:
        return "NOT_STUBBED", reason

    host_kind = host["kind"] if host else "MISSING"
    host_lines = host["lines"] if host else 0
    ref_lines = entry.get("ref_body_lines", 0)
    ref_callees = entry.get("ref_callees", [])
    ref_abs = entry.get("ref_abs_refs", [])

    reason.append(f"host={host_kind}(lines={host_lines})")
    if host:
        reason.append(f"host_callees={len(host['callees'])}")
    reason.append(f"guest_body_lines={ref_lines}")
    reason.append(f"guest_callees={len(ref_callees)}")
    reason.append(f"guest_abs_refs={len(ref_abs)}")
    reason.append(f"guest_call_sites={callers}")

    if sym is not None:
        if sym["name"] not in stub_names:
            reason.append(f"elf_symbol={sym['name']}")
    else:
        reason.append("elf_symbol=None")

    if host is None:
        return "UNDECIDED", reason + ["no host implementation found"]
    if host_kind == "TRIVIAL":
        if ref_lines >= 8:
            return "TRIVIAL_STUB_OVER_SUBSTANTIAL_GUEST", reason + ["host returns a constant while guest body is real code"]
        return "LEGIT_SIMPLE", reason
    if ref_lines >= 8:
        return "HLE_REPLACEMENT", reason + ["guest library body replaced by host implementation"]
    return "LEGIT_SIMPLE", reason


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out-prefix", default="scratch/hk_stub_audit")
    args = ap.parse_args()

    if not GEN_DIR.exists():
        print(f"missing generated dir: {GEN_DIR}")
        return 1
    if not REF_FILE.exists():
        print(f"missing no-stub reference: {REF_FILE}")
        return 1

    print("[1/5] parsing current generated parts ...")
    active: dict[int, dict] = {}
    call_counts: dict[int, int] = {}
    for part in sorted(GEN_DIR.glob("ps2_recompiled_functions_part_*.cpp")):
        for addr, entry in parse_generated_functions(part, call_counts).items():
            if entry["stubs"]:
                entry["part"] = part.name
                active[addr] = entry
    print(f"    active_stub_functions={len(active)}")

    print("[2/5] parsing no-stub reference ...")
    ref_all = parse_generated_functions(REF_FILE)
    print(f"    reference_functions={len(ref_all)}")

    print("[3/5] parsing host stub implementations ...")
    hosts = parse_host_stubs()
    print(f"    host_stub_impls={len(hosts)}")

    print("[4/5] parsing TOML stub lists and ELF symbols ...")
    toml_stubs = parse_toml_stubs()
    for path, entries in sorted(toml_stubs.items()):
        print(f"    {path.name} stubs={len(entries)}")
    symbols = parse_elf_symbols(ELF_FILE)
    print(f"    elf_symbols={len(symbols)}")

    print("[5/5] classifying ...")
    rows = []
    counts: dict[str, int] = {}
    for addr, entry in sorted(active.items()):
        ref = ref_all.get(addr, {})
        entry["ref_body_lines"] = ref.get("body_lines", 0)
        entry["ref_callees"] = ref.get("callees", [])
        entry["ref_abs_refs"] = ref.get("abs_refs", [])
        stub_name = entry["stubs"][0]
        host = hosts.get(stub_name)
        sym = symbols.get(addr)
        kind, reason = classify(entry, host, sym)
        counts[kind] = counts.get(kind, 0) + 1
        rows.append({
            "addr": f"0x{addr:08x}",
            "generated_name": entry["name"],
            "stub": stub_name,
            "all_stubs": "|".join(entry["stubs"]),
            "part": entry["part"],
            "host_kind": host["kind"] if host else "MISSING",
            "host_file": host["file"] if host else "",
            "guest_lines": entry["ref_body_lines"],
            "guest_callees": len(entry["ref_callees"]),
            "guest_abs_refs": len(entry["ref_abs_refs"]),
            "guest_callee_sample": ",".join(entry["ref_callees"][:6]),
            "elf_symbol": sym["name"] if sym else "",
            "elf_size": sym["size"] if sym else "",
            "verdict": kind,
            "reason": "; ".join(reason),
        })

    out_prefix = Path(args.out_prefix)
    out_prefix.parent.mkdir(parents=True, exist_ok=True)
    csv_path = out_prefix.with_suffix(".csv")
    with csv_path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)

    order = {"MISCLASS_CANDIDATE": 0, "UNDECIDED": 1, "LEGIT_STUB": 2}
    rows.sort(key=lambda r: (order.get(r["verdict"], 9), -int(r["guest_lines"])))

    lines = []
    lines.append("# PS2Recomp stub 分類監査レポート")
    lines.append("")
    lines.append(f"- 対象 generated: `{GEN_DIR.relative_to(MAIN)}`")
    lines.append(f"- 比較用 no-stub 生成物: `{REF_FILE.relative_to(MAIN)}`")
    lines.append(f"- 生成物 stub 関数数: {len(active)}")
    for path, entries in sorted(toml_stubs.items()):
        lines.append(f"- TOML stubs: {path.name} = {len(entries)} 件")
    lines.append("")
    lines.append("## 分類内訳")
    for kind, n in sorted(counts.items(), key=lambda kv: order.get(kv[0], 9)):
        lines.append(f"- {kind}: {n}")
    lines.append("")
    lines.append("## 誤分類候補（host stub が定数返り等のみで、guest 実命令列が破棄されている）")
    lines.append("")
    lines.append("| addr | generated name | stub | host | guest lines | callees | abs refs | ELF symbol |")
    lines.append("|---|---|---|---|---|---|---|---|")
    for r in rows:
        if r["verdict"] != "MISCLASS_CANDIDATE":
            continue
        lines.append(
            f"| {r['addr']} | {r['generated_name']} | {r['stub']} | {r['host_kind']} | "
            f"{r['guest_lines']} | {r['guest_callees']} | {r['guest_abs_refs']} | {r['elf_symbol']} |"
        )
    lines.append("")
    lines.append("## 判定保留")
    lines.append("")
    lines.append("| addr | generated name | stub | host | guest lines | reason |")
    lines.append("|---|---|---|---|---|---|")
    for r in rows:
        if r["verdict"] != "UNDECIDED":
            continue
        lines.append(f"| {r['addr']} | {r['generated_name']} | {r['stub']} | {r['host_kind']} | {r['guest_lines']} | {r['reason']} |")
    lines.append("")
    lines.append("## 分類規則（本スクリプトの判定根拠）")
    lines.append("")
    lines.append("- `MISCLASS_CANDIDATE`: host stub 本体が `setReturn*` / log のみ(TRIVIAL) かつ no-stub 版の命令列が 8 行以上で、game 関数呼び出し 2 件以上または guest データ absolute 参照を持つ。")
    lines.append("- `LEGIT_STUB`: host stub が runtime / device API を扱う(IMPLEMENTED)、または guest 実体を持たない。")
    lines.append("- `UNDECIDED`: 上記に該当せず、追加の実行時確認が必要な項目。")
    lines.append("")
    lines.append("注: host stub の `IMPLEMENTED` は『実装がある』だけを意味し、PS2 本来の挙動と一致することは保証しない。")
    lines.append("特に `malloc*` / `rand` / `time` 系は host 側 static 状態を使うため、guest RAM 外へ状態が漏れる（決定論性・保存/復元への影響は別監査）。")
    report_path = out_prefix.with_name(out_prefix.name + "_report.txt")
    report_path.write_text("\n".join(lines) + "\n", encoding="utf-8")

    print(f"csv={csv_path}")
    print(f"report={report_path}")
    for kind, n in sorted(counts.items(), key=lambda kv: order.get(kv[0], 9)):
        print(f"verdict {kind}={n}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
