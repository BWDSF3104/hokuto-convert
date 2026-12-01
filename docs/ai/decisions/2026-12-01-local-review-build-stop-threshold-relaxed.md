# Local Review build 停止条件の緩和

**Date**: 2026-12-01
**Status**: 採用
**Supersedes**: `docs/ai/decisions/2026-12-01-review-local-build-memory-not-bottleneck.md` の local stop / `.114` 移行条件

## 背景
- 2026-12-01 の local Review stub build では `FreePhysicalMemory = 1078 MB` だけを目安に local build を停止し、remote Review build へ移行した。
- local machine 実測は Total Physical Memory 約 64 GB、停止後の FreePhysical 約 4.4 GB だった。
- `FreePhysicalMemory < 2 GB` を単独停止条件にすると、VS Code / node / 他プロセスがメモリを使っている普段環境では、レビュービルドだけでなく多くの local build がほぼ常に停止候補になってしまう。

## 判断
- `FreePhysicalMemory < 2 GB` 単独では local build 停止理由にしない。これは観測値として扱い、停止には複合証拠を必要とする。
- local build を停止して remote 移行を検討するのは、次のうち 2 項目以上が同時に成立したときだけにする。

| 観測 | 停止候補の重み |
|---|---|
| obj / link 出力が 5 分以上更新されず、build log も同じ場所で停滞 | 必須寄与。unity/giant TU では一時的停滞が起こりうるため、単独では停止しない |
| `cl` / `link` の Private Memory が 8 GB 超 | 強 |
| `FreePhysicalMemory` が 1 GB 未満の状態が 2 分以上継続 | 中 |
| disk write 停滞、page file 逼迫、compiler の C1001 / C1060 / abort / OOM 相当 | 単独でも停止理由可 |
| build dir の成果物が更新されないのに CPU/GPU が idle ではなく待ち状態 | 補助証拠 |

- 明示的な compiler OOM / abort / fatal resource failure が出た場合は、上記複合条件を待たずに停止してよい。
- `cl private > 12 GB`、または同一 TU が何度も C1001/C1060 を返す場合は、remote migration 候補。

## 現行 run への適用
- すでに投入済みの `review_ghidra_rebuild_remote_1` を duplicated local build で置き換えない。
- local Review build は、remote review 完了後、または local build 再実験が必要と明示された場合に限り、上記緩和条件で監視する。
- local FPS runner は引き続き禁止。Review candidate runner は local 側で実行可だが、remote build 完了と local memory 実測後に判断する。
