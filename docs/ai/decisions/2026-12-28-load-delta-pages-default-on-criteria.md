# PS2X_LOAD_DELTA_PAGES 既定化の判定基準（2026-12-28）

**Date**: 2026-12-28
**状態**: 基準のみ。既定化は実施しない（都度ユーザー判断）。

## 現状の証拠

- load 実測（`load_delta_pages_measure`）: seat1 load p50 5,438 µs、seat2 5,599 µs。条件差あり（BASE_INTERVAL 60 vs 既定 10、dirty_pages 616/625 vs verify 381、baseDiffLoad は load の約半分、n 小）。削減を証明しない。
- frame32 修正後: full／delta 両モード `first_mismatch_frame=-1`（正確性確認済み）。

## 既定化に必要な追加実測

1. 既定条件（BASE_INTERVAL 10・既定 dirty_pages・十分な n）での load p50/p95/p99 の ON/OFF 比較。削減が統計的に確認できること。
2. baseDiffLoad の割合が実運用で十分な水準にあること（full anchor load の割合を分けて報告）。
3. fallback（`fallback n=0` の再確認）と full モードの決定論ゲート（harness PASS）の維持。
4. 表示の確認（Release exe・同一シナリオ参照比較）。

上記 1-4 を満たすまで既定 OFF を維持する。
