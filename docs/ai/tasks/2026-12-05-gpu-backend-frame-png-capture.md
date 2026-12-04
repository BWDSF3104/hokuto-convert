# GPU backend run で frame.png を取得可能にする単点変更

**Status**: 進行中（GPU readLocal 実装済み、CPU 確認 run 待ち）
**Date**: 2026-12-05
**Next Action**: CPU confirmation run 完了後に frame/meta と state compare を docs へ記録し、target12430 黒の位置づけを known issue / task 結果で峻別

## 意図 / 背景

- GPU authoritative run の R013 capture で `frame.png` が黒（約 2,328 bytes、`meta frame=0`）になり、タイマー表示・キャラ位置などの visual evidence が取れない。
- 原因は CPU `UploadFrame` 経由の host presentation buffer が GPU backend では更新されないこと。PCSX2GS adapter の実ウィンドウ出力とは別に、採取装置側が CPU バッファに依存している。
- 本件は単点変更とし、dump 時だけ adapter の `save_vram` から GS VRAM を readback し、CPU display decoder で `frame.png` を生成する。CPU backend の従来 capture と GPU state compare 決定論を変えないことを確認 run で示す。

## 調査結果 / 変更内容

- 変更対象:
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/gs/gs_pcsx2_backend.cpp`
  - `scratch/vendor/PS2Recomp/ps2xRuntime/include/runtime/gs/gs_pcsx2_gs.h`
- `r013DumpState()` の dump 前に GPU frame 取得を追加した。CPU `UploadFrame` 由来の `s_r013LastFrame` がある場合は従来どおり `upload` を使い、CPU backend では GPU readback 経路に入らない。
- GPU backend 時は dump 専用で `pcsx2gs::readLocal()` を primary にした。display1/display2/preferred/context を candidate として読み、CT32/CT24/CT16 を RGBA8 へ変換して `frame.png` 化できる候補があれば採用する。
- `readLocal()` が黒または失敗した場合は `pcsx2gs::saveVram()` + 一時 `GSCpuBackend::Present()` を試す。これも黒/失敗なら `pcsx2gs::snapshot()` 診断 fallback へ回る。
- `meta.txt` に `frame_source=...` と snapshot fallback 試行時の `snapshot_ok=...` を追加した。
- GPU adapter 側には `WorkType::ReadLocal`、`Adapter::readLocal()`、`pcsx2gs::readLocal()` wrapper、API pointer `read_local` 呼び出しを追加した。readback は dump 時だけである。
- 実測:
  - `main_gpu_framepng_gpu_run_3` (`vblank=13700`, `scratch/r030_gpu_framepng_gpu_13700/frame.png`, 576,486 bytes): `[r013:gpu-read-local] label=display1 size=640x478 nonblack=290729`, `frame_source=gs-read-local:display1`, 実 battle 画像。
  - `main_gpu_framepng_gpu_run_2` (`vblank=12430`): `display1/display2/context` readLocal は `nonblack=0`。`saveVram` fallback で `frame_source=gs-savevram` だが PNG は 640x478 RGBA alpha 付きの黒。この target 自体がゲーム画面が黒である可能性が高い。
  - state compare: `main_no_diag_wall_run_1.log`, `main_f_integration_cpu_run_1.log`, `main_f_integration_gpu_run_1.log`, `main_f_lightweight_gpu_run_3.log`, `main_gpu_framepng_gpu_run_1.log`, `main_gpu_framepng_gpu_run_2.log`, `main_gpu_framepng_gpu_run_3.log` を比較し `common_vblanks=124` で `verdict=DETERMINISTIC`。`fields_first_diff={}`。

## Verification

- Incremental build:
  - `pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start main_gpu_framepng_build_1 -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch`
  - `main_gpu_framepng_build_1/2/3` all `exit:0`; ninja logs show `ps2EntryRunner.exe` link and log tail.
- GPU target12430 run after readLocal implementation: `main_gpu_framepng_gpu_run_2` exit0, elapsed `37.5217s`, dump `scratch/r030_gpu_framepng_gpu_12430_b`, meta `frame=1 frame_size=640x478 frame_source=gs-savevram`; PNG `12479` bytes but nonblack RGB 0.
- GPU target12430 run after black fallback: `main_gpu_framepng_gpu_run_4` exit0, elapsed `35.0775s`, dump `scratch/r030_gpu_framepng_gpu_12430_c`, meta `frame=0 frame_source=pcsx2-snapshot snapshot_ok=1`; PNG `2328` bytes, nonblack RGB 0.
- GPU target12400 run: `main_gpu_framepng_gpu_run_5` exit0, elapsed `34.4639s`, dump `scratch/r030_gpu_framepng_gpu_12400`, meta `frame=1 frame_size=640x478 frame_source=gs-read-local:display1`; PNG `242244` bytes, visual VERSUS nonblack.
- GPU target13700 run: `main_gpu_framepng_gpu_run_3` exit0, elapsed `43.5589s`, dump `scratch/r030_gpu_framepng_gpu_13700`, meta `frame=1 frame_size=640x478 frame_source=gs-read-local:display1`; PNG `576486` bytes, visual battle nonblack.
- CPU target12430 run: `main_gpu_framepng_cpu_run_1` exit0, elapsed `721.531s`, dump `scratch/r030_gpu_framepng_cpu_12430`, meta `frame=1 frame_size=640x512 frame_source=upload`; PNG `329790` bytes, visual VERSUS nonblack.
- State compare command:
  - `python tools/analysis/r011_state_hash_compare.py scratch/main_no_diag_wall_run_1.log scratch/main_f_integration_cpu_run_1.log scratch/main_f_integration_gpu_run_1.log scratch/main_f_lightweight_gpu_run_3.log scratch/main_gpu_framepng_gpu_run_1.log scratch/main_gpu_framepng_gpu_run_2.log scratch/main_gpu_framepng_gpu_run_3.log scratch/main_gpu_framepng_cpu_run_1.log scratch/main_gpu_framepng_gpu_run_4.log scratch/main_gpu_framepng_gpu_run_5.log > scratch\main_gpu_framepng_state_compare2.txt`
  - Result: `common_vblanks=124`, `verdict=DETERMINISTIC`, `fields_first_diff={}`.
- Remaining issue recorded: `docs/ai/known-issues/KI-20261205-31-gpu-dump-target-black-while-cpu-frame-nonblack.md`.

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
