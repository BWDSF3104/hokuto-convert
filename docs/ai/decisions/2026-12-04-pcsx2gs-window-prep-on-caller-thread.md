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

## 次の検証

- remote job: `fps_gpu_candidate_window_split_1`
- profile: `fps-gpu-authoritative-candidate-stage1-13700`
- 期待ログ:
  - `parent_style_done`
  - `child_window_start`
  - `child_window_done`
  - `cache_prepare_done`
  - `worker_run_start`
  - `api_open_start`
  - `api_open_done`
  - `[pcsx2gs-open]`
- `api_open_done` まで到達すれば window prep deadlock は解消。止まるなら PCSX2GS `GSopen` 側の D3D device / swap chain 初期化へ調査を進める。
