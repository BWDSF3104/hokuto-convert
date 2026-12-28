# FrameDelay 8 判定 run 結果（2026-12-28）

**Date**: 2026-12-28
**ジョブ**: hist_current_ggpo_livegen_114_r11_fd8_judge（FrameDelay 8・RemoteInputHoldFrames 8・参照 ref evidence）。gate FAIL（exit:1）。

## depth 分布（post-session、loaded > E≈5501）

- seat1: rollback 行 0 件（rollback なし）。
- seat2: post-session は depth 1 のみ（loaded=6102, 6702, 7242, 8187）。最大 depth 3 は pre-session（loaded=5442）。
- depth>=4・depth>=8 の厳密 bracket は未充足。

## 参照比較

- seat2-reference は多数の capture で不一致（描画フレーム同士の統計差）。hold により seat2 の描画タイミングが ref とずれる。
- scenario-match・VS2P 照合は通過。

## 原因と次の単点変更

- FrameDelay と hold はどちらも確認到達遅延を増やさない。rollback depth は予測されていたフレーム数で決まり、同一ホスト loopback では確認が 1-3 フレームで到達するため depth が上がらない。
- 次の単点変更（推奨）: .104↔.114 の live P2P（実ネットワーク遅延）で depth>=4／>=8 を取る。loopback では depth が上がらないため、同じ条件の再投入はしない。
- 既定化・性能主張更新は厳密 gate 通過まで行わない。
