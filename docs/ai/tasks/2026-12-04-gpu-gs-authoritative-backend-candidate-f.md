# GPU GS authoritative backend candidate F 実装

**Status**: 進行中（adapter skeleton実装、remote compile投入済み、DLL staging未解決）
**Date**: 2026-12-04
**Next Action**: remote compile確認 → PCSX2GS DLL/resources staging → control/candidate gate → 60 perf判断

## 意図 / 背景

- ユーザー判断: GPU authoritative GS backend candidate F を実施し、perf window で `host_avg 60` を張りたい。
- その26 の `+10%` 打ち切りより、60 到達を FPS 改善の成否ラインとして優先する。
- 主線 jump-in 単点サイクルは止めず、FPS 線 `.114 remote` / `scratch/vendor_fps` だけで candidate F を評価する。
- 起点: その19 の CPU/GPU backend 切替案、Fixer clone の `pcsx2gs_api.h`、gate3/gate4 の readback/local-to-host/StoreImage 0 実測。

## 調査結果 / 変更内容

- 設計 decision: `docs/ai/decisions/2026-12-04-gpu-gs-authoritative-backend-candidate-f-approved.md` を作成。
- seam 調査結果:
  - raw GIF supply は `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_memory.cpp` の `PS2Memory::submitGifPacket()` 直前が最小で妥当。
  - native shortcut (`tryProcessNativeGifImageUploadChain`, `tryProcessNativeGifPackedChain`) は GPU authoritative 時に無効化が必要。
  - scheduler VBlankStart の CSR / vsyncTick 更新後で `pcsx2gs::vsync(gsRegs)` を呼ぶ。
- 実装追加:
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/include/runtime/gs/gs_pcsx2_gs.h`
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp`
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`: backend selection、host presentation suppression、R013 snapshot fallback、PCSX2 shutdown。
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_memory.cpp`: `submitGifPacket()` raw tap、masked Path3 emit raw tap、native shortcut disable。
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`: VBlank `vsync()` supply、reset supply。
  - `scratch/vendor_fps/PS2Recomp/ps2xRuntime/CMakeLists.txt`: adapter source 追加、Windows `user32`/`gdi32` link。
- env:
  - candidate 既定は CPU fallback: `PS2X_GS_BACKEND` 未設定。
  - GPU candidate: `PS2X_GS_BACKEND=pcsx2`, `PS2X_GS_AUTHORITATIVE=1`, `PS2X_PCSX2GS_DLL`, `PS2X_PCSX2GS_RESOURCES`, `PS2X_PCSX2GS_CACHE`, `PS2X_PCSX2GS_SCALE`, `PS2X_PCSX2GS_VSYNC`, `PS2X_PCSX2GS_STRETCH`, `PS2X_PCSX2GS_OPTIONS`。
- remote compile job:
  - `fps_gpu_authoritative_backend_build_1` を detached で開始。
  - profile: `fps-gpu-authoritative-build-only`。

## Verification

- main `0x1e1a70` build: `apply_1e1a70_build` exit:0, exe `56,754,688` bytes @ `2026-12-04 09:33:26`; log末尾 `[3/4] Linking ...`。
- main fullenv: `apply_1e1a70_fullenv_run` started unset hostfps, dump `scratch/r019_stall_dump_main_fullenv_1e1a70`。
- candidate F remote compile: `fps_gpu_authoritative_backend_build_1` started。
- PCSX2 GS DLL: local / remote share searchで `pcsx2gs.dll` 未検出。GPU active gateには DLL staging / shader resources staging が必要。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
