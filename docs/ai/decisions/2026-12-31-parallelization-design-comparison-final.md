# 並列化の設計比較（最終報告・2026-12-31・判断4決定: 設計比較まで、実装しない）

**Date**: 2026-12-31

## 前提（実測・構造）

- 支配項は saveStateDelta の dirty コピー。prof Release 実測: dirty 約 136µs、remainder 約 102µs、dirtyPages_avg 216 ページ（4KB ≒ 864KB）。chunk64 測定（同一シナリオ・同一 exe）では OFF dirty 平均 106µs、ON（64B チャンク）126/130µs、p95 は ON が約 180〜190µs 悪化で候補は閉止済み。
- 現行構造（`scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp`）: bitmap スキャン（`ps2DirtyPageCount()` = 8,192 ページ）→ `out.rdramDirtyPages.push_back(page)` と `out.rdramDirtyData.insert(out.rdramDirtyData.end(), src, src + kPageSize)` の逐次 append（約 7901 行）。load 側は `rdramDirtyPages` の順序通りに `rdramDirtyData` を直列復元する。
- 帯域換算: 864KB / 136µs ≒ 6.35 GB/s。単一コア memcpy の帯域に近い可能性があり、並列化の限界はメモリ帯域側にある。

## 設計比較

| 観点 | 並列化（dirty コピーの多スレッド化） |
|---|---|
| 期待効果 | 理想上限は dirty 約 136µs → 4 スレッドで約 34µs（帯域が無制限なら）。実効はスレッド起動・同期・帯域飽和で大きく減る見込み。100µs 改善基準は「dirty がほぼ全消し」相当で、達成は楽観的でない |
| 実装規模 | 中。永続スレッドプール（毎 save のスレッド生成は起動コストで効果を消す）、事前予約バッファ（append 直列化を避けるため）・固定オフセットへの disjoint memcpy、env ゲート既定 OFF、ハーネス検証が必要 |
| 決定論リスク | コピー内容そのものは決定的（ソース範囲は disjoint、宛先オフセット固定）。ただし `rdramDirtyPages` の順序を保持しないと load の直列復元が壊れる。プール寿命・例外安全・rollback 再入時の安全性も要確認 |
| 判定方法 | chunk64 と同じ手順: 同一シナリオ・同一 exe、VS2P 標準形、FrameDelay 8、TargetFrames 14000、`PS2X_SAVE_PROFILE=1` のみ。saveState p50/p95 が両 seat で 100µs 改善し load n>0、rb-harness full/delta 両モード PASS |

## 比較上の注意

- chunk64 の悪化は bitmap 全走査（524,288 エントリ）のコストと推測される（実測の差のみで原因認定しない）。並列化はスキャン自体にも効く可能性があるが、効果は未確定。
- reserve だけの試行は dirty 平均 -17µs（136→119µs）で 100µs 基準未達。並列化はその延長ではなく別構造の変更。
- 並列化は「dirty コピー」という 1 経路だけが対象で、remainder（約 102µs）には効かない。saveState 全体の改善は dirty 分の削減に限られる。

## 結論

- 判断4決定どおり、設計比較までとし実装しない。現時点で着手する根拠（期待効果が基準を満たす見込み）は実測で裏付けられていない。
- 再開条件: dirty 占有率の増加、または事前予約・スキャン分離の計装で並列化余地が定量化された場合。既定化・性能主張更新は行わない。
- superseded（ユーザー決定 2026-12-31 01:59 JST）: 並列化は実装せず閉じる（`2026-12-31-parallelization-closed-by-user.md`）。台帳: `docs/ai/deferred-ledger.md`。
