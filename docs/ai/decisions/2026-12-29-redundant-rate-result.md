# dirty 冗長率測定結果（2026-12-29）

**Date**: 2026-12-29

## 測定

- fast-write chokepoint 計装版 prof Release exe（nested `70e46eb`）・GGPO loopback・VS2P・StateLoadAt 4200・target 14000・FrameDelay 8・PS2X_DIRTY_REDUNDANT_PROF=1。
- 1698 件の [dirty-redundant] 報告（両 seat 同値・loopback）。
- dirtyPages 合計 270,659・redundantPages 合計 147,036 → **冗長率 54.33%**。

## 判定

- 判定基準 74% 未達（54.33%）。値変化判定の実装は行わず、候補を閉じる。
- 測定不能ではなく実測による閉じ（fast-write chokepoint 計装で全書き込み経路を捕捉）。
- 次手は `2026-12-29-speedup-next-candidates.md` の A（コピー量削減）／B（差分粒度）／C（並列化）から設計判断する。
