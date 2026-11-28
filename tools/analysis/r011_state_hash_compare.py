"""run ログの [r011:state-hash] 行を突き合わせ、最初に分岐する vblank と成分を報告する。

usage:
  python tools/analysis/r011_state_hash_compare.py <run1.log> <run2.log> [run3.log ...]

期待（决定論性 D1/D2）: 全 run で vblank 番号・ram / ctx / sched ハッシュが完全一致すること。
一致しない場合、最初の分岐 vblank と、ram / ctx / sched のどれが先にズレたかを返す。
vblank 系列そのものが違う run（進行距離違い）は common 範囲だけ比較し、欠落を別枠で報告する。
"""

import re
import sys
from pathlib import Path

LINE_RE = re.compile(
    r"\[r011:state-hash\] vblank=(\d+) eeCycle=(\d+) heapEnd=0x([0-9a-fA-F]+) "
    r"ram=0x([0-9a-fA-F]+) ctx=0x([0-9a-fA-F]+) sched=0x([0-9a-fA-F]+)"
)


def load(path: Path):
    out = {}
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = LINE_RE.search(line)
        if not m:
            continue
        vb = int(m.group(1))
        out[vb] = {
            "eeCycle": int(m.group(2)),
            "heapEnd": m.group(3).lower(),
            "ram": m.group(4).lower(),
            "ctx": m.group(5).lower(),
            "sched": m.group(6).lower(),
        }
    return out


def main():
    if len(sys.argv) < 3:
        raise SystemExit("usage: r011_state_hash_compare.py <run1.log> <run2.log> [...]")
    runs = {Path(p).name: load(Path(p)) for p in sys.argv[1:]}
    for name, data in runs.items():
        print(f"run={name} hashes={len(data)} vblank_range={min(data) if data else '-'}..{max(data) if data else '-'}")

    common = set.intersection(*[set(d) for d in runs.values()]) if runs else set()
    print(f"common_vblanks={len(common)}")
    if not common:
        raise SystemExit("no shared vblank samples (run 間に対比可能な出力なし)")

    fields = ["eeCycle", "heapEnd", "ram", "ctx", "sched"]
    first = {}
    for vb in sorted(common):
        base = {f: [runs[n][vb][f] for n in runs].count(runs[list(runs)[0]][vb][f]) == len(runs) for f in fields}
        for f in fields:
            if not base[f] and f not in first:
                first[f] = vb

    identical = [f for f in fields if f not in first]
    print(f"identical_fields={identical}")
    for f, vb in sorted(first.items(), key=lambda kv: kv[1]):
        values = {n: runs[n][vb][f] for n in runs}
        print(f"FIRST_DIFF field={f} vblank={vb} values={values}")
        if f == "eeCycle":
            print("  解釈: scheduler cycle 自体が run 間でズレている（実行順/host 依存の分岐地点）")
        if f == "ram":
            print("  解釈: guest RAM 内容が分岐している（guest 状態そのものの非決定）")
        if f == "sched":
            print("  解釈: kernel 構造（thread/sema/evflag）が分岐している")

    print(f"verdict={'DETERMINISTIC' if not first else 'NON_DETERMINISTIC'} fields_first_diff={first}")


if __name__ == "__main__":
    main()
