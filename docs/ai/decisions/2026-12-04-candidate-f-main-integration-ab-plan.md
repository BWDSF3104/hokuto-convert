# 候補 F main 統合ゲート A/B remote 実験計画（2026-12-04）

**Date**: 2026-12-04
**Status**: 進行（.114 remote 実験。main 本体統合・commit は行わない）
**Related**:
- `docs/ai/decisions/2026-12-04-gpu-candidate-f-stage1-pass-main-integration-gate.md`
- `docs/ai/decisions/2026-12-04-fps-investigation-closeout-report.md`
- `docs/ai/tasks/2026-12-04-gpu-gs-authoritative-backend-candidate-f.md`

## 目的

候補 F の backend hook だけ main ツリーへ移植し、CPU backend control と GPU backend candidate を同一 main dispatch tree で比較する。ゲート条件:

1. 同一 main dispatch tree、同一候補状態。
2. backend 切替は env のみ。既定は CPU backend。
3. main 側正規 flavor の LTO OFF / ninja で control と candidate を別 build dir へビルド。
4. run-only 計測で共通 vblank `100..12430` まで state hash 軌跡を比較。
5. clean exit、host_tick/sec、frame visual を記録。
6. 不合格時は backend hook 単位で戻し、main 本体へ混ぜない。

## .114 側作業範囲

- `.104` main scratch `scratch\vendor\PS2Recomp` には変更を加えない。
- 実験用コピー:
  - local staging: `scratch\vendor_main_f\PS2Recomp`
  - remote: `\\192.168.2.114\Build\HokutoConvert\scratch\vendor_main_f\PS2Recomp`
- remote profiles backup: `\\192.168.2.114\Build\relay\profiles.json.bak-20261204-main-f-integration`

## 移植した backend hook

差分正本は `scratch\vendor_fps` の candidate F 実装。

追加・移植ファイル:
- `ps2xRuntime/include/runtime/gs/gs_pcsx2_gs.h`
- `ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp`
- `ps2xRuntime/CMakeLists.txt`: `gs_pcsx2_backend.cpp` 追加、Windows `user32` / `gdi32` link
- `ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`: `pcsx2gs::reset()` と VBlankStart の `pcsx2gs::vsync(gs)` 供給
- `ps2xRuntime/src/lib/ps2_memory.cpp`: `submitGifPacket()` / masked PATH3 emit の raw GIF supply、native GIF shortcut disable、readback diagnostic
- `ps2xRuntime/src/lib/ps2_runtime.cpp`: backend selection、host presentation suppression、PCSX2 snapshot fallback、PCSX2 shutdown
- `ps2xRuntime/src/lib/gs/gs_frontend.cpp`: raw tap / authority readback diagnostics

main 側 RPC target diagnostic active block は backend hook と混在させないため、実験コピーでは `false` 化して無効化した。壁診断側 `.104` には影響しない。

## Remote profiles

Build profiles:
- `fps-main-f-integration-control-build`
  - source: `scratch\vendor_main_f\PS2Recomp`
  - build dir: `scratch\build\PS2Recomp_main_f_cpu`
- `fps-main-f-integration-candidate-build`
  - source: `scratch\vendor_main_f\PS2Recomp`
  - build dir: `scratch\build\PS2Recomp_main_f_gpu`

Run-only profiles:
- `fps-main-f-integration-control-run-only-12430`
- `fps-main-f-integration-candidate-run-only-12430`

Build flavor:
- main 側 ninja / LTO OFF / `PS2X_ENABLE_LTO=OFF`
- remote 安定のため `PS2X_RUNNER_UNITY_BUILD_BATCH_SIZE=16`
- control と candidate で同一 source copy、同一 build flags を使う。

## Run env

共通:
- `PS2X_CALLBACK_STACK_DIAG=1`
- `PS2X_R004_DIAG_STOP=1`
- `PS2X_STATE_HASH=100`
- `PS2X_GUEST_HEAP_GUARD=0`
- `PS2X_SCHED_DETERMINISTIC=1`
- `PS2X_PERF_LOG=1`
- `PS2X_GPU_READBACK_DIAG=1`
- `PS2X_R013_TARGET_VBLANK=12430`
- `PS2X_R013_STALL_SAMPLE_TICKS=1`

candidate のみ:
- `PS2X_GS_BACKEND=pcsx2`
- `PS2X_GS_AUTHORITATIVE=1`
- `PS2X_PCSX2GS_DLL=scratch\build\pcsx2gs\Release\pcsx2gs.dll`
- `PS2X_PCSX2GS_RESOURCES=scratch\vendor_fps\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources`
- `PS2X_PCSX2GS_CACHE=scratch\pcsx2gs_cache`
- `PS2X_PCSX2GS_SCALE=1`
- `PS2X_PCSX2GS_VSYNC=0`

## 実施順

1. `.114` 側 control build: `fps_main_f_integration_control_build_1`
2. control build 完了後 candidate build: `fps_main_f_integration_candidate_build_1`
3. 両 build 完了後 run-only control / candidate を投入。
4. remote dump と log から以下を比較:
   - `python tools/analysis/r011_state_hash_compare.py`
   - `meta.txt` の `vblank`, `host_tick`, `elapsed_s`, `frame=...`
   - `frame.png`
   - exit code
   - `[gpu-authority-summary]`, `[gpu-readback-summary]`, `[gpu-local-to-host-summary]` があれば readback risk

## 判断出力

- 合格: state compare `DETERMINISTIC`, clean exit, candidate host_tick が wall 12430 まで candidate F 相当、visual 維持、readback non-zero なし。
- 不合格: backend hook 単位で revert 候補を列挙し、main 本体へは反映しない。`.104` 主線 RPC 診断 run とは切り離す。
