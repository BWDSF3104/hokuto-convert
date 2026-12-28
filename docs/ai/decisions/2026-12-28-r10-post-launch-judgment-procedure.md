# r10 投入後の判定手順（2026-12-28）

**Date**: 2026-12-28
**状態**: 手順のみ。r10 は load OFF 測定完了後に投入する。

## 判定手順（先行記録）

1. depth 分布: post-session（loaded > E）の rollback depth を seat 別に集計する。depth>=4・depth>=8 の厳密 bracket（loaded-1 の capture と (loaded, lastSaved] の capture）が各 seat にあるか確認する。
2. 厳密 bracket: gate（`visual_gate_check.ps1`）の scenario-match（参照 r9 と 8 項目一致）と `-ReferenceDir` 参照比較必須を通過すること。差分があれば FAIL。
3. 参照比較: r9 証拠との同一シナリオ比較で画面が正常と判定できること。checksum 一致だけでは正常としない。
4. 対戦画像の提示用コピー: 判定に使う capture（menu・battle・最終フレーム・rollback 前後）を `evidence\` 配下にコピーし、contact sheet（数値順・ラベル明記）を作成してユーザーに提示する。

## 既定化は実施しない

- `PS2X_LOAD_DELTA_PAGES` の既定化は判定基準 4 条件（既定条件 ON/OFF 比較・baseDiffLoad 割合・fallback・表示確認）を満たすまで行わない。
