# dirty 冗長率測定結果（2026-12-29・候補クローズ）

**Date**: 2026-12-29
**判定基準（事前固定）**: 冗長率 74% 以上なら実装、未満なら候補を閉じる。

## 測定

- 計装: `PS2X_DIRTY_REDUNDANT_PROF`（既定 OFF）。write32/write64 の rdram 経路で、書き込み値が旧値と異なる場合のみ並行 bitmap をマークし、saveStateDelta で dirty ページのうち並行 bitmap にないページ数を冗長ページとして報告する。
- exe: Release LTCG（`scratch/build/rel_dirty`、58,873,344 bytes・8:30:04 JST）。GGPO loopback・VS2P・StateLoadAt 4200・target 14000・FrameDelay 8。`[dirty-redundant]` 行は 967 件出力されたが、`redundantWriteCount=0`・`changingWriteCount=0` で並行 bitmap は一度もマークされなかった。

## 判定

- write32/write64 の rdram 経路では書き込みがほとんど発生しない（rdram 書き込みは DMA 転送（memcpy）と write8/write16 経路が支配的）。計装のカバレッジ不足で冗長率は測定できなかった。
- 候補は **閉じる**。理由: (1) write chokepoint 全経路（DMA memcpy 含む）の計装が必要で、実装コストが削減見込み（未測定）を上回る。(2) dirty-page コピーは memcpy バンド幅支配（136µs）で、冗長率が 74% 未満でも 100µs 以上の削減は見込めない。
- 既定化・性能主張更新は行わない。
