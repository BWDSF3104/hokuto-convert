# main 統合後の FPS 計測ログ軽量除去

**Date**: 2026-12-04
**Status**: 実施済み・確認完了
**Related task**: `docs/ai/tasks/2026-12-02-review-closeout-mainline-capture.md`

## 目的

候補 F main 統合後の GPU 確認 run が合格したため、FPS 改善過程で入れた FPS 専用ログ・計測コードを単独ステップで外し、以降の semaphore/RPC 診断を軽量後の main scratch で受けられる状態にする。

## 保持した基盤

- `PS2X_STATE_HASH` / `[r011:state-hash]` / `[r011:state-parts]` は決定論確認の基盤として維持。
- 候補 F の GPU backend 機能そのものは維持。外したのは FPS 計測ログ・診断カウンタ。
- 承認済み semaphore/RPC 診断用の既存観測機構は削除しない。ただし今回の軽量 run では `PS2X_MAIN_SEMA_DIAG` / `PS2X_MAIN_PRIORITY_DIAG` は off のまま。

## 削除した項目

### `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_frontend.cpp`

- `PS2X_GPU_READBACK_DIAG` を読む `gpuReadbackDiagEnabled()` を削除。
- `[gpu-authority-summary]` 用カウンタ `bumpGpuAuthorityDiagCounterUnlocked()` を削除。
- `[gpu-raw-tap]` / `[gpu-raw-tap-summary]` 用 `rawGifTapDiagUnlocked()` と `processGIFPacket()` 内の呼び出しを削除。
- `GS_REG_TRXDIR`, `GS_REG_SIGNAL`, `GS_REG_FINISH`, `GS_REG_LABEL` 内の `[gpu-authority]` 診断ログと authority counter 呼び出しを削除。
- 候補 F 統合時の `gs_frontend.cpp` 差分は上記 readback/raw tap 診断のみだったため、統合前 backup `scratch/backup_before_main_f_integration/gs_frontend.cpp` の軽量版へ戻した。

### `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_memory.cpp`

- `PS2X_GPU_READBACK_DIAG` を読む `gpuReadbackDiagEnabled()` を削除。
- `[gpu-readback]` / `[gpu-readback-summary]` を出す `logGpuReadbackDiagRead()` を削除。
- `read32()` / `read64()` 内の CSR / siglblid / extdata / extwrite readback 診断呼び出しを削除。
- 診断呼び出し専用になっていた `kGsSiglblidRegOffset` / `kGsExtDataRegOffset` / `kGsExtWriteRegOffset` を削除。
- 機能としての `pcsx2gs::submitGif()` raw supply、native shortcut disable、CSR 処理は維持。

### `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp`

- `openDiagEnabled()` と `[pcsx2gs-open-diag]` 出力用の `logOpenDiag()` を削除。
- initialize、worker ready、shutdown、join、load library、get api、child window、cache prepare、close、namespace shutdown の open/shutdown 診断ログ呼び出しを削除。
- `maybeLogSummary()` と `[pcsx2gs-summary]` を削除。
- summary 用の `m_gifCalls`, `m_gifBytes`, `m_vsyncs`, `m_resets`, `m_dropped` と process 内 increment を削除。
- adapter 機能、raw suppress、GIF supply、vsync、reset、snapshot、saveVram、readFifo は維持。

### `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`

- `PS2X_PERF_LOG` と `[perf]` 出力を削除。
- `[perf]` 用の host frame / audio / black-frame 集計を削除。
- `UploadFrame()` 内の black frame scan を削除。
- backend 初期化失敗時の `[gpu-authority-fallback]` ログを削除。
- backend 選択、`pcsx2gs::shutdown()`、R013 target-vblank capture、state hash、既存 `r010` 診断は維持。

## 判断材料として残した項目

- `[pcsx2gs-open]` は FPS 計測ログではなく GPU backend active 証跡として残した。厳密な無証跡軽量なら削除候補。
- `[pcsx2gs-fallback]` と `[pcsx2gs-error]` は正常 FPS 計測ではなく失敗・例外検知ログとして残した。
- 既存の `[frame:upload]` aggressive presentation log は候補 F FPS 計測由来ではないため残した。次回ユーザーが presentation log まで削りたい場合は削除候補。
- 既存の `[run:tick]` は `PS2X_R013_TARGET_VBLANK` fast-forward quiet 側で抑制されるため、今回の軽量 run では出ない。削除候補ではない。

## Backup

