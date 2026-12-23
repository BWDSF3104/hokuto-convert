# 段 5+ 次段候補の前倒し材料（2026-12-23・judge 前準備・実装しない）

設計正典: `generator-full-localization-design.md` §3（段 5+ は段 4 と同一基準・1 件ずつ追加し各追加で judge）。段 4 pilot の `sub_001018C0` は機構実証用の対象であり、性能選定対象ではない（perfc top-48 PC 未出現・`depth-budget-table.md` §63 の stage 2 採用 3 件も harness burst 等価で 0 寄与として扱われた）。

## 候補選定方法（確定）

1. 選定は静的 read/write 件数（`stage2_candidates.txt`）でなく、judge exe の `rb-harness-perfc1200-114` の `pc_excl_top`（battle 窓の排他 share）でする。`tools/analysis/gate_judgment.py` の exclusive-share ゲート（合計 97.1µs < 400µs の単関数 pilot は STOP 判定済み・`generator-pilot-stage0-checklist.md`）を通らない関数は対象にしない。
2. 候補の境界条件: direct call・dispatchGuestBranch・relocation call・return の各境界で spill/materialize が要る関数ほど効果が薄い。`eeCheckpointDue`／`isStopRequested` のみで完結する関数は境界コストが小さい。
3. 追加順: exclusive share の高い順に 1 件ずつ。`sub_0015DB10`（perfc 13.9%・pc-shadow 候補）／`sub_00283BF0`（12.3%）／`sub_00143930`（38.7%）／`sub_0016EAD0`（15.3%）は PC share の予備証拠であり、関数単位の exclusive-share ゲート未通過のため候補確定ではない。

## 段 5 投入手順（段 4 実測後にそのまま投入）

1. `build_stage2_staging_from_live.ps1` 相当で live 生成物から staging を作り、`apply_gpr_shadow.py` で対象 1 件を影化する（generator 版の `pc_local`/境界 materialize は段 4 と同条件で未測定である点は記録する）。
2. preconvert チェック（spill 監査・等価性ゲート drift 0）→ live 適用 → smoke compile → dev precheck → force-rebuild → judge。
3. judge 後に `stage4-pilot-1018c0-measurement-plan.md` と同一の harness delta/full + 2-seat verify（mismatch=0）で判定する。p95 悪化 >100µs は不合格。
4. 1 件不合格ならその関数を除外して次候補へ（対象集合からの除外で切り戻し可能・設計書 §6）。

## 判断点

- 対象関数の追加は 1 件ずつ judge 通過が前提。既定化（全量への展開）は別途ユーザー判断。
- 段 4 の実測が pilot 失敗（400〜500µs 未達・p95 悪化）の場合は段 5+ へ進まず、設計見直しとして判断提示する。

## ゲート実測（2026-12-23・`stage5_perfc1200`・judge `11a334f2…`）

`gate_judgment.py`（harness run.log の `pc_excl_top`・単一 seat）で適格関数は 2 件のみ: `sub_00152F30`（93.0µs・part_002）＋`sub_00140BB0`（3.2µs・part_002）＝96.1µs・50% 上限 48.1µs。**GATE: STOP**（400µs 削減は理論上不可能）。exclusive 支配は `sub_001234D0`（373.4µs・blocks 23／spill 比率 40.4% で不適格）／`sub_00122F10`（336.3µs・blocks 24／spill 28.2% で不適格）に偏在するが、ブロック数・spill 比率の適格条件を満たさない。段 5 は単関数影化では 400µs 基準に届かない。次段の材料は「適格条件緩和（spill 比率・blocks 閾値の根拠再評価）」か「対象集合の複数関数同時適用」か「load 削減優先」であり、いずれも設計判断点として提示する。
