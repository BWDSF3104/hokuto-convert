# frame32 修正の統合計画（2026-12-28）

**Date**: 2026-12-28
**状態**: 計画のみ。統合自体は実施しない。

## 修正内容（scratch 実装済み・両モード確認済み）

- `rbLoad` の `!rbDelta` shortcut 除去。baseDiff 保存の slot も full base への連鎖再生（`loadStateBaseDiff`）に通す。
- full モード: `pass=true, first_mismatch_frame=-1`（dev exe）。delta モード: PASS。

## 統合経路（混ぜない条件）

- 対象は harness 専用コード（`main.cpp` の `rbLoad`）のみ。runtime 本体（`ps2_runtime.cpp`）・generator・transform には触れない。
- 経路: scratch の修正を `vendor/new-ggpo` へミラーし、コミットしてから mainline へ取り込む。scratch の未コミット改変をそのまま mainline へコピーしない。
- 統合前確認: (1) 決定論ゲート（delta/full 両モードの harness PASS）、(2) 表示の確認（Release exe で同一シナリオのキャプチャ比較）、(3) 性能影響（load p50 の変化を測定し、既定 ON 判定とは分離する）。

## 保留事項

- `loadState` が baseDiff 保存の state を直接扱えない制約は runtime 本体の既知制約として残す。harness の連鎖再生で回避する方針を維持する。
- 既定 ON（`PS2X_LOAD_DELTA_PAGES`）は都度ユーザー判断。
