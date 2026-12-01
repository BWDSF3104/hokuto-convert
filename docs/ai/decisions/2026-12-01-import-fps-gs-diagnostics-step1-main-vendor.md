# FPS側 GS診断 Step1 の main crash vendor 反映

作成日: 2026-12-01

## 判断

`scratch/vendor_fps` 側の GS 変更のうち、クラッシュ調査に支障のない診断専用 Step1 だけを `scratch/vendor` の main crash vendor へ反映する。GS raster/page batching を変更する Step2 bounds/batching は反映しない。

## 根拠

- 実測差分:
  - `git diff --no-index --name-only "scratch/vendor/PS2Recomp/ps2xRuntime/src/lib" "scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib"`
  - 差は `src/lib/gs/gs_cpu_backend.cpp` だけだった。
- FPS remote gate 実測:
  - `fps_remote_gate_minimal_test_1` は `exit=0`, demo `host_avg=13.9`, state compare `DETERMINISTIC`, terminal `0x1fc4c0`。
  - `fps_remote_gate_diag_stop_only_off_2` は `exit=0` だが `last_pc=0x1fe6d0` 止まり、perf/state-hash なし。pure-unset の exit 1 を抑止するためには diagnostic stop 相当が必要である可能性が前进した。
- Step1 は `alone_reasons` / `z_modes` などの診断カウンタ追加で、dispatch / GS 本命挙動を変えない。

## 反映した内容

- `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_cpu_backend.cpp`
  - `aloneFrameDepthOverlap`, `aloneReadsFrame`, `aloneReadsDepth`, `aloneSelfAlias`
  - `zModeZteZero`, `zModeNoAccess`, `zModeReadOnly`, `zModeWriteOnly`, `zModeReadWrite`
  - `PS2X_GS_STATS=1` 時の `[gsstats] alone_reasons` / `[gsstats] z_modes` 出力
  - `QueuePrimitive` 内で page/frame/depth batching 条件を変えずに診断 attribution を局部変数へ分解
- `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`
  - GS stats 出力経路の既存診断へ `alone_reasons` / `z_modes` を追加

## 反映しない内容

- FPS側 `QueuePrimitive` の bounds-based batch 再構築、page/frame/depth 制御の本命変更。
- これらは `docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md` の visual/nonimpedance gate が完全に通過するまで main dispatch tree へ混入禁止。

## 検証状況

- 実施済み:
  - `main_gs_diag_build` exit `0`, elapsed `33秒`
  - log: `scratch/main_gs_diag_build.log`
  - exe: `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe`
  - exe: `57,108,480` bytes @ `2026-12-01 14:25:43`
  - warning: `LNK4006` / `LNK4088` 相当は既存 scratch 運用で許容していた範囲。
- 進行中:
  - `main_gs_diag_1_run` pid `10392`
  - env: `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_R004_DIAG_STOP=1`, `PS2X_STATE_HASH=100`, `PS2X_GUEST_HEAP_GUARD=0`, `PS2X_SCHED_DETERMINISTIC=1`, `PS2X_GS_STATS=1`
  - log: `scratch/main_gs_diag_1_run.log`
  - status: `scratch/main_gs_diag_1_run.status`
- 未確認:
  - 診断付き local main run の state deterministic 性。
  - `[gsstats] alone_reasons` / `z_modes` の実測値。
  - FPS側 Step2 統合可否。

## 関連

- `docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md`
- `docs/ai/reference/ps2-performance-baseline.md`
- `docs/ai/known-issues/KI-20261201-18-fps-remote-pure-unset-runner-exit-1.md`
