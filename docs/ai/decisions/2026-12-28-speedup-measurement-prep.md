# 高速化候補の測定実行準備（2026-12-28）

**Date**: 2026-12-28
**状態**: 準備のみ。実施は gate 判定後・.114 が空いてから。

## 測定実行（投入可能な形）

| 候補 | env | シナリオ | 判定基準 |
|---|---|---|---|
| IOP restore 計装 | `PS2X_IOP_RESTORE_PROF=1` | GGPO 2-seat・StateLoadAt 4200・target 24000（既定条件） | restore 間隔平均 10 フレーム以上かつ restore 処理 100 µs 以上なら採用候補 |
| spu2.ram 省略 probe | `PS2X_SPU2_RAM_SAVE_SKIP=1` | 同一シナリオ（ON/OFF 比較） | save 削減 100 µs 以上かつ決定論ゲート PASS なら採用候補 |

- profile は `load-delta-pages-default-on/off-114` の構成を流用し、env のみ差し替える（runOnly・共有 Release exe）。
- 決定論・表示の確認: harness PASS と Release・同一シナリオ参照比較（VS2P）。

## 記録形式（1 枚比較）

| 候補 | step p50/p95 | save p50/p95 | load p50/p95 | 削減量 | 判定 |
|---|---|---|---|---|---|
| baseline（既定 OFF） | | | | - | - |
| IOP restore 計装 ON | | | | | |
| spu2.ram skip ON | | | | | |

既定化・性能主張更新は厳密 gate 通過まで行わない。
