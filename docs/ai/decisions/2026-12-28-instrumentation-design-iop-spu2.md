# 高速化候補の計装設計（IOP restore / spu2.ram 省略 probe）（2026-12-28）

**Date**: 2026-12-28
**状態**: 設計のみ。実装準備のみ（判定 exe へ混ぜない・既定 OFF）。

## 1. IOP restore 間隔計装

- 測る量: IOP restore の実行間隔（フレーム単位）と restore 処理時間（µs）。
- 計装箇所: `ggpo_session.cpp` の IOP RAM page-diff restore（`loadStateBaseDiff` 経路）と `ps2_runtime.cpp` の IOP restore 処理。`PS2X_IOP_RESTORE_PROF=1` で `[iop-restore-prof]` 行を出力（既定 OFF）。
- ON/OFF: env `PS2X_IOP_RESTORE_PROF`（既定 OFF）。判定 exe には混ぜない（診断ビルドのみ）。
- 判定基準: restore 間隔が平均 10 フレーム以上で restore 処理が 100 µs 以上なら採用候補（推測の閾値・実測で確認する）。
- 決定論・表示確認: 決定論ゲート（harness PASS）と Release・同一シナリオ参照比較で確認する。
- 失敗時の戻し方: env OFF で挙動は元に戻る。計装コードは削除可能（既定 OFF のため副作用なし）。

## 2. spu2.ram 省略 probe

- 測る量: saveState における `iopState.emulator.memory.spu2.ram` コピー時間（µs）と、省略時の決定論影響。
- 計装箇所: `ps2_runtime.cpp` の saveState（iopState コピー箇所）。既存 `PS2X_REMAINDER_PROF`（section 8 = iop.spu2.ram）で変更バイト数を計測できるため、probe は `PS2X_SPU2_RAM_SAVE_SKIP=1` で spu2.ram コピーをスキップする形にする（既定 OFF）。
- ON/OFF: env `PS2X_SPU2_RAM_SAVE_SKIP`（既定 OFF）。
- 判定基準: save 削減が 100 µs 以上かつ決定論ゲート PASS なら採用候補（推測の閾値・実測で確認する）。
- 決定論・表示確認: harness PASS と Release・同一シナリオ参照比較で確認する。
- 失敗時の戻し方: env OFF で元に戻る。

## 実装準備（diff の形）

- 変更対象ファイル: `ps2xRuntime/src/runner/ggpo_session.cpp`（IOP restore 計装）と `ps2xRuntime/src/lib/ps2_runtime.cpp`（spu2.ram skip フラグ）。
- ビルドは .114 優先。heavy は最終手段。
