# GPU backend run で frame.png を dump 時に取得する単点変更（2026-12-05）

**Date**: 2026-12-05
**Status**: 実施方針確定（実装前 decision）
**Related task**: `docs/ai/tasks/2026-12-05-gpu-backend-frame-png-capture.md`

## 目的

- GPU authoritative run で R013 dump の `frame.png` が黒（`meta frame=0`、約 2,328 bytes）になり、progress 判定に使える画像が残らない。
- CPU `UploadFrame` 経由の提示バッファは GPU backend では更新されない。実ウィンドウへは PCSX2GS adapter が描画しているが、採取装置側の CPU バッファが空のままになる。
- 従来 CPU backend の `frame.png` を変えず、GPU run でも target-vblank 到達後だけ GS VRAM readback から画像を作る。

## 採用方式

- 取得 API: `pcsx2gs::saveVram()`。DLL 側の `Pcsx2GsApi::save_vram` を呼び、adapter 内 GS local memory 4 MB をホストへ写し出す。
- 画像化: 写し出した GS VRAM を一時 `GSCpuBackend` に初期化し、`GSCpuBackend::Present(request)` で CPU 側 display decoder を通して `PresentationFrame` RGBA8 を得る。
- 保存形式: 既存 CPU capture と同じ raylib `ExportImage`、`PIXELFORMAT_UNCOMPRESSED_R8G8B8A8` の PNG。`meta.txt` には `frame=1` と `frame_size=WxH`、`frame_source=gs-savevram` を記録する。
- presentation request は `GSRegisters` から作る:
  - `pmode`, `smode2`, `dispfb1`, `display1`, `dispfb2`, `display2`, `bgcolor`, `vsyncTick`
  - `GS::getContextFrame(0/1)` の context frames
  - `GS::getPreferredDisplaySource()` の preferred source / destFbp
- `readFifo()` は採らない。local-to-host FIFO は GS transfer 用の readback であり、display framebuffer 画像そのものではない。GPU authoritative 現行 run で readback non-zero 証拠もない。
- `pcsx2gs::snapshot()` は diagnostic fallback としてだけ残す。saveVram + CPU present が失敗した場合のみ呼び、`meta frame_source=pcsx2-snapshot` を記録する。生成 PNG が黒でも `frame=1` にはしない。

## 実施場所

- `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` の `r013DumpState` 内。
- dump 前に `frame.png` 取得処理を実行し、meta の `frame=` 値に反映する。
- CPU backend では `pcsx2gs::active()` が false なので新 readback 経路に入らない。既存 CPU `s_r013LastFrame` があればそれを使う。

## 決定論 / gate への扱い

- readback は run 終了 dump 専用。`PS2X_R013_TARGET_VBLANK` の観測区間 `vblank 100..target` では呼ばない。
- host loop の stall sample / target sample では state, dma/gif, scheduler snapshot だけを取る。
- GPU run の state compare は dump 前の `[r011:state-hash]` 群を比較するため、dump 時の `saveVram()` が比較対象の state hash を変更しない。
- 正常終了は `requestStop()` 前に `saveVram()` を終え、adapter shutdown 側は既存動作を維持する。

## 実装後の追加判断

- `saveVram()` だけだと main wall 相当 target12430 の GS VRAM は黒になり、CPU display decoder は `640x478` の黒画像を返した。これは GPU adapter 側の hardware render target 内容が `save_vram` の local memory 写し出しに乗っていない可能性が高い。
- 同一 dump 条件で adapter の `read_local()` を試した。display1 / display2 / preferred / context を dump 時にだけ読み、CT32/CT24/CT16 を RGBA8 へ変換した。target13700 では `read_local(display1)` が `nonblack=290729` になり、`frame.png` が実 battle 画面として保存できた。
- 実装は `read_local()` を primary にし、黒または失敗時に `saveVram() + GSCpuBackend::Present()`、さらに `pcsx2gs::snapshot()` 診断 fallback へ回る。
- `read_local()` は dump 専用で、vblank 観測区間では呼ばない。state compare 対象の `[r011:state-hash]` 群は dump 前に出力済みで、GPU run の比較結果には影響しなかった。

## 検証予定

- CPU backend target run: `main_gpu_framepng_cpu_run_1`
  - `PS2X_GS_BACKEND` 未設定。
  - 従来 CPU capture の `frame=1`, `frame_size=640x512`, frame.png 生成と state compare non-regression を確認。
- GPU backend target run: `main_gpu_framepng_gpu_run_1`
  - `PS2X_GS_BACKEND=pcsx2`, `PS2X_GS_AUTHORITATIVE=1`。
  - `meta frame=1`、`frame_source=gs-savevram`、`frame.png` が黒でないこと。
  - 既存 GPU baseline log と target 範囲で state compare `DETERMINISTIC`。