- 軽量変更前 backup: `scratch\backup_after_main_f_integration_before_lightweight\`
  - `CMakeLists.txt`
  - `gs_pcsx2_gs.h`
  - `EeScheduler.cpp`
  - `gs_frontend.cpp`
  - `gs_pcsx2_backend.cpp`
  - `ps2_memory.cpp`
  - `ps2_runtime.cpp`

## Build 結果

- `main_f_lightweight_build_1`
  - `exit:0`, elapsed 27秒
  - log tail: `gs_pcsx2_backend.cpp`, `ps2_memory.cpp`, `ps2_runtime.cpp` build, `ps2_runtime.lib`, `psEntryRunner.exe` link
  - exe: `56,784,896` bytes @ `2026/12/04 19:02`
  - 注: `gs_frontend.cpp` を backup から復元した際のコピーが元タイムスタンプを保持し、ninja が再コンパイルしなかったため別 build を追加した。
- `main_f_lightweight_build_2`
  - `exit:0`, elapsed 13秒
  - log tail: `ps2_memory.cpp`, `gs_frontend.cpp` build, `ps2_runtime.lib`, `psEntryRunner.exe` link
  - exe: `56,784,896` bytes @ `2026/12/04 19:05`
- `main_f_lightweight_build_3`
  - `exit:0`, elapsed 19秒
  - log tail: `gs_pcsx2_backend.cpp` build, `ps2_runtime.lib`, `psEntryRunner.exe` link
  - exe: `56,784,384` bytes @ `2026/12/04 19:15`
  - open/shutdown 診断呼び出し完全除去後の最終 exe。

## Run 結果

- `main_f_lightweight_gpu_run_1`
  - 軽量 GPU run 投入時に resources path を誤記 (`pcs2-gs`) し、`[pcsx2gs-fallback] open_failed` で CPU fallback になった。
  - 証跡として使わないため停止した。ack済み。
- `main_f_lightweight_gpu_run_2`
  - 中間軽量 GPU run: `exit:0`, background elapsed 41秒
  - dump: `scratch/r027_main_f_lightweight_gpu_12430_2`
  - meta: `vblank=12430`, `host_tick=2287`, `loop_tick=2288`, `elapsed_s=38.1341`, `pc=0x28a1b4`, `ra=0x28a1b4`, `dma=6324`, `gif=6324`, `frame=0`, `frame_size=0x0`
  - FPS 専用ログなし。state compareは `DETERMINISTIC` 相当。最終 tree の open/shutdown 完全除去後は `run_3` で再確認した。
- `main_f_lightweight_gpu_run_3`
  - 最終軽量 GPU run: `exit:0`, background elapsed 38秒
  - dump: `scratch/r027_main_f_lightweight_gpu_12430_3`
  - log: `scratch/main_f_lightweight_gpu_run_3.log`, `859,204` bytes
  - meta: `reason=target-vblank`, `vblank=12430`, `host_tick=2105`, `loop_tick=2106`, `elapsed_s=35.1563`, `pc=0x28a1b4`, `ra=0x28a1b4`, `sp=0x1fefea0`, `gp=0x304070`, `dma=6324`, `gif=6324`, `gs_write=0`, `vif_write=0`, `frame=0`, `frame_size=0x0`
  - frame.png: `2,328` bytes black
  - `[pcsx2gs-open]` present:
    - `resources=scratch\vendor_fps\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources`
    - `cache=scratch\pcsx2gs_cache`
  - `[gpu-authority]`, `[gpu-readback]`, `[gpu-raw-tap]`, `[pcsx2gs-open-diag]`, `[pcsx2gs-summary]`, `[perf]` are absent.
  - `[r013:capture]` clean:
    - `reason=target-vblank vblank=12430 elapsed_s=35.1563 dir=scratch/r027_main_f_lightweight_gpu_12430_3Game thread returned. PC=0x28a1b4 RA=0x29ac2c`
  - heap/callback summary: `heapEnd=0x1fcb180`, `callbackTop=0x1fd8000`, `minGap=0x10e80`, `worstGap=0xce80`, `allocFailCount=0`, `guard=off`

## State compare 結果

Command:

```text
python tools/analysis/r011_state_hash_compare.py scratch/main_no_diag_wall_run_1.log scratch/main_f_integration_cpu_run_1.log scratch/main_f_integration_gpu_run_1.log scratch/main_f_lightweight_gpu_run_3.log > scratch\main_f_lightweight_gpu_state_compare.txt
```

Output:

```text
common_vblanks=124
identical_fields=['ctx', 'eeCycle', 'heapEnd', 'parts_alarm', 'parts_cop0', 'parts_cop1', 'parts_cop2', 'parts_cpu', 'parts_deadline', 'parts_delay', 'parts_gpr128', 'parts_heapend', 'parts_pending', 'parts_ram', 'parts_ready', 'parts_sched', 'parts_vu0', 'ram', 'sched']
verdict=DETERMINISTIC fields_first_diff={}
```

## FPS 退行確認

- 事前 GPU 確認 run: `host_tick=2484`, `elapsed_s=41.5129`, host tick/sec `2484 / 41.5129 = 59.8368`
- 最終軽量 GPU run: `host_tick=2105`, `elapsed_s=35.1563`, host tick/sec `2105 / 35.1563 = 59.8754`
- 同条件 target `12430` で host tick/sec は低下していない。absolute elapsed も短くなっている。

## 次の診断への接続

- 次回の semaphore/RPC 診断 run は軽量後の `main_f_lightweight_build_3` exe と軽量 GPU run script を基盤として実施する。
- 軽量 run script: `docs\ai\tmp\main_f_lightweight_gpu_run.ps1`
- 次診断で有効化する観測は state hash 基盤と semaphore/RPC 診断のみ。FPS 専用ログは再度入れない。
