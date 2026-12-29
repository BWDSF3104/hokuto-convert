# GGPO accessor は既に実装済み（2026-12-29）

**Date**: 2026-12-29

## 実査結果

- `ggpo_get_socket` は `scratch/ggpo_build_test/src/lib/ggpo/main.cpp:39` に実装済みで、`src/include/ggponet.h:334` に宣言済み。
- `ggpoStun::query(ggpo_get_socket(_session), ...)` は `ggpo_session.cpp:782` で既に配線済み（`PS2X_GGPO_NAT_MODE=punch` ゲート・start_session 返却直後の idle 窓・診断段階）。
- したがって「GGPO ライブラリ改変でソケット公開＋STUN 共有が前提」は既に満たされている。追加パッチは不要。

## 残る配線（設計判断）

- STUN 観測結果を MQTT 公告に載せる配線（現状はログのみ）。
- MQTT 受信時パンチ（相手公告受信直後の session 開始）。
- これらは `ggpo_session.cpp` のフロー変更であり、設計判断事項として記録する。既定 OFF・既定挙動不変を維持する。
