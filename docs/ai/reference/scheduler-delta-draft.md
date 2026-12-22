# scheduler delta 化の設計（実装投入可能形・2026-12-23）

対象: remainder 内訳で 3 番目に大きい `scheduler`（fixed2 judge 実測 10µs/save・§6.135）。iop delta 判定後に投入する。`vuInterpreter` はバトル中 dirty 常時 true のため効果見込みなしと評価済み（`vu-interpreter-dirty-gate-draft.md`）。

## 構造的判定（ゲート対象の絞り込み）

`EeScheduler::saveState`（`EeScheduler.cpp` L662）はスカラー群（約 25 フィールド）＋ 8 コンテナをコピーする。コンテナの churn は次のとおり:

| コンテナ | バトル中の変化頻度 | ゲート |
|---|---|---|
| `threads` | 毎フレーム（コンテキスト・状態遷移） | 常時キャプチャ |
| `semaphores` / `eventFlags` | 頻繁 | 常時キャプチャ |
| `readyQueues`（128 キュー） | スレッド遷移のたび | 常時キャプチャ |
| `deadlines` / `pendingInvocations` | 毎フレーム | 常時キャプチャ |
| `alarms` | アラーム登録・解除時のみ | **dirty ゲート** |
| `intcHandlers` / `dmacHandlers` | ハンドラ登録・解除時のみ | **dirty ゲート** |
| `invocationStackTops` | invocation 実行時のみ | **dirty ゲート** |

ゲート対象は構造的コンテナ 4 件のみ。threads 等をゲートしても dirty が常時 true で発火しないため、実装しない（効果見積もりを過大にしないための絞り込み）。

## 差分案

1. **dirty フラグ**: `mutable bool` × 4（alarms／intc／dmac／invocationStackTops・初期値 true）。入口で立て、capture で消す過剰近似方式。
   - alarms: `setAlarm`、`cancelAlarm`、`reset`。
   - irq: `addIrqHandler`、`removeIrqHandler`、`setIrqHandlerEnabled`、`setIrqCauseEnabled`、`dispatchIrq`、`reset`。
   - invocationStackTops: `queueInvocation`、`invokeCurrent`、`invokeCurrentSequence`、private `acquireInvocationThread`、`reset`。
2. **skip 記録**: `EeSchedulerStateSnapshot` 末尾に `uint32_t deltaSkipMask = 0`（1=alarms・2=intcHandlers・4=dmacHandlers・8=invocationStackTops）を追加。delta エントリかつ `PS2X_SCHED_DELTA` ON かつ dirty でないコンテナはキャプチャせず、load 側は live を継承する（restore は skip bit のみスキップ・スカラー群と常時コンテナは常に復元）。
3. **ゲート**: 新 env `PS2X_SCHED_DELTA`（既定 OFF・presence 方式・`ps2_runtime.cpp` の cached static）。`saveStateRemainder` が `out.rdramDeltaEncoded && schedDeltaEnabled()` を `EeScheduler::saveState(out.scheduler, gateDelta)` へ伝播する。full/base は全保持。
4. **restore**: ゲート対象の restore ブロック実行後に該当 dirty フラグを立て直す（state が外部から置換されたため）。skip されたコンテナは live のまま・フラグも false のまま（次の capture で再度スキップしてよい）。

## 変更範囲（4 ファイル）

| ファイル | 変更内容 |
|---|---|
| `ps2xRuntime/include/ps2_runtime.h` | `EeSchedulerStateSnapshot::deltaSkipMask`（L778 末尾） |
| `ps2xRuntime/include/runtime/ee_scheduler.h` | dirty フラグ × 4（private・`m_readyQueues` 近く）・`saveState(EeSchedulerStateSnapshot &out, bool gateDelta = false) const` |
| `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` | 入口 dirty マーク・`saveState` のゲート／skip 記録・`loadState` の skip ガード・restore 後のフラグ再設定 |
| `ps2xRuntime/src/lib/ps2_runtime.cpp` | `schedDeltaEnabled()` cached static・`saveStateRemainder` のゲート伝播 |

生成物は変更しない。適用脚本: `docs/ai/tmp/apply_scheduler_delta.py`（未適用・投入時に実行）。precheck: `docs/ai/tmp/scheduler_delta_precheck.ps1`。**最終準備状態（2026-12-23）**: アンカー検証 `ANCHOR_CHECK_PASS`（`check_scheduler_delta_anchors.py`・欠陥 3 件修正済み）・適用脚本 `py_compile` PASS・harness profile `sched-delta-harness-114`／`-full-114` を .114 へ push 済み・`run_rb_harness_114.ps1` に `-SchedDelta` 配線済み（.114 配置＋SHA256 確認済み）。投入は 28daa0 判定後。

## precheck 一覧（実装投入前）

| # | precheck | 手段 | 合格基準 |
|---|---|---|---|
| 1 | 生成物不変 | `compute_aggregate.py` | 現行 aggregate（投入時点）と一致 |
| 2 | 変更範囲の限定 | `git -C scratch/vendor_unified/PS2Recomp diff --name-only HEAD` | 上記 4 ファイルのみ |
| 3 | dev precheck | `background_build.ps1 start` → `ninja_main_dev_noltcg.ps1 -Mode build` | exit 0 |
| 4 | env 既定 OFF | コードレビュー＋未設定時動作確認 | 現行挙動と bit 一致 |
| 5 | 専用 harness profile | `sched-delta-harness-114`／`-full-114`（`-SchedDelta`） | live へ `push_profile_patch` 済み |

## 検証条件（合格基準）

- dev precheck → judge（manifest 確認）→ harness delta/full（ON・`PS2X_SCHED_DELTA=1`）→ harness delta/full（OFF）→ 2-seat verify（battle 成立・決定論 mismatch=0・step 比較）→ `save-breakdown-114`（ON・`PS2X_REMAINDER_PROF` の `[rem-prof] FINAL` を収集）＋ `analyze_save_prof.py` で scheduler us/save の改善を確認。
- 効果が測定不能な場合は実装を進めない（`save-breakdown-design.md` の合格基準 (d)）。

## 準備状態（2026-12-23・投入前）

- `apply_scheduler_delta.py`・`check_scheduler_delta_anchors.py`（read-only・全アンカー x1）・`scheduler_delta_precheck.ps1`（生成物不変＋4 ファイル限定）・profile `sched-delta-harness-114`／`sched-delta-harness-full-114`（`-SchedDelta` 配線済み）まで準備完了。アンカー検証は nested HEAD `e69dd7d`（iop delta 既定 ON）でも再確認 PASS。
- 投入条件: iop delta 既定 ON 判定完了（nested HEAD 確定）＋ stage 2 投入キュー判定完了。適用は `apply_scheduler_delta.py` → `scheduler_delta_precheck.ps1` → nested commit → dev precheck → judge の順。最終確認（2026-12-23）: アンカー `ANCHOR_CHECK_PASS`・`scheduler_delta_precheck.ps1` パース OK・profile `sched-delta-harness-114`／`-full-114`・`-SchedDelta` 配線を確認済み。優先順位は `depth-residual-candidate-priority.md` の 8 番目（天井 −15µs）。

## 効果見積もり

- delta −1〜−3µs/save（構造的コンテナのみ・threads 等は常時キャプチャのため天井が低い）。depth 4 合計への寄与 −5〜−15µs。iop delta と stage 2 投入の後に優先度を再判定する。
