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

## r016 発見 run 結果（2026-12-04）

- `r016_jumpin_discover_run` exit0、elapsed 1時間20分11秒、log 1,397,901 bytes @03:46:26。r013 dump なし。
- `[jumpin-discover]` skip は 0 件。
- 最初の boundary: `[jumpin-discover:boundary] kind=IndirectCall target=0x1facc0 source=0x280f30 reason=not-jr-ra-nop-stub vblank=82664`。
- 形状: `target[0]=0x3e00008` (`jr $ra`) だが `target[4]=0x102d` (`daddu $v0,$zero,$zero`)。return-stub nop delay 条件外なので素通りしなかった。
- harvest は 0x1facc0 を `REGISTER_BLOCK_ENTRY`、range `0x1F8B30-0x1FAFF0`、confirmed_by_runtime_target=True、hits=1 と分類した。ファイル: `scratch/r004_candidates_r016_jumpin.txt` / 恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_1facc0.txt`、集約: `scratch/jumpin_discovery_candidates_r016.txt`。
- state compare: run18 と common `100..64000` で `DETERMINISTIC`、r015 と common `100..29600` で `DETERMINISTIC`。r016 は run18 no-progress wall を超えて 82600 まで進んだが、発見 env を使った candidate 採取 run であり、wall 前進の断定には使わない。
- 静的評価: 0x1facc0 は ELF code segment 内・part_008 `sub_001F8B30_0x1f8b30`（0x1f8b30-0x1faff0）内・4byte 境界。source 0x280f30 は `lw $v0,0xC($v0)` → `jalr $v0`（ra=0x280f38）で、target は `jr $ra` だが delay が `daddu $v0,$zero,$zero`。return-stub batch 対象 range 外かつ nop delay 条件外なので一括化対象外。単点 `REGISTER_BLOCK_ENTRY` 適用可否は「可」。dry-run は part_008 `+2 edits`、planned table 1、prototypes 0。本発見 run では適用しない。ただし後続ユーザー指示により 0x1facc0 だけ単点適用した。検証 run 結果はこの decision ではなく jump-in 候補表・タスク側で記録する。
