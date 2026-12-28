# frame32 修正の統合適用準備（2026-12-29・統合自体は実施しない）

**Date**: 2026-12-29

## 現状

- 修正: `rbLoad` が plain `loadState` ではなく `runtime.loadStateBaseDiff(ds->state)`（chain-walk）を使う。`scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/main.cpp` の rb-harness のみ。
- nested repo commit: `4d4b2b9`（Snapshot 診断計装と rbLoad 連鎖再生修正）。working tree は main.cpp について clean。
- 再検証: full モード `pass=true, first_mismatch_frame=-1`（dev exe・local harness）、delta モード PASS（.114）。記録 `528910a1`。

## 統合準備の残確認項目

- [x] 修正は harness のみ（`main.cpp` の rb-harness）。`vendor/new-ggpo` には rb harness がないため vendor 側の対応変更は不要。
- [x] generator・transform への影響なし（runtime の `loadStateBaseDiff` は既存実装）。
- [x] 両モード再検証済み（full / delta）。
- [ ] checkpoint exe（`ea776c29`）は修正より前だが、修正は harness の load 経路のみで game exe の挙動には影響しない。checkpoint 再ビルドは不要（確認済み扱いにする前に実測で確認する）。
- [ ] 同期方向は scratch → vendor/new-ggpo（マイルストーン時）。本修正は vendor に対応物がないため同期対象外。

## 状態

- 統合自体は実施しない（設計判断・既定化は都度ユーザー判断）。準備記録のみ。
