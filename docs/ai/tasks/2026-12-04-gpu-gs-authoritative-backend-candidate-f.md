# GPU GS authoritative backend candidate F 実装

**Status**: 完了
**Date**: 2026-12-04
**Next Action**: GPU target12430 run を起動し state compare/exit/frame/avg FPS を確認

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
  - `fps_gpu_authoritative_backend_build_1` は adapter compile error 1件 (`std::atomic<bool>` lambda return、`LoadCursorW` ANSI/Unicode) で `exit:1`。
  - 修正後 `fps_gpu_authoritative_backend_build_2` profile `fps-gpu-authoritative-build-only` `state=done`・`buildExit=0`。
- PCSX2GS DLL staging:
  - `S:\Documents\Kilo_Commons\reference\PS2Recomp-Fixer\third_party\src\pcsx2gs` を `scratch/vendor_fps/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref` に 378 files / 13.57 MiB としてステージ。
  - remote profile `fps-pcsx2gs-build-only` で `fps_pcsx2gs_build_1` build 成功。
  - local artifact: `scratch/build/pcsx2gs/Release/pcsx2gs.dll` `2,763,776` bytes @ `2026-12-04 10:20:04`、`.map` `3,615,940` bytes、`.pdb` `18,780,160` bytes。
  - resources は remote run で `scratch/vendor_fps/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources` を env 指定。
- remote gate profiles:
  - `fps-gpu-authoritative-control-stage1-13700`
  - `fps-gpu-authoritative-candidate-stage1-13700`
  - control run `fps_gpu_authoritative_control_stage1_1` detached 投入済み。
- candidate stage1 失敗解析:
  - `fps_gpu_authoritative_candidate_stage1_1` は remote timeout `exit=124`、dump 未生成。
  - open-diag 追加後の `fps_gpu_candidate_open_diag_1` は `get_api_call_done` まで到達し、`child_window_start` 以降が出ないまま停止。job は `stop` 済み。
  - 原因候補: main thread が worker ready 待ちで message pump を止め、worker thread 側 `SetWindowLongPtrW` / `CreateWindowExW` が parent HWND へ marshal して deadlock。
  - 対処: PCSX2GS adapter open を `prepareOnCallerThread()` と `openApiOnWorkerThread()` に分離。window/module cleanup は caller thread で行う。decision: `docs/ai/decisions/2026-12-04-pcsx2gs-window-prep-on-caller-thread.md`。

## Verification

