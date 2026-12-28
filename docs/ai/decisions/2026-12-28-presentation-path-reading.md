# 提示経路のコード読解（2026-12-28）

**Date**: 2026-12-28

## 事実（コード）

- capture は `PS2Runtime::step()` のフレーム境界で `pcsx2gs::snapshot()` を呼ぶ（`ps2_runtime.cpp:8091-8104`）。GS worker スレッドへ `WorkType::Snapshot` を enqueue し、worker が現在のフレームバッファを PNG 化する（`gs_pcsx2_backend.cpp:295-321`）。
- したがって capture が黒なのは、その vblank 時点で display framebuffer に新しい描画が入っていなかった場合に限る。capture 自体の失敗ではない（result=1）。
- 提示（window 側）は `UploadFrame` が `latchHostPresentationFrame` で vsync tick ごとに latch し、`copyLatchedHostPresentationFrame` で読む（`ps2_runtime.cpp:759-878`）。copy 失敗時は MAGENTA の blank を出す（黒ではない）。

## 推測（推測と明記）

- 推測: capture の黒化は guest の描画レートと GS worker の処理の競合（step() が worker より速く進む）で、描画がまだ framebuffer に反映されていない vblank を拾っている可能性がある。dev と Release の差はビルドフラグ（LTO・/fp:fast 等）自体ではなく、実行速度の差から生じうる。
- 推測: StateLoadAt 後の黒化は load 直後に worker が新しいフレームをまだ描画していない時間帯を capture が拾った場合に限る可能性もある。

## 判定

- どちらでも、dense capture の Release 側分布で決める。Release が全フレーム描画なら dev 固有、同じ分布なら共通問題（シナリオ／capture 経路側）。
