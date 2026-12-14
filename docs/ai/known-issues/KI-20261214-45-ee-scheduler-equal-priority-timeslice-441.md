# EE スケジューラ equal-priority time-slice 関連（upstream #441 / PR #473）— EE 正確性の別件

**Date**: 2026-12-14
**Status**: Open（EE 正確性の別件・mainline stall 根本原因調査から除外）

## 経緯

- single-mode freeze（wall）の root cause 調査中、user は 2026-12-13 に upstream issue #441（ICO room transition hang 系）/ PR #473（"EE scheduler: don't time-slice threads of equal priority"）の equal-priority time-slice 挙動を「必ず関連」と指示した。
- user が 2026-12-14 に当該指示を取り下げ: **#441 は同優先度 Ready peer を前提としており、現行 stall と前提が不一致** → 主線から外し、EE 正確性の別件として記録する。

## 現行 stall との前提不一致（検証済み・2026-12-13/14）

- 現行 stall（i90 stall-snapshot・task 追加26）: thread1 が単一最高優先度（pr=1）で Running spin、他 thread は semaphore Waiting / starve 状態であり、**同優先度の Ready peer は観測されない** → #441 の前提が成立しない。
- コード検証（scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp・行番号は 2026-12-14 時点）:
  - `hasReadyAtOrAbovePriority(int priority)`（:4038-4049）は ready queue を `[0..clamp(priority)]` で走査。pr=1 の場合 queue 0・1 がともに空 → false。
  - `checkpointDue`（:1677-1692）の time-slice 再スケジュールは上記が false のため発火しない。
  - `requestPreemptionIfHigher`（:3239-3251）は `readyThread.currentPriority < running->currentPriority`（数値小＝高優先）のときのみ preempt → 同優先度では preempt しない。
- 結論: **equal-priority time-slice 経路は現行 freeze に非関与**。現行 freeze の主因は thread1 の絶対優先 non-yielding polling spin（優先度反転・KI-20261204-25 と同一 pattern）。

## 残リスク（別調査のトリガー）

- 同優先度 Ready peer を伴うシナリオ（ICO room transition 系 hang など）が現れた場合、上記 time-slice 挙動（#441 / PR #473 関連）を候補として調査する。
- 本 KI は現行 mainline を block しない（stall の trigger 判別は b114_ctrl_run＝build/host 切り分けで進行中・追加26）。

## 証拠

- i90 stall-snapshot: `scratch/i90stall_inst1_err.log`（6521 freeze 窓 8 件・thread state / pr / Ready queue 観測）。
- 検証コード箇所: 上記 EeScheduler.cpp 行番号。
- user 指示（2026-12-14）: 「#441 は同優先度 Ready peer 前提で、現行 stall（th1 pr=1、他 sema Waiting、同優先度 Ready 未観測）とは前提不一致。EE 正確性の別件とし」。