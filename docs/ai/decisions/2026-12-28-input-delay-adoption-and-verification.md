# 入力遅延注入の採用箇所と検証（2026-12-28）

**Date**: 2026-12-28
**結論**: 遅延注入はローカル script エントリの `start`/`end` を `N` フレームシフトする方式を採用。既定 0（無効）、既定化・mainline 統合なし。テスト PASS・commit `d55bd458`。

## 確認結果と採用箇所

- 注入箇所: `ps2xRuntime/src/main.cpp` の script エントリ読み込み直後（`PS2X_ONLINE_INPUT_DELAY_FRAMES`、行 1773 以降）。nav は遅延しない。`vendor/new-ggpo` と `runner_sources` に同一変更をミラーし、`scratch/vendor_unified` は dev ビルド用。
- 配線: `online_seat_launch.ps1` の `-InputDelayFrames` → `ggpo_battle_evidence_run.ps1` は seat 2 だけに適用（seat 1 は 0 固定）。
- profile: `hist-current-ggpo-livegen-114-r9-delay8`（`InputDelayFrames 8`、`FrameDelay 2`、capture 6400-7200 全フレーム＋標準 17 フレーム、`-RequireLiveGenerated`）。run 投入は `load_delta_pages_measure` 完了後。

## 検証

- `tools/run/tests/test_input_delay.ps1`: delay 4 で seat2 の初回 press が frame 3000 → 3004 にシフトすることを確認（`status=delay seat=2 frames=4`）。初回失敗は `PortBase 25900` のファイアウォール preflight ブロックとテストの出力キャプチャ不具合で、実装側の問題ではなかった。
- depth>=4／>=8 両 event の bracket は未取得。r9 完了後の gate 判定で確定する。
