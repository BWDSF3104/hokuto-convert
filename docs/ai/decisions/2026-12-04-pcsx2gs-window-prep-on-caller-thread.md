# PCSX2GS adapter window prep を caller thread へ分離

**Date**: 2026-12-04
**Status**: 採用（candidate F 実装内）

## 背景

- GPU candidate F の `fps_gpu_authoritative_candidate_stage1_1` と open-diag 追加後の `fps_gpu_candidate_open_diag_1` で、PCSX2GS adapter open が `get_api_call_done` 以降で停止した。
- open-diag ログ:
  - `initialize_start`
  - `worker_thread_start`
  - `worker_ready_wait_start`
  - `worker_run_start`
  - `load_library_done`
  - `get_api_export_done`
  - `get_api_call_done`
  - `child_window_start` 以降なし
- remote job `fps_gpu_candidate_open_diag_1` は `stop` により `state=stopped` で終端した。

## 原因判断

- 旧実装では `initializeConfigured()` が caller thread で worker を起動し、worker が adapter open 全体を実行していた。
- worker は caller thread の parent HWND に対して `SetWindowLongPtrW` / `CreateWindowExW` を呼んでいた。
- caller thread は worker ready を待つ間で `condition_variable::wait` 中に止まり、Windows message pump を回していなかった。
- parent window を持つ thread への cross-thread window 操作が marshal され、双方が待つ形で deadlock した可能性が高い。

## 決定

- `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp` の adapter open を分離する:
  - `prepareOnCallerThread()`: DLL load / export lookup / parent style / child window 作成 / cache prepare までを caller thread で行う。
  - `openApiOnWorkerThread()`: PCSX2GS API `open()` 以降は worker thread で行い、GIF / VSync / reset などの API 利用と同じ thread に寄せる。
  - 失敗時の window/module cleanup は worker 内ではなく、worker join 後 caller thread の `closeOnCallerThread()` で行う。
- 目的は window 操作による cross-thread deadlock を除去しつつ、PCSX2GS レンダラ呼び出しの thread affinity を保つこと。

## 追記: worker close split

- window split 後の remote job `fps_gpu_candidate_window_split_1` で PCSX2GS open は `api_open_done` まで到達し、target vblank=13700 dump まで成功した。
- ただし run exit が `0xC0000409` 相当 `-1073740791` となり、ログ末尾は target dump 後で切れている。
- 原因候補: PCSX2GS API open/use が worker thread で行われている一方、adapter cleanup の `m_api->close()` を caller/main thread で呼んでいた。D3D device / renderer thread affinity に反する可能性が高い。
- 追加方針:
  - `closeApiOnWorkerThread()` を worker thread で実行する。
  - PCSX2 API close 完了後、worker join してから `DestroyWindow` / `FreeLibrary` だけを caller thread で行う。
  - これにより PCSX2 API は open/use と同じ worker thread で閉じ、window 所有権の cross-thread 操作は避ける。

## 追記: dump-phase 診断結果

- `fps_gpu_candidate_dump_phase_diag_1` の remote run.log で target dump 全 phase を確認:
  - `r013:dump-start`
  - `meta_begin` / `meta_done`
  - `rdram_begin` / `rdram_done`
  - `iop_begin` / `iop_done`
  - `snapshot_begin adapter=1 hasFrame=0`
  - `snapshot_done`
  - `r013:capture`
  - `r013:dump-return`
- 直後で `run exit: -1073740791`。dump 自体は成功し、異常終了は dump 後の main loop 終了／shutdown 側。
- 次の診断として `[run:loop-stop-before-draw]`、`[run:loop-stop-after-draw]`、`[run:main-loop-exit]`、`[run:game-join-start/done]`、`[run:debug-shutdown-start/done]`、`[run:pcsx2-shutdown-start/done]`、`[run:unload-texture-start/done]`、`[run:close-window-start/done]` を追加。remote job `fps_gpu_candidate_shutdown_diag_1` 投入済み。

## 追記: worker mutex 解放修正

- `fps_gpu_candidate_shutdown_diag_1` で異常位置は `pcsx2gs::shutdown()` 進入直後と確定。
- `fps_gpu_candidate_shutdown_phase_diag_2` で worker thread は `worker_loop_exit` まで到達するが `worker_close_api_start` へ入らないことを確認。
- 原因: worker の `std::unique_lock<std::mutex> lock(m_mutex)` が loop 終了時点でも保持されており、tail の `std::lock_guard<std::mutex> clearLock(m_mutex)` で同一 mutex を再取得しようとして adapter shutdown 側と詰まっていた。
- 修正: worker loop 終了後、tail cleanup 前に `if (lock.owns_lock()) lock.unlock();` を行う。
- 検証: `fps_gpu_candidate_worker_unlock_diag_1` は `buildExit=0 runExit=0 exit=0`。PCSX2 adapter shutdown は `worker_close_api_start/done`, `adapter_shutdown_join_done`, `close_caller_done` まで完了し、target vblank=13700 dump も生成。
- candidate F stage1 evidence: state compare control と `DETERMINISTIC`, main_diag とも target 範囲 `DETERMINISTIC`, host_tick=2190 / elapsed_s=36.4867、`frame.png` 実写確認。candidate F stage1 は clean pass と判定。
