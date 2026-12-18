"""run ログの [r011:state-hash] 行を突き合わせ、最初に分岐する vblank と成分を報告する。

usage:
  python tools/analysis/r011_state_hash_compare.py [--exclude f1,f2,...] <run1.log> <run2.log> [run3.log ...]

--exclude: verdict（DETERMINISTIC）から除外する field 名（comma-separated・EXCLUDED_DIFF として
  透明性のため報告はする）。C-a inertness ゲート（設計 §7・2026-12-18 修正）は --exclude sched を使う:
  top-level sched は host 側 scheduler の過渡 fingerprint（save/restore 対象でない・per-exe 決定論的
  stage ずれ）で、guest inertness は guest 可視フィールド＋parts_* だけで判定する。

期待（决定論性 D1/D2）: 全 run で vblank 番号・ram / ctx / sched ハッシュが完全一致すること。
一致しない場合、最初の分岐 vblank と、ram / ctx / sched のどれが先にズレたかを返す。
vblank 系列そのものが違う run（進行距離違い）は common 範囲だけ比較し、欠落を別枠で報告する。

注意: 現行 tool は basename を run key にする。異なるフォルダの同名 run.log を直接渡すと、
比較対象が dict 内で上書きされ誤判定することがある。remote relay 由来の run.log を比較するときは、
まず scratch 配下へ一意名へコピーしてから実行する。例:
  scratch/fps_v3_pure_speed_control_1.log
  scratch/fps_full_rebase_gate_2.log
  scratch/main_capture_fullenv_10_run.log
"""

import re
import sys
from pathlib import Path

LINE_RE = re.compile(
    r"\[r011:state-hash\] vblank=(\d+) eeCycle=(\d+) heapEnd=0x([0-9a-fA-F]+) "
    r"ram=0x([0-9a-fA-F]+) ctx=0x([0-9a-fA-F]+) sched=0x([0-9a-fA-F]+)"
    r"(?: rng=0x([0-9a-fA-F]+))?"  # §14.3: rng added to the periodic hash (optional for old logs)
)
PARTS_RE = re.compile(r"\[r011:state-parts\] vblank=(\d+) (.*)$")
HEX_FIELD_RE = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)=0x([0-9a-fA-F]+)")


def load(path: Path):
    out = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = LINE_RE.search(line)
        if m:
            vb = int(m.group(1))
            entry = out.setdefault(vb, {})
            entry["eeCycle"] = int(m.group(2))
            entry["heapEnd"] = m.group(3).lower()
            entry["ram"] = m.group(4).lower()
            entry["ctx"] = m.group(5).lower()
            entry["sched"] = m.group(6).lower()
            if m.group(7):
                entry["rng"] = m.group(7).lower()
            continue

        m = PARTS_RE.search(line)
        if m:
            vb = int(m.group(1))
            entry = out.setdefault(vb, {})
            for name, value in HEX_FIELD_RE.findall(m.group(2)):
                entry[f"parts_{name.lower()}"] = value.lower()
    return out


def main():
    args = sys.argv[1:]
    exclude = set()
    if "--exclude" in args:
        i = args.index("--exclude")
        if i + 1 >= len(args):
            raise SystemExit("--exclude requires a comma-separated field list")
        exclude = {f.strip().lower() for f in args[i + 1].split(",") if f.strip()}
        args = args[:i] + args[i + 2:]
    if len(args) < 2:
        raise SystemExit("usage: r011_state_hash_compare.py [--exclude f1,f2] <run1.log> <run2.log> [...]")
    runs = {Path(p).name: load(Path(p)) for p in args}
    for name, data in runs.items():
        print(f"run={name} hashes={len(data)} vblank_range={min(data) if data else '-'}..{max(data) if data else '-'}")

    common = set.intersection(*[set(d) for d in runs.values()]) if runs else set()
    print(f"common_vblanks={len(common)}")
    if not common:
        raise SystemExit("no shared vblank samples (run 間に対比可能な出力なし)")

    first = {}
    identical = set()
    excluded_diff = {}
    for vb in sorted(common):
        candidates = set()
        for data in runs.values():
            candidates.update(data[vb].keys())
        fields = sorted(f for f in candidates if all(f in data[vb] for data in runs.values()))
        for f in fields:
            values = [data[vb][f] for data in runs.values()]
            is_same = len(set(values)) == 1
            if f in exclude:
                if not is_same and f not in excluded_diff:
                    excluded_diff[f] = vb
                continue
            if is_same:
                identical.add(f)
            elif f not in first:
                first[f] = vb

    identical = sorted(identical - set(first))
    print(f"identical_fields={identical}")
    if exclude:
        print(f"excluded_fields={sorted(exclude)}")
    if excluded_diff:
        print(f"EXCLUDED_DIFF (not counted in verdict) {excluded_diff}")
    for f, vb in sorted(first.items(), key=lambda kv: kv[1]):
        values = {name: data[vb][f] for name, data in runs.items()}
        print(f"FIRST_DIFF field={f} vblank={vb} values={values}")
        if f == "eeCycle":
            print("  解釈: scheduler cycle 自体が run 間でズレている（実行順/host 依存の分岐地点）")
        if f in ("ram", "parts_ram"):
            print("  解釈: guest RAM 内容が分岐している（guest 状態そのものの非決定）")
        if f == "ctx":
            print("  解釈: 旧 format の low32 PC/GPR 状態が分岐している")
        if f == "sched":
            print("  解釈: 旧 format の raw kernel snapshot が分岐している")
        if f == "parts_cpu":
            print("  解釈: CPU full context が分岐している")
        if f == "parts_gpr128":
            print("  解釈: 128-bit GPR 状態が分岐している")
        if f == "parts_cop0":
            print("  解釈: COP0 状態が分岐している")
        if f == "parts_cop1":
            print("  解釈: COP1/FPU 状態が分岐している")
        if f == "parts_cop2":
            print("  解釈: COP2 register が分岐している")
        if f == "parts_vu0":
            print("  解釈: VU0 macro-mode 状態が分岐している")
        if f == "parts_delay":
            print("  解釈: delay slot / branch_pc 状態が分岐している")
        if f == "parts_sched":
            print("  解釈: scheduler core/thread/sema/evflag/alarm が分岐している")
        if f == "parts_ready":
            print("  解釈: ready queue の priority/size/thread id 列が分岐している")
        if f == "parts_pending":
            print("  解釈: pending invocation queue が分岐している")
        if f == "parts_alarm":
            print("  解釈: alarm registry が分岐している")
        if f == "parts_deadline":
            print("  解釈: scheduler deadline/event queue が分岐している")
        if f in ("rng", "parts_rng"):
            print("  解釈: guest RNG（g_newlibRandNext・host static）が分岐している")
        if f == "parts_tctx":
            print("  解釈: thread 別 full CPU context（HI/LO/COP/FPU 含む）が分岐している")
        if f == "parts_sextra":
            print("  解釈: scheduler 残部（sequences/IRQ handler/vsync アドレス/GS callback）が分岐している")
        if f in ("parts_save", "parts_saveiopgs", "parts_savememregs", "parts_savevucode",
                 "parts_saveheap", "parts_savetr", "parts_savesub"):
            print("  解釈: save 対象フルカバーハッシュ（memBlocks/memRegs/vuAndCode/heap/transient/subsystem・§14.3）が分岐している")

    print(f"verdict={'DETERMINISTIC' if not first else 'NON_DETERMINISTIC'} fields_first_diff={first}")


if __name__ == "__main__":
    main()
