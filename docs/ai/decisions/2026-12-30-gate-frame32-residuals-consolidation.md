# gate 残条件と frame32 統合条件の整理（2026-12-30・実施しない）

**Date**: 2026-12-30

## gate PASS の範囲

- タグ `gate-pass-20261229-vs2p-depth7`（commit `2e005ded`）は VS2P・depth>=4・depth 7 bracket・表示正常の証跡。
- 性能主張・既定化の根拠ではない。depth>=8 は `GGPO_MAX_PREDICTION_FRAMES (8)` の構造上限で不可（予測上限変更はしない）。

## 残条件（実施しない）

### PS2X_LOAD_DELTA_PAGES 既定化

- 残条件: 既定条件（BASE_INTERVAL 10）で ON が OFF を上回る測定、baseDiffLoad 適用率の十分性、決定論ゲート再確認。
- 現状: ON は遅い（seat1 4627/7894 vs OFF 3817/5620 µs）。既定化は都度ユーザー判断。

### 性能主張更新

- 残条件: saveState p50/p95 の 100µs 改善を同一シナリオ・同一 exe で測定すること。
- 現状: IOP restore・spu2.ram skip・dirty コピー削減・候補 B はいずれも未達／閉止。

### frame32 統合

- 修正: harness の `rbLoad` 分岐 1 行（nested `4d4b2b9`）。full/delta 両モード再検証済み、checkpoint 影響なし、vendor/new-ggpo には harness がない。
- 残条件: 統合判断はユーザー判断。vendor 反映不要、checkpoint 再ビルド不要。

## 判断点（内容・選択肢・根拠・リスク・戻し方・止まるもの）

| 判断 | 選択肢 | 根拠 | リスク | 戻し方 | 止まるもの |
|---|---|---|---|---|---|
| LOAD_DELTA_PAGES 既定化 | 既定 ON / 現状 OFF 維持 | 既定条件で ON が遅い | 既定化で load が悪化する | env 既定値の復旧 | 測定完了まで既定化しない |
| 性能主張更新 | 更新 / 更新しない | 100µs 改善証跡が未達 | 根拠なき主張 | 主張文書の復旧 | 100µs 改善まで更新しない |
| frame32 統合 | nested 保持のみ / vendor 反映 | harness が vendor に不在 | 不要な反映で差分が増える | nested commit の保持 | ユーザー判断まで統合しない |
| mainline 統合 | scratch 保持 / mainline 反映 | scratch 改変は mainline と分離 | 混入で回帰 | scratch への復旧 | 明示指示まで統合しない |

## 結論

- 既定化・性能主張更新・mainline 統合・frame32 統合は自己判断で実施しない。整理のみ。
