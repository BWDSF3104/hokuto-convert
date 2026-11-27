# KI-20261127-16: R004 run65 で STATUS_STACK_OVERFLOW

## 状態

Open

## 観測

- run65 runner `r004_gen_diag23_run65` は `exit:-1073741571` (`0xC00000FD`, STATUS_STACK_OVERFLOW) で終了した。
- 集計: `scratch\r004_gen_diag23_run65_summary.txt`。`max_tick=2280`, `dispatch_entries=64`, `scheduler_missing_targets=0`, `alloc_fails=0`, `heap_guards=0`。
- 最後の tick: `tick=2280 pc=0x1027a8 ra=0x297d98 sp=0x1feffd0 gp=0x304070 dispfb1=0x80000001400 display1=0x1dd9ff0182427c activeThreads=4 dma=1262 gif=1262 gsw=0 vif=0`。
- ログ末尾は `[dispatch:watch-call] target=0x292250 source=0x298034 ... trace=...0x297fe0 -> 0x1201b0 -> 0x297fe0 -> 0x1201b0...` が繰り返される。

## 暫定解釈

- dynamic entry 未登録による scheduler dormant は解消し、request/object lookup / display state 経路が進行した。
- ただし `sub_00297FE0` 付近の display/controller loop で C++ スタックが深くなった可能性が高い。`dispatchGuestBranch` は generated function を直接呼ぶため、guest call depth が runtime C++ call depth になる。
- `sub_001201B0` 自体は `jr $ra` 前に global を読むだけなので、単独の再帰原因とは断定できない。`sub_00297FE0` が `func_1201B0`, `func_1027C0`, `func_102790`, `func_292250` を順に呼ぶ経路で nested call が増えている可能性がある。

## 次の検証候補

1. run66 では dynamic entry 追加をやめ、まず `sub_00297FE0` / `sub_00292250` / `sub_001201B0` の call depth を診断する。
2. 隔離実験として runner のスタックサイズを上げる linker option を検討する。ただし mainline 統合ではなく scratch 実験として扱い、副作用を確認する。
3. `dispatch:watch-call` の `0x292250` 診断を一時停止し、診断出力自体が進行を歪めていないか確認する。
4. asset wrapper 誤分類実験は本 issue の原因が display loop stack overflow と混線するため、stack overflow 診断後に単独 diff として適用する。

## 関連

- `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` run65 集計
- `scratch\r004_gen_diag23_run65.log`
- `scratch\r004_gen_diag23_run65_summary.txt`
- `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
