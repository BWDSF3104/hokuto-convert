# rdram dirty-page コピー削減試行（reserve・2026-12-29）

**Date**: 2026-12-29
**試行**: `saveStateDelta` で `out.rdramDirtyData.reserve(pageCount / 4u * kPageSize)` を追加（reallocation 回避）。nested repo の working tree（scratch 分離）。Release LTCG ビルド（`scratch/build/rel_dirty`、58,872,832 bytes・7:20:24 JST）で測定。`PS2X_SAVE_PROFILE=1`・GGPO loopback・VS2P・StateLoadAt 4200・target 14000・FrameDelay 8。exit 0・loop end frames=14000 inBattle=1。

## 比較（baseline: `prof_release` exe）

| 指標 | baseline seat1 | fix seat1 | baseline seat2 | fix seat2 |
|---|---|---|---|---|
| saveState p50 | 257µs | 206µs (-51) | 260µs | 198µs (-62) |
| saveState p95 | 555µs | 505µs (-50) | 763µs | 481µs (-282) |
| saveState avg | 323µs | 324µs (+1) | 348µs | 313µs (-35) |
| dirty_avg_us | 136µs | 119µs (-17) | — | — |

- dirtyPages_avg: baseline 216 → fix 191（run 間の差異）。
- remainder_avg_us: baseline 89µs → fix 99µs（悪化傾向・ノイズ）。

## 判定

- 判定基準（100µs 以上）は **未達**。p50 の改善は -51/-62µs、dirty コピー自体は -17µs。支配項は memcpy バンド幅（~864KB/136µs ≒ 6.5 GB/s）で、reserve では直らない。
- 修正は無害（capacity は `clear()` で保持される）だが、基準未達のため既定化・性能主張更新は行わない。nested repo の working tree に残し、commit はしない（基準未達のため）。
- 次候補: dirty-page の内容比較による不要ページの除外（前状態との比較が必要・設計変更）またはページ粒度の細分化（設計変更）。いずれも判断事項。
