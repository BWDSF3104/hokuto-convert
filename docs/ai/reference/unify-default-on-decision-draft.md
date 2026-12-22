# unify 既定化判断材料（草案）

目的: fixed2（`f2bc5729…`）の全ゲート合格後に、unify 生成物への既定化（生成器一本化の本流化）を判断するための材料を 1 文書に集める。**判断自体は検証完了後・ユーザー判断**。本文書は判断材料のみで、既定化の実施を意味しない。

## 検証結果の置き場

- 詳細実測: `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md`（`unify_fixed2_judge` の manifest・harness 両モード・`unify-fixed-verify-114` の battle 成立・決定論・step 比較を §6.12x に記録）。
- ゲート実証: `docs/ai/reference/generated-switch-gate.md`（旧 unify FAIL・fixed1 FAIL・fixed2 PASS・ドリフト内訳）。
- 現在地: `docs/ai/current-task.tsv`（`task_manager` 経由のみ更新）。

## 合格基準（fixed2 全ゲート）・実測結果（§6.132・2026-12-22）

1. judge manifest: vendor `e984ebb`・generated `f2bc5729…`・flagcheck PASS。**PASS**（exe 58,816,000B）。
2. harness 両モード PASS（`rb-harness-114` delta・`rb-harness-full-114` full・1200 frames・`first_mismatch_frame=-1`）。**PASS**（delta depth 1/8 p50 7,524.4/17,084.2µs・full 5,256/32,592.4µs）。
3. `unify-fixed-verify-114` で `verify_battle_established.py` PASS（両 seat `inBattle=1`・timing `n>0`・checksum 件数 >0）。**PASS**（両 seat）。
4. 決定論: `checksum_seat_compare.py` seat mismatch=0。**PASS**（3,002 frames）。
5. step p50/p95 が stage 1（4,028/4,019µs）と同等（±5% 以内目安）。**PASS**（4,183/4,837µs）。

## stage 1 との性能比較表（検証後に記入）

| 指標 | stage 1（`d69fed95`） | fixed2（`f2bc5729`） |
|---|---|---|
| step p50（µs） | 4,028 / 4,019（stage1-verify-114） | 4,183（unify-fixed-verify-114） |
| harness depth 1 p50（µs・delta） | 7,480.3（timing-fix judge） | 7,524.4（unify_fixed2） |
| harness depth 8 p50（µs・delta） | 17,039.1（timing-fix judge） | 17,084.2（unify_fixed2） |
| load p50（µs） | 4,278–6,156（n=3–25・要再測） | 未再測（page-diff 再測で取得予定） |
| seat mismatch | 0（3,002 frames） | 0（3,002 frames） |

## 戻し手順

1. `scratch/genproof_unify_backup_live`（stage 1 `d69fed95`）を `install_unify_parts.ps1 -Restore` で復元（live generated を上書き）。
2. judge（`unified-release-ltcg-judge-114`）で manifest を確認。
3. harness 両モード PASS を確認してから通常 run に戻す。

## 判断に必要な未確認点

- fixed2 の step が stage 1 と同等か（entry エイリアス→`dispatchGuestBranch` 化による性能差の有無）。
- 2-seat での battle 成立・決定論の実測（harness では検出できない回帰系統）。
- unify 既定化後の stage 2 変換が template 側に追随できるか（`split_parts`＋`apply_stub_overlay`＋`apply_entry_case_augment` の再生成手順）。
