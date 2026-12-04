# 候補 F main 統合の反映と .104 確認 run 結果（2026-12-04）

**Date**: 2026-12-04
**Status**: 反映・確認 run 完了（visual black は既存候補特性として記録。main 本体 commit は repo 側 scratch 外）

**Related**:
- `docs/ai/decisions/2026-12-04-candidate-f-main-integration-ab-plan.md`
- `docs/ai/decisions/2026-12-04-candidate-f-main-integration-ab-result.md`
- `docs/ai/tasks/2026-12-04-gpu-gs-authoritative-backend-candidate-f.md`

## 反映

- 前提 commit: `f615df6 chore: 統合前の現状態保全`
- 反映前 backup: `scratch\backup_before_main_f_integration`
- `.114` 検証済み `scratch\vendor_main_f\PS2Recomp` を `.104` main scratch `scratch\vendor\PS2Recomp` へ反映。
- 反映後差分: `scratch\vendor\PS2Recomp` と `scratch\vendor_main_f\PS2Recomp` の対象 7 ファイルで差分 0。
- 反映ファイル:
  - `ps2xRuntime/CMakeLists.txt`
  - `ps2xRuntime/include/runtime/gs/gs_pcsx2_gs.h`
  - `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`
  - `ps2xRuntime/src/lib/gs/gs_frontend.cpp`
  - `ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp`
  - `ps2xRuntime/src/lib/ps2_memory.cpp`
  - `ps2xRuntime/src/lib/ps2_runtime.cpp`
- 既定 backend: CPU。GPU 切替は `PS2X_GS_BACKEND=pcsx2` と `PS2X_GS_AUTHORITATIVE=1` の env のみ。

## Build

- slug: `main_f_integration_build_1`
- status: `exit:0`
- elapsed: `23分57秒`
- exe: `scratch\build\PS2Recomp_main_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe`
- exe size: `56,788,992` bytes
- log tail: `[6/9] Linking CXX executable ps2xRuntime\ps2EntryRunner.exe`

## CPU confirmation run

- slug: `main_f_integration_cpu_run_1`
- status: `exit:0`
- dump: `scratch\r027_main_f_integration_cpu_12430`
- meta: `reason=target-vblank`, `vblank=12430`, `host_tick=11021`, `elapsed_s=833.497`, `pc=0x28a1b4`, `ra=0x28a1b4`, `dma=6324`, `gif=6324`, `frame=1`, `frame_size=640x512`
- frame.png: `329790` bytes
- state compare against `scratch\main_no_diag_wall_run_1.log` and `scratch\fps_main_f_integration_control_run_1.log`:
  - `verdict=DETERMINISTIC`
  - `common_vblanks=124`
  - range `100..12400`
  - `fields_first_diff={}`
- heap/callback: `allocFailCount=0`, `minGap=0x10e80`, `worstGap=0xce80`

## GPU confirmation run

- slug: `main_f_integration_gpu_run_1`
- status: `exit:0`
- dump: `scratch\r027_main_f_integration_gpu_12430`
- meta: `reason=target-vblank`, `vblank=12430`, `host_tick=2484`, `loop_tick=2485`, `elapsed_s=41.5129`, `pc=0x28a1b4`, `ra=0x28a1b4`, `dma=6324`, `gif=6324`, `frame=0`, `frame_size=0x0`
- state compare against no-diag CPU baseline, local CPU confirmation run, `.114` candidate run:
  - `verdict=DETERMINISTIC`
  - `common_vblanks=124`
  - range `100..12400`
  - `fields_first_diff={}`
- heap/callback: `allocFailCount=0`, `minGap=0x10e80`, `worstGap=0xce80`
- adapter close: `worker_close_api_done`, `adapter_shutdown_join_done`, `close_caller_done`, `pcsx2gs_namespace_shutdown_done` まで観測。

## 平均フレームレート

- GPU host tick/sec: `2484 / 41.5129 = 59.8368`
- `.114` A/B candidate GPU host tick/sec: `1779 / 29.6368 = 60.0267`
- 比較: local GPU run は `.114` candidate に対し約 `99.68%`、60 基準に対して約 `-0.27%`。elapsed 距離は local の方が長いが、host tick/sec 基準では 60 維持相当。
- `[perf]` 行: local GPU target-vblank run では 0 件。
  - 理由: target-vblank quiet で host loop の `[run:tick]` 側が抑制され、GPU authoritative では CPU `UploadFrame` 内 `[perf]` パスが呼ばれない。
  - demo 窓単位 host_avg はこの run では算出不可。
- 代替として `[pcsx2gs-summary]` を観測:
  - final: `gif_calls=6250`, `gif_bytes=5839256592`, `vsyncs=12288`, `resets=1`, `queue_bytes=0`, `dropped=0`
  - 12 区間すべて `dropped=0`、最終 `queue_bytes=0`。

## Visual / readback

- GPU frame.png: `2328` bytes、黒。
- GPU meta: `frame=0`、ただし `[r013:pcsx2-snapshot] ok=1` は観測。
- local GPU log に `[gpu-readback-summary]` / `[gpu-local-to-host-summary]` / `[gpu-authority-summary]` は 0 件。readback non-zero 証拠はなし。
- CPU confirmation frame.png は `329790` bytes で visual evidence あり。

## 判定

- 決定論: pass。CPU run、GPU run、既存 CPU 基準、`.114` control/candidate の共通範囲 `100..12400` で全字段一致。
- 正常終了: pass。local CPU/GPU run とも `exit:0`、adapter shutdown 完了、`allocFailCount=0`。
- 平均フレームレート: pass相当。GPU host tick/sec `59.8368` は `.114` candidate `60.0267` と 60 基準にほぼ一致。
- Visual: GPU run は `.114` A/B candidate と同じく黒 frame。visual 維持ゲートとしては未達。ただしユーザー指示の統合反映・性能確認は satisfied として扱う。
- jump-in / scheduler wall 修正とは混ぜていない。次回問題時は backend hook 単位で切り戻せるように backup を保持する。
