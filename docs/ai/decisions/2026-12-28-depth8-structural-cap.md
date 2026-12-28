# depth>=8 の構造的上限（2026-12-28）

**Date**: 2026-12-28

## 実物

- `ggpo_session.cpp:502`: `return 4; // < GGPO_MAX_PREDICTION_FRAMES (8): act before rc=4`
- GGPO の最大予測フレームは 8 で、rollback depth は予測フレーム - 1 = 最大 7。
- FrameDelay 8・9・hold 8・9 のいずれでも post-session depth は 7 で定着した（live P2P・loopback とも）。
- LAN の RTT は平均 1ms（ping 実測）で depth の上限ではない。

## 結論

- depth>=8 の厳密 bracket は現在の GGPO 設定では構造上取れない。depth>=4 は live P2P で充足済み。
- depth>=8 を取るには `GGPO_MAX_PREDICTION_FRAMES` を上げる設計変更が必要（アーキテクチャ変更のため記録のみ・実施しない）。
- 既定化・性能主張更新は厳密 gate 通過まで行わない。
