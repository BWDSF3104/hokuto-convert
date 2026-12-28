# 対戦ルート参照（r9）と現行（r10）のシナリオ条件差分（2026-12-28）

**Date**: 2026-12-28

| 条件 | r9（参照） | r10（現行） | 一致 |
|---|---|---|---|
| mode | ggpo_2seat | 同一 | ○ |
| target_frames | 14000 | 同一 | ○ |
| capture フレーム | 807 点（6400-7200 全フレーム＋標準） | 同一 | ○ |
| StateLoadAt / asset | 4200 / `asset_vs2p_charselect_p2.bin`（既定） | 同一 | ○ |
| 入力スクリプト | p1/p2（既定・hash 一致） | 同一 | ○ |
| nav | `-NoNav`（evidence run 既定） | 同一 | ○ |
| seat 構成 | 2 seat・FrameDelay 2 | 同一 | ○ |
| 決定論 | SCHED_DETERMINISTIC=1（online 既定） | 同一 | ○ |
| 注入機構 | InputDelayFrames 8 | RemoteInputHoldFrames 8 | 差分（実験対象） |

- シナリオ条件（上記 8 項目）は一致。差分は注入機構のみで、表示比較の参照として r9 は有効。
- 取り直し手順は不要（同一シナリオ）。r10 の gate は参照比較（r9）＋シナリオ照合で判定する。
