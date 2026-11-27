# KI-20261127-16: R004 run65 で STATUS_STACK_OVERFLOW

## 状態

Resolved（scratch stack-size workaround）

## 観測

- run65 runner `r004_gen_diag23_run65` は `exit:-1073741571` (`0xC00000FD`, STATUS_STACK_OVERFLOW) で終了した。
- 集計: `scratch\r004_gen_diag23_run65_summary.txt`。`max_tick=2280`, `dispatch_entries=64`, `scheduler_missing_targets=0`, `alloc_fails=0`, `heap_guards=0`。
- 最後の tick: `tick=2280 pc=0x1027a8 ra=0x297d98 sp=0x1feffd0 gp=0x304070 dispfb1=0x80000001400 display1=0x1dd9ff0182427c activeThreads=4 dma=1262 gif=1262 gsw=0 vif=0`。
- ログ末尾は `[dispatch:watch-call] target=0x292250 source=0x298034 ... trace=...0x297fe0 -> 0x1201b0 -> 0x297fe0 -> 0x1201b0...` が繰り返される。
- run66 runner `r004_gen_diag24_run66` は dynamic entry 追加をやめ、`dispatchGuestBranch` の call depth 診断 `[r004:dispatch-depth]` だけを追加して実行したが、同じ `exit:-1073741571` (`0xC00000FD`, STATUS_STACK_OVERFLOW) で終了した。
- run66 集計: `scratch\r004_gen_diag24_run66_summary.txt`。`max_tick=2280`, `dispatch_entries=64`, `scheduler_missing_targets=0`, `alloc_fails=0`, `heap_guards=0`。background_build の progress 通知は `2400` を示したが、ログ上の最終 tick は `2280` だった。
- run66 では `[r004:dispatch-depth]` が 1 件も出なかった。`[r004:scheduler-exec]` も出なかった。
- run66 last tick: `tick=2280 pc=0x27e7f8 ra=0x27e7f8 sp=0x1feff90 gp=0x304070 dispfb1=0x80000001400 display1=0x1dd9ff0182427c activeThreads=4 dma=1269 gif=1269 gsw=0 vif=0`。
- run66 ログ末尾は `[dispatch:watch-call] target=0x292250 source=0x298034 ... sp=0x1fdbfd0 savedRaAddr=0x1fdbf80 a0=0x5 s0=0x6 trace=...0x29a6b0...0x297fe0 -> 0x1201b0 -> 0x1027c0 -> 0x102790` の反復で、missing target は 0 件。

## 暫定解釈

- dynamic entry 未登録による scheduler dormant は解消し、request/object lookup / display state 経路が進行した。
- ただし `sub_00297FE0` / `sub_00292250` 付近の display/controller loop で C++ スタックが溢れている。run66 の `dispatchGuestBranch` depth 診断が `[r004:dispatch-depth]` を出さなかったため、単純な guest nested call depth が 32 以上である可能性は低い。
- 残る原因候補は、(a) dispatch depth が 32 未満でも generated function / runtime helper の C++ スタックフレームが大きい、(b) scheduler が registered `context.pc` を直接実行する経路が dispatch-depth 診断の外で深い、(c) `dispatch:watch-call` 診断を含む logging 経路がスタック使用を増やしている、のいずれか。
- `sub_001201B0` 自体は `jr $ra` 前に global を読むだけなので、単独の再帰原因とは断定できない。`sub_00297FE0` が `func_1201B0`, `func_1027C0`, `func_102790`, `func_292250` を順に呼ぶ経路で nested call が増えている可能性は run66 では確認できなかった。

## 次の検証候補

1. run67 では dynamic entry 追加をやめ、scratch の `ps2EntryRunner` に MSVC `/STACK:16777216` を追加して C++ スタックサイズだけを上げる。ビルド完了後、`docs\ai\tmp\r004_pe_stack_reserve.py` で成果物 PE header を確認し、`SizeOfStackReserve=0x1000000` (`16777216`) を確認済み。runner `r004_gen_diag25_run67` を起動した。これが stack overflow を回避するなら、原因は frame size / depth の合計であり、タイトル画面経路を先に進める暫定 workaround として使える。
2. run67 でも同じ tick 付近で `STATUS_STACK_OVERFLOW` が出るなら、run68 で `dispatchGuestBranch` と `dispatch:watch-call` に stack address probe を追加し、実際の C++ スタック使用量と最大 depth を計測する。
3. run68 の代替として `dispatch:watch-call` の `0x292250` 診断を一時停止し、診断出力自体が進行を歪めていないか確認する。
4. asset wrapper 誤分類実験は本 issue の原因が display loop stack overflow と混線するため、stack overflow 診断後に単独 diff として適用する。

## run67 結果

- run67 `r004_gen_diag25_run67` は `/STACK:16777216` のみを追加した scratch build で実行し、`STATUS_STACK_OVERFLOW` を再現しなかった。
- 集計: `scratch\r004_gen_diag25_run67_summary.txt`。`max_tick=32640`, `dispatch_entries=64`, `scheduler_missing_targets=1`, `alloc_fails=0`, `heap_guards=0`。
- 進行: `dma=3772`, `gif=3772`, `activeThreads=4`, `dispfb1=0x80000001400`, `display1=0x1dd9ff0182427c` まで到達。run65/run66 の `max_tick=2280` から大きく前進した。
- 新しい missing target: `pc=0x15db30`, `branch_pc=0x283e38`, `ra=0x283ea4`。これは `sub_0015DB10` 内の別 block 入口で、`func_283BF0` を呼ぶ経路。次 run68 では `0x15db30` を dynamic entry 登録する。
- 暫定結論: 原因の完全な frame size 解析は未実施だが、runner の C++ スタックサイズ不足が run65/run66 の直接の停止要因だった。scratch では 16MB stack で display/controller loop を通過できる。mainline 統合は別途判断。

## 関連

- `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md` run65 集計
- `scratch\r004_gen_diag23_run65.log`
- `scratch\r004_gen_diag23_run65_summary.txt`
- `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
