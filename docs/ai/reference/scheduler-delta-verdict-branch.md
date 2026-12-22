# scheduler delta 判定分岐（2026-12-23・投入前）

前提: `PS2X_SCHED_DELTA` は構造的コンテナ（`alarms`/`intcHandlers`/`dmacHandlers`/`invocationStackTops`）のみ delta エントリでゲートし、`threads`/`semaphores`/`eventFlags`/`readyQueues`/`deadlines`/`pendingInvocations` は常時キャプチャする（`scheduler-delta-draft.md`）。準備完了: `apply_scheduler_delta.py`・`check_scheduler_delta_anchors.py`（`ANCHOR_CHECK_PASS`）・`scheduler_delta_precheck.ps1`・profile `sched-delta-harness-114`／`sched-delta-harness-full-114`（`-SchedDelta` 配線済み）。

## 採用基準（効果天井 −1〜−3µs/save を踏まえる）

- 採用: harness delta/full（ON・OFF 両方）PASS・決定論 mismatch=0・battle 成立・**かつ** `save-breakdown`（ON）で `scheduler` us/save が投入前（`sub_001F7AD0` judge 世代の save-breakdown: 7/8µs/save・env 未設定測定）より **低下**していること。低下が測定不能（±1µs 以内）なら不採用（合格基準 (d)）。
- 不採用: harness/verify のいずれかが FAIL・決定論 mismatch ≠ 0・scheduler us/save が低下しない。→ 取り消し手順で復旧する。
- 既定化は別途ユーザー判断（暫定判断なし・投入時は既定 OFF のまま）。

## 実行コマンド列

```powershell
# 1. アンカー再確認（投入時点の nested HEAD で）
python docs/ai/tmp/check_scheduler_delta_anchors.py
#    -> ANCHOR_CHECK_PASS
# 2. 適用・precheck
python docs/ai/tmp/apply_scheduler_delta.py
pwsh -NoProfile -File docs/ai/tmp/scheduler_delta_precheck.ps1 -ExpectedAggregate <現行 live aggregate>
#    -> 生成物不変・変更は ps2xRuntime の 4 ファイルのみ
# 3. nested commit -> dev precheck -> judge（manifest 確認）
# 4. harness（ON・-SchedDelta）
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug sched_delta_harness_on -Profile sched-delta-harness-114 -Detached
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug sched_delta_harness_full_on -Profile sched-delta-harness-full-114 -Detached
# 5. harness（OFF・env 未設定）: rb-harness-114 / rb-harness-full-114
# 6. 2-seat verify（投入版 GeneratedHash を渡す verify ラッパー）
# 7. save-breakdown（ON）: save_breakdown_114.ps1 に PS2X_SCHED_DELTA=1 を追加したラッパーで投入
#    -> [save-prof] scheduler us/save を投入前と比較（analyze_save_prof.py）
```

## 取り消し手順

```powershell
# 適用 commit を revert し、dev precheck -> judge -> harness 両モードで再検証する。
git -C scratch/vendor_unified/PS2Recomp revert --no-edit <適用 commit>
#    -> save-breakdown（ON）で scheduler us/save が投入前水準に戻ることを確認し、
#       棄却理由を scheduler-delta-draft.md と task ファイルに記録する。
```

## 記録先

- 判定結果は task ファイルに §6.17x として記録し commit+push する。
- 採用／不採用のいずれでも、優先順位表（`depth-residual-candidate-priority.md` の #8）の状態を更新する。
