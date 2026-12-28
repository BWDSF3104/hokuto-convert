# 既定条件 ON/OFF load 比較結果（2026-12-28）

**Date**: 2026-12-28
**条件**: BASE_INTERVAL=10（既定）、StateLoadAt 4400、target 24000、同一シナリオ。

## 数値

| | ON（seat1） | ON（seat2） | OFF（seat1） | OFF（seat2） |
|---|---|---|---|---|
| load p50 | 4,627 µs | 4,903 µs | 3,817 µs | 3,931 µs |
| load p95 | 7,894 µs | 7,436 µs | 5,620 µs | 7,508 µs |
| load n | 225 | 196 | 271 | 219 |
| baseDiffLoad | 549 | 516 | - | - |
| fallback | 0 | 0 | - | - |

## 判定（既定化基準 4 条件）

1. 既定条件での ON/OFF 比較: **不成立**。ON は OFF より p50 で 810/972 µs 遅い。削減は確認できない。
2. baseDiffLoad 割合: ON で load の約 2.4 倍の回数（549/225、516/196）だが、load 自体が遅いため意味がない。
3. fallback: 0（維持）。決定論ゲート: full/delta 両モード PASS（維持）。
4. 表示確認: Release で正常（dense capture 17/19 描画）。

**結論: 既定化は行わない（既定 OFF 維持）。** 基準 1 が不成立のため。
