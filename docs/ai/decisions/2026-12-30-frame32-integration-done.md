# frame32 統合完了（2026-12-30・ユーザー決定）

**Date**: 2026-12-30 10:57 JST

## 統合内容

- nested `4d4b2b9` の `rbLoad` 1 行修正は nested HEAD（`5efba10`）に既に入っている。
- `vendor/new-ggpo` には rb harness がないため vendor 対応は不要。checkpoint exe への影響なし。

## 検証（決定論・表示・性能を分離）

- 決定論: rb-harness full（`rb_harness_frame32intfull_delta0.json`）`pass=true`、`first_mismatch_frame=-1`、`load_failed=false`。delta（`rb_harness_frame32intdelta_delta1.json`）も同結果。
- 表示: harness 専用修正で表示経路に触れない。既存 gate PASS（`gate-pass-20261229-vs2p-depth7`）が表示の正常参照として維持される。
- 性能: 性能測定は行わない（frame32 は harness の load 経路のみ）。

## 戻し方

- 問題が出た場合は nested `main.cpp` の 1 行を revert する。

## 未実施

- 既定化・性能主張更新・mainline 統合は行わない（判断1）。
