# Decision: R004 external review batch dispatch 実施方針

**Date**: 2026-12-01
**Status**: 有効
**Supersedes**: `docs/ai/decisions/2026-11-30-ps2recomp-dispatch-evidence-overlay.md` のうち「静的候補・Ghidra候補だけから generated code を大量 apply することは禁止」「実行観測なしの case/label 候補は handler table 証拠または同一 dispatch 系統の証拠がなければ原則保留」の条

## 背景

ユーザーが `I:\マイドライブ\kilo\external_review\r004-batch-dispatch-and-ghidra-recomp-plan.md` の Review 内容を取り入れるよう明示的に指示した。従来方針では runtime confirmed candidate loop を最優先としていたが、Review の静的一括監査・高確度候補一括登録・Ghidra function boundaries 再コンパイルを実施対象へ昇格させる。

## 決定

1. 静的 candidate 監査はビルドなしで最優先で実施し、候補を CSV/JSON 化する。
   - 対象:
     - `case` 生成済みで register 未登録の候補
     - `switch` 関数内で `prev=nop` または遅延スロット後に `addiu $sp, $sp, -imm` が来る候補
     - `prev=nop` 系の `jr $ra` 等のリーフ候補
     - Ghidra function start と現行 PS2Recomp function start の差分候補
   - 必須出力:
     - `addr`
     - `candidate_type`
     - `prev_op` / `cur_op` / `next_op`
     - `prev_was_delay_slot`
     - `part_file` / `enclosing_func_name` / `enclosing_func_start`
     - `has_case` / `has_label` / `is_registered`
     - `in_ghidra_csv`
     - `in_static_pointer_scan`
     - `called_by_jal_or_jalr`
     - `confidence`
     - `has_conflict`
     - `notes`

2. 一括 apply は `HIGH` 候補だけにする。
   - `HIGH` 条件:
     - `has_case=True` かつ `has_label=True` かつ `is_registered=False` かつ所属 `switch` 関数 head が log macro 以外を先頭に持たない。
     - または、`prev=nop` / 遅延スロット後 `addiu $sp, $sp, -imm` 候補のうち `in_ghidra_csv=True` または `in_static_pointer_scan=True` または `called_by_jal_or_jalr=True` のどれかが成立する。
   - `MEDIUM` / `LOW` は一括 apply しない。保留リストとして記録する。

3. apply は実行保護ゲートを優先する。
   - local `ps2EntryRunner` が実行中は `scratch/vendor/PS2Recomp` の generated / register を変更しない。
   - 変更は local runner 終了後、remote FPS job と独立に、snapshot / audit / build / run / state compare の手順で行う。
   - 一括 apply 後の run が `NON_DETERMINISTIC`、stack/regression、visual/audio 崩壊、大幅な未登録 missing target 爆発を示した場合、apply 前 snapshot へ戻す。

4. Ghidra 再コンパイルは隔離 scratch で実施する。
   - `make_ghidra_map_recompile_config.py` で Ghidra CSV を入力にした config を scratch 生成する。
   - 生成物比較は関数数、`case`/`label` 数、register 数、decode failure、unresolved JR/JALR warning、ビルド時間、到達 PC、未登録解消率で行う。
   - 隔離版が安全基準を満たすまで main `scratch/vendor/PS2Recomp` へ反映しない。

5. `PS2X_R004_DIAG_STOP` 拡張は後続オプション。
   - 現状の実装は重複排除なしと Review で確認されている。
   - 第1〜3段階の結果で候補収集効率が不足する場合だけ、同一 PC 重複除外・該当スレッド dormant 化・件数停止を scratch 実験として扱う。

## Review 数値の扱い

- 現行 scratch audit で `case` 生成済み未登録 152 件は再現した。
- 現行 scratch audit で `nop/addiu` 723 件は未再現。原因は parser が `entry_` wrapper header と instruction comment の複数空白を拾えていない可能性が高い。
- 実施前には改善 audit で 152 件、723 件、重複 0 件、union 875 件、Ghidra 差分 1,486 件を再現または反証する。再現できない数値は Review 値を正典として apply 根拠にしない。

## 関連

- `I:\マイドライブ\kilo\external_review\r004-batch-dispatch-and-ghidra-recomp-plan.md`
- `docs/ai/decisions/2026-11-30-ps2recomp-dispatch-evidence-overlay.md`
- `docs/ai/reference/r004-dispatch-candidate-loop.md`
- `docs/ai/tasks/2026-11-30-ps2recomp-dispatch-resolution-improvement.md`
