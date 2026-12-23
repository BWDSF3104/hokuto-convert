# load 削減 実装準備（2026-12-23・並行作業・実装は judge 後）

設計正典: `load-reduction-design.md`（dirty リスト＋sanity check＋全量フォールバック・env `PS2X_LOAD_DELTA_PAGES` 既定 OFF）。本書は既存実装との照合と残作業のみ。

## 既存実装との照合（2026-12-23・nested `3c67a8f`）

- dirty 記録は既に存在する: `PS2Runtime::saveStateDelta`（`ps2_runtime.cpp:7336`）が `g_ps2RdramDirtyBitmap`（`ps2_memory.cpp:21`・write chokepoint 記録）から `GameState::rdramDirtyPages`／`rdramDirtyData`（`ps2_runtime.h:889-891`）へ dirty ページを収集し bitmap を消費する。
- 部分復元も既に存在する: `PS2Runtime::loadStateDelta`（`ps2_runtime.cpp:7386`）は `rdramDeltaEncoded` の delta を「現行 rdram == delta の base」の契約で dirty ページだけ上書きし、`restoreStateExceptRdram` は `applyRemainder` のときのみ実行する。`PS2X_PAGE_DIFF_BASE`（既定 OFF・`loadStateBaseDiff`）も同型の base-diff 復元を持つ。
- 支配項は `loadState`（`ps2_runtime.cpp:7101`）の 32MB 全量 `memcpy`。`loadState` は full/base エントリの復元で使われる（例: `ggpo_session.cpp:1517` `loadState(*baseState)`）。

## 残作業（実装準備の結論）

1. `loadState` に `PS2X_LOAD_DELTA_PAGES`（cached bool・既定 OFF）の分岐を追加し、delta チェーンが利用可能で dirty リストの範囲が anchor の実内容と一致（sanity check）する場合のみ `loadStateDelta` 相当の部分復元を使い、照合不一致・チェーン不成立時は現行全量 `memcpy` へフォールバックする。フォールバック発火数を計測ログに残す。
2. `restoreStateExceptRdram`（残り ~500µs）は単独計測が未実施のため、実装前に `loadState` 分解計測で帰属を確認する（推定値のまま削減効果を主張しない）。
3. 検証順序は設計書 §4 の固定順（dev precheck → judge → harness 両モード → 2-seat verify → load 実測 off/on）。ON/OFF 決定論不一致は即時 OFF 復帰。

## 判断点

- 既定化は別途ユーザー判断（設計書 §4）。
- sanity check の照合方法（ページ範囲の検証範囲・コスト上限）は実装時に設計確定が必要なため、実装着手前に判断提示する。
