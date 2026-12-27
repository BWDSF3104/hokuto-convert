# r5／r7 の rollback depth 分布と depth 4／8 シナリオ条件（2026-12-28）

**Date**: 2026-12-28
**根拠**: `run_summary.json` の `rollback_events`（r5・r7）

## 分布

- r5（FrameDelay 8・密 capture 6400-6800）: seat1 post-session 0 件、seat2 post-session 0 件（全 rollback が session 前）。depth>=4／>=8 の post-session event は発生していない。
- r7（FrameDelay 2・密 capture 6400-7200）: seat1 post-session 2 件（loaded=6321 depth=1・loaded=6516 depth=3）・seat2 post-session 1 件（loaded=8376 depth=1）。depth>=4／>=8 は発生していない。密 capture 範囲（6400-7200）に入ったのは loaded=6516（depth 3）のみで、depth 条件は満たさない。

## 結論

- 同一ホスト loopback では post-session depth はネットワーク遅延で決まり、frame delay では増えず、むしろ 8 にすると rollback が消える（r5）。depth>=4／>=8 の post-session event は現行シナリオでは発生しない。
- depth 4／8 bracket を取るための具体案:
  1. **異機種 P2P（.104↔.114）**: 実 LAN 遅延で depth 4-8 が出る可能性が高い。seat1 を .104（GUI・実コントローラ）／seat2 を .114 に分ける cross-machine evidence が必要（現行 `ggpo_battle_evidence_run.ps1` は同ホスト 2 seat 前提のため、PeerHost 指定の拡張が必要）。
  2. **遅延注入**: GGPO の peer 遅延を人工的に与える手段（現行 env に無し）。実装は新規機構のため判断点。
  3. **入力分岐強化**: 予測が外れやすい入力パターン（急変）で rollback 発生頻度を上げるが、depth は遅延次第のため単独では depth 4／8 を保証しない。
- 決定論の深い rollback 正しさは harness DeepBack（depth 32）で担保済み。depth 4／8 の視覚 bracket は上記 1（異機種 P2P）が現実的な経路。新しい run は measure 完了後に投入する。