- main `0x1e1a70` build: `apply_1e1a70_build` exit:0, exe `56,754,688` bytes @ `2026-12-04 09:33:26`; log末尾 `[3/4] Linking ...`。
- main fullenv: `apply_1e1a70_fullenv_run` started unset hostfps, dump `scratch/r019_stall_dump_main_fullenv_1e1a70`。
- candidate F remote compile: `fps_gpu_authoritative_backend_build_1` は exit:1。修正後 `fps_gpu_authoritative_backend_build_2` exit:0・buildExit:0。
- PCSX2 GS DLL: `fps_pcsx2gs_build_1` exit:0・buildExit:0、local DLL `scratch/build/pcsx2gs/Release/pcsx2gs.dll` `2,763,776` bytes @ `10:20:04` 確認済み。
- GPU control stage1: `fps_gpu_authoritative_control_stage1_1` started (remote run in progress)。
- GPU open-diag: `fps_gpu_candidate_open_diag_1` は buildExit=0/run phase 到達後に停止済み。run.log は `scratch/relay_artifacts/fps_gpu_candidate_open_diag_1/run.log` へコピー予定。
- GPU window split: `fps_gpu_candidate_window_split_1` を profile `fps-gpu-authoritative-candidate-stage1-13700` で detached 投入済み。
- GPU window split 実行結果: open-diag で `api_open_done` / `[pcsx2gs-open]` を確認。target dump を remote 生成。local copy: `scratch/r020_gpu_authoritative_candidate_stage1_split1`。run exit 0xC0000409 相当。
- GPU worker close split 実行結果: `fps_gpu_candidate_close_split_1` exit 0xC0000409 相当のまま。open/target visual/state は window split と同様に成功。close logs なしのまま dump 後 abnormal exit。dump-phase 診断を追加し `fps_gpu_candidate_dump_phase_diag_1` 投入済み。
- GPU worker close split: `fps_gpu_candidate_close_split_1` を同じ profile で detached 投入済み。PCSX2 API close を worker thread 側へ移し、window/module cleanup を main join 後に caller thread で行う。
- worker close split 結果: remote status `done`、`buildExit=0`、`runExit=-1073740791`。open-diag は `api_open_done` / `worker_open_ready_active` まで到達し、target vblank=13700 dump 生成済み。remote dump は前回同じ `scratch\r020_gpu_authoritative_candidate_stage1` を上書き。`meta.txt`: `reason=target-vblank`、host_tick=2262、elapsed_s=37.6844。`frame.png` は RADH vs THOUTHER の実写画面。state-hash at vblank=13700 は control と一致。`worker_close_api_start` / `close_caller_start` は未観測で、異常終了は shutdown 前または dump 中／直後。
- dump-phase 診断 `fps_gpu_candidate_dump_phase_diag_1`: remote status done、runExit=-1073740791。target dump は `meta_done` → `rdram_done` → `iop_done` → `snapshot_done` → `r013:capture` → `r013:dump-return` まで完了し、直後に exit。異常は dump 後の main loop shutdown 側。
- shutdown-loop 診断 `fps_gpu_candidate_shutdown_diag_1`: remote status done、runExit=-1073740791。`dump-return` 後に `loop-stop-before-draw`、`loop-stop-after-draw`、`main-loop-exit`、`game-join-done` まで到達し、`pcsx2-shutdown-start` で異常終了。adapter 内 shutdown 段階を logs 化して `fps_gpu_candidate_shutdown_phase_diag_2` 投入済み。
- adapter shutdown phase 診断 `fps_gpu_candidate_shutdown_phase_diag_2`: remote status done、runExit=-1073740791。`adapter_shutdown_join_joinable` まで到達し、worker thread 側の `worker_loop_exit` まで確認、`worker_close_api_start` 未達。原因候補: worker loop 終了時点で `m_mutex` を保持したまま `clearLock(m_mutex)` へ入り、adapter shutdown join 側で deadlock/異常終了。
- worker unlock 修正 `fps_gpu_candidate_worker_unlock_diag_1`: remote status done、`buildExit=0 runExit=0 exit=0`。adapter shutdown は `adapter_shutdown_start` → `worker_loop_exit` → `worker_close_api_start` → `worker_close_api_done` → `adapter_shutdown_join_done` → `close_caller_done` まで完走。target vblank=13700 dump も成功。local copy: `scratch/r020_gpu_authoritative_candidate_stage1_unlock1`。
- candidate F stage1 判定: clean pass。`meta.txt` host_tick=2190 elapsed_s=36.4867、host_tick/sec≈60.0。state compare: control と vblank100..13700 `DETERMINISTIC` fields_first_diff 0。main_diag と candidate も common 137 hashes `DETERMINISTIC`。`frame.png` は RADH vs THOUTHER の実写画面。次は main dispatch tree 統合評価へ進む。
- battle-side perf 拡張 remote 投入（2026-12-04）: remote profiles backup `\\192.168.2.114\Build\relay\profiles.json.bak-20261204-gpu-candidate-f-battle-perf` 作成後、`fps-gpu-authoritative-control-stage2-23300` / `fps-gpu-authoritative-candidate-stage2-23300` を追加し `json_ok` 確認済み。target は stage2 `vblank=23300`、perf 窓は `demo:9000-13700` / `battle:13700-23300` / `common:100-23300` として解析予定。control slug `fps_gpu_authoritative_control_stage2_23300_1` は `buildExit=0` / `state=running`。candidate 初回 slug `fps_gpu_candidate_stage2_23300_1` は `ninja: no work to do.` 後に `runner-error` 失敗。KI-20261204-26 記録。同一 profile で `fps_gpu_candidate_stage2_23300_2` を再投入済み。main dispatch tree への統合は行わない。
- battle-side target23300 一次結果（2026-12-04）: control `fps_gpu_authoritative_control_stage2_23300_1` は remote `.status` `state=done runExit=0`、meta `vblank=23300 host_tick=9739 elapsed_s=847.135`。candidate 再投入 `fps_gpu_candidate_stage2_23300_2` は `state=done runExit=0`、meta `vblank=23300 host_tick=3496 elapsed_s=58.2514`。state compare: control vs candidate `vblank100..23300` `DETERMINISTIC` `fields_first_diff={}`。control perf report: `demo host_avg=11.4` / `battle host_avg=11.5` / `common host_avg=11.5`。candidate remote perf report は `[perf]` log 0 件で 0 行。candidate dump 10点、frame.png visual 確認（control/candidate とも同一場面、candidate は字幕あり）。candidate の host tick/sec は target23300 overall `3496/58.2514=59.98`。window 単位 host_avg 導出のため backup `profiles.json.bak-20261204-gpu-candidate-f-battle-perf-targets` 作成後 `fps-gpu-authoritative-candidate-stage2-9000` / `13700` を追加し `json_ok`、`fps_gpu_candidate_stage2_9000_1` / `fps_gpu_candidate_stage2_13700_1` を投入済み。
- run-only 軽量ルート検証と battle-side 確定（2026-12-04）: `fps_gpu_candidate_runonly_stage1_1` で `target-vblank vblank=13700 host_tick=2175 elapsed_s=36.2345`・`runExit=0`・dump 10点・terminal close を確認。run-only stage2 candidate: target9000 `1056/17.5846`, target13700 `2224/37.0512`, target23300 `3535/58.9014`。derived host_tick/sec: demo `60.000`, battle `60.000`, common overall `60.016`。state compare: control target23300 vs candidate run-only target23300 `DETERMINISTIC` `vblank100..23300`。runner-error 原因は build exit 直前の job-runner process/status race として KI-20261204-26 に更新。正典: `docs/ai/decisions/2026-12-04-run-only-measurement-route.md`。
- FPS job 投入保留（2026-12-04 15:02）: ユーザー依頼で `.114` デスクトップに候補 F 構成の目視確認用ランナーが直接起動中。診断・target env なしの通常実行で、relay 外。同じ checkout / binary を使うため、停止指示があるまで `.114` への FPS job 投入を保留する。主線 local run には影響しない。
- FPS job 投入保留解除（2026-12-04 15:08）: 目視確認は完了し、ランナー停止済み。`.114` への FPS job 投入を通常通り再開可。ただし battle-side host tick/sec 60 維持は run-only で確定済みのため、追加 FPS run は主線 wall 側の必要に応じて run-only で投入する。
- 候補 F main 統合 A/B build 完了（2026-12-04 16:49）: control `fps_main_f_integration_control_build_1` は `exit:0`、local exe `scratch\build\PS2Recomp_main_f_cpu\ps2xRuntime\ps2EntryRunner.exe` `56792064` bytes @ `16:31:27`。candidate `fps_main_f_integration_candidate_build_1` は detached stdout 末尾 `[143/144] Linking CXX executable ps2xRuntime\ps2EntryRunner.exe`、`build exit: 0 @16:46:03`、local exe `scratch\build\PS2Recomp_main_f_gpu\ps2xRuntime\ps2EntryRunner.exe` `56792064` bytes @ `16:46:01`。candidate PDB remote artifact missing は nonfatal。run-only profile 2系の `runTimeoutMinutes` を 70 分へ更新後、control run `fps_main_f_integration_control_run_1` を投入して remote `running`、candidate run `fps_main_f_integration_candidate_run_1` を投入して remote `queued`。
- window split 結果: PCSX2GS open は `api_open_done` まで到達し、target vblank=13700 で dump 生成済み。remote dump: `\\192.168.2.114\Build\HokutoConvert\scratch\r020_gpu_authoritative_candidate_stage1`。local copy: `scratch/r020_gpu_authoritative_candidate_stage1_split1`。
  - state hash at vblank=13700 is identical to control stage1: ram/ctx/sched/state-parts all match.
  - `meta.txt`: reason=target-vblank, host_tick=2191, loop_tick=2192, elapsed_s=36.5207.
  - `frame.png` は RADH vs THOUTHER の実写画面。ただし CPU host frame snapshot 抑制中のため `meta frame=0`。
  - run exit は target dump 後に `0xC0000409` 相当 `-1073740791` で abnormal。候補としては状態・visual evidence は得られたが clean exit 未達。
  - 原因候補: PCSX2GS API open/use が worker thread なのに adapter shutdown の `m_api->close()` を main/caller thread で呼んでいた。D3D device thread affinity 衝突。

