# jump-in 発見専用 run の設計と精査（2026-12-04）

**Status**: 実施設計（scratch 実装済み。フル runner link と発見 run は main run 終端後）
**Date**: 2026-12-04
**Scope**: `scratch/vendor` 側 runtime 診断のみ。候補適用・jump-in バッチ・dispatch 恒久規則の判断は本文書の対象外。

## 結論（先に）

未登録 return stub を 1 件ずつ採取 run で出す現行方式の代わりに、`PS2X_JUMPIN_DISCOVER=1` のとき `dispatchGuestBranch` の missing-function path で形状条件を満たす target だけを `ra` へ素通りし、その target を `[jumpin-discover]` として記録する。条件を満たさない miss に当たったら `[jumpin-discover:boundary]` を出して停止し、発見の境界を確定する。

精査の結果、主線 jump-in 候補が得ている `IndirectCall` / `DirectJump` 系統の branch miss は `dispatchGuestBranch -> reportMissingFunction` に集約されている。ただし「generated switch 内の label miss」そのものは、exact function table がnullptrで dispatch 側 miss にならない限り runtime 側の `[guest-branch:missing-target]` 経路ではない。したがって本 env の対象は「function table 未登録による branch miss」に限定する。switch label / register line の整合は既存 audit 側で扱う。

## 精査結果

### 1. branch miss の経路

実測対象: `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`

- `dispatchGuestBranch` は非 call 経路（`DirectJump` / `IndirectJump` 相当）で `hasFunction(targetPc)` が false のとき `reportMissingFunction` を呼ぶ。
- call 経路（`DirectCall` / `IndirectCall`）でも `hasFunction(targetPc)` false で `reportMissingFunction` を呼ぶ。
- 生成コードの inter-function branch は `runtime->dispatchGuestBranch(...)` を経由する。例として `ps2_recompiled_functions_part_014.cpp` の `JAL` / `JALR` / `JR $ra` 経路がある。
- `lookupFunction` の fallback lambda も `reportMissingFunction` を呼ぶが、主線 candidate loop が harvest している `[guest-branch:missing-target]` は dispatch / scheduler 側の報告である。

### 2. EeScheduler 側

`EeScheduler.cpp` のスレッド entry 失敗では `[EeScheduler:missing-target]` が出、`m_runtime.reportMissingFunction(..., debugName="EE scheduler")` も呼ばれる。本 env の方針では、スレッド entry 失敗を return stub 発見素通り対象にしない。`debugName == "EE scheduler"` では skip しない。

### 3. generated switch default

生成済み `ps2_recompiled_functions_part_*.cpp` には `switch (ctx->pc) { ... default: break; }` がある。この switch default は「exact table slot が見つかったが internal label がない」場合の C++ 制御フォールバックであり、`hasFunction(targetPc)` が true のため `reportMissingFunction` には入らない。したがって new runtime env で機械的に捕捉できない。

影響:
- 現在の jump-in candidate loop の証拠（`[guest-branch:missing-target]`）を再現する発見 run には十分。
- 未登録だが物理的に既に exact table slot がある内部住所、または generated switch label 欠落だけを拾う目的には不十分。その層は `audit_register_symbols.py` / apply 前 audit で検出する。
- 実装を generated guest コードへ深入りしない制約を維持するため、switch default への policy 追加は行わない。

### 4. 形状条件の妥当性

未登録 return stub 候補の形状は:
- target 命令語 `0x03E00008` = `jr $ra`
- target+4 命令語 `0x00000000` = delay slot nop
- target は code address
- target は 4 バイト境界
- `ra` は 0 でなく 4 バイト境界（bad return を避けるための追加安全条件）

`jr $ra` は delay slot nop 実行後に `ra` へ飛ぶため、発見専用 run では `ctx->pc = ra` へ素通りして等価に継続できる。ただしこれは jump-in table 適用ではなく診断専用である。発見 run の state 到達点は測定・到達点比較には使わない。

## 実装方針（scratch 側）

実装ファイル:
- `scratch/vendor/PS2Recomp/ps2xRuntime/include/ps2_log.h`
  - `PS2X_JUMPIN_DISCOVER`
  - `PS2X_JUMPIN_DISCOVER_MAX_VBLANK`（既定 100000）
  - `PS2X_JUMPIN_DISCOVER_MAX_SKIPS`（既定 10000）
- `scratch/vendor/PS2Recomp/ps2xRuntime/include/ps2_runtime.h`
  - private `tryJumpinDiscoverSkip(...)`
- `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`
  - `dispatchGuestBranch` の non-call / call missing-function path で `tryJumpinDiscoverSkip` を評価。
  - 条件一致: `ctx->pc = ra`、`[jumpin-discover]` log、dispatch 継続。
  - 条件不一致で発見 env 有効: 従来 missing-target report 後に `[jumpin-discover:boundary]` を出し `requestStop()`。
  - 発見 env 無効: 従来動作のまま。

対象外:
- `debugName == "EE scheduler"` の entry 失敗。
- `vendor_fps` 系統。生成済み guest コードの変更なし。

## 発見 run 手順

env は full env 採取 form に発見 env を加える。DIAG_STOP は入れない。

```text
PS2X_CALLBACK_STACK_DIAG=1
PS2X_GUEST_HEAP_GUARD=0
PS2X_SCHED_DETERMINISTIC=1
PS2X_STATE_HASH=100
PS2X_R013_STALL_DUMP=1
PS2X_R013_STALL_SAMPLES=20
PS2X_R013_STALL_SAMPLE_TICKS=120
PS2X_R013_DUMP_DIR=scratch/r016_jumpin_discover_dump
PS2X_JUMPIN_DISCOVER=1
PS2X_JUMPIN_DISCOVER_MAX_VBLANK=100000
PS2X_JUMPIN_DISCOVER_MAX_SKIPS=10000
```

local main runner が空いた時点で 1 本だけ起動する。現行 main fullenv run を止めない。

集約:
- `[jumpin-discover]` を target 単位で unique 化し、target / source site / ra / kind / vblank / hits を task 文書または candidate 状態表へ記録する。
- `[jumpin-discover:boundary]` は発見境界として最後に止まった miss と理由を記録する。
- 発見 run の `meta.txt` / state hash 到達点は jump-in 前進比較には使わない。候補の実際の適用・検証は従来の単点サイクルまたは return stub batch 承認枠組みで行う。

## 制限

- 発見 run は `jr $ra` return stub だけを通すため、非 return stub の未登録 target では境界停止する。
- 素通りした return stub が意味上安全かは静的形状のみで判定する。実行時の副作用（ra の bad 値、非 code return）は ra の 4 バイト境界と 0 以外で下限 guarding するが、guest 意味解析ではない。
- 発見 run で到達状態が従来の測定 run と異なる可能性がある。したがって候補 list の発見には使えるが、FPS・wall・state 前進判定には使わない。

## 次手順

1. 現在の `r015_sema_diag2_run` 終端を待ち、main runner を空ける。
2. `r016_jumpin_discover_build` を ninja dev LTO OFF で増分 build する。
3. 上記 env で `r016_jumpin_discover_run` を 1 本起動する。
4. `[jumpin-discover]` 集計スクリプトで候補一覧を生成し、task / candidate 状態表へ記録する。
5. 候補の適用は行わず、従来の単点サイクル／batch 承認判断材料として保持する。