## 候補 F main 統合 A/B 結果（2026-12-04）

- control `fps_main_f_integration_control_run_1` / candidate `fps_main_f_integration_candidate_run_1` は remote `.status` ともに `state=done`, `runExit=0`, `exit=0`, `buildExit=0`。
- state compare: `scratch\fps_main_f_integration_control_run_1.log` vs `scratch\fps_main_f_integration_candidate_run_1.log` は `vblank100..12400` `DETERMINISTIC`, `fields_first_diff={}`。詳細は `docs/ai/decisions/2026-12-04-candidate-f-main-integration-ab-result.md`。
- meta: control `host_tick=4859`, `elapsed_s=608.757`, `frame=1`; candidate `host_tick=1779`, `elapsed_s=29.6368`, `frame=0`。candidate host_tick/sec は約 `60.026724`、control 比約 `7.520413`。
- visual: control frame.png `329790` bytes で実写、candidate frame.png `2328` bytes で黒扱い。candidate final visual gate は未達。
- readback: 両 log に `[gpu-readback-summary]` / `[gpu-local-to-host-summary]` 0 件。authority の signal/finish/label/tother は 0。
- 判定: state compare・clean exit・host_tick は合格寄りだが、candidate final visual が黒のため main 統合 clean pass ではない。採用/不採用はユーザー判断待ち。

## main 統合 GPU 確認 run の追加計測項目（2026-12-04 ユーザー指示）

- GPU backend target `12430` 確認 run では、決定論・正常終了・visual に加えて平均フレームレートを報告へ含める。
- 実装側は `docs\ai\tmp\main_f_integration_gpu_run.ps1` で `PS2X_PERF_LOG=1` を有効化し、`meta.txt` の `host_tick` / `elapsed_s` から host tick/sec を算出する。
- 可能なら `[perf]` 行から run 全体の `host_avg` と demo 窓単位の値を解析する。target-vblank quiet で `[perf]` 行が出ない場合は、meta の host tick/sec と log 観測の有無を明記する。
- 評価基準: `.114` A/B candidate の `vblank=12430` 到達 `29.6368s`、host tick/sec 約 `60.026724`、および battle-side run-only の 60 維持実績に照らす。

## main 統合反映と確認 run 結果（2026-12-04）

- backend hook を `.104` main scratch へ反映し、`main_f_integration_build_1` `exit:0` を確認。詳細: `docs/ai/decisions/2026-12-04-candidate-f-main-integration-confirmation.md`。
- CPU run `main_f_integration_cpu_run_1`: `vblank=12430`, `host_tick=11021`, `elapsed_s=833.497`, frame `329790` bytes, no-diag/`.114` control と `vblank100..12400` `DETERMINISTIC`。
- GPU run `main_f_integration_gpu_run_1`: `vblank=12430`, `host_tick=2484`, `elapsed_s=41.5129`, host tick/sec `59.8368`, no-diag/CPU local/`.114` candidate と `vblank100..12400` `DETERMINISTIC`, `exit:0`。
- GPU visual: frame.png `2328` bytes で黒、meta `frame=0`。`.114` candidate と同じ挙動。
- FPS: `[perf]` 行なしのため demo 窓 host_avg は算出不可。overall host tick/sec は 60 維持相当。`[pcsx2gs-summary]` は final `gif_calls=6250`, `vsyncs=12288`, `queue_bytes=0`, `dropped=0`。

## 完了時 Memory Bank 操作

- [x] `current-task.tsv` の参照行を削除
- [x] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（KI-20261204-26 を archive）
- [x] `backlog.md` の完了項目を削除（該当項目なし）
