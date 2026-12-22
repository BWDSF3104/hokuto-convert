# harness 失敗時二分手順

harness（`PS2X_RB_HARNESS=1`）が FAIL（exit≠0・`first_mismatch_frame`≠-1・`load_failed=true`・depth サンプル欠落）した場合、新規の既定化・横展開を止め、以下の順序で env 切り戻し二分を行う。

## 切り戻し順序（影響の大きい既定 ON 項目から）

| 順 | 項目 | 既定 | 切り戻し（env） |
|---|---|---|---|
| 1 | セマンティック新形式（scheme b） | ON | `PS2X_SEMANTIC_STATE=0`（旧形式） |
| 2 | page-diff base | OFF | 既定 OFF のため通常は対象外（ON 試験時のみ `PS2X_PAGE_DIFF_BASE=0`） |
| 3 | base delta（anchor 32） | ON | `PS2X_GGPO_BASE_INTERVAL=10` または delta 無効化相当 |
| 4 | remainder delta | ON | `PS2X_REMAINDER_DELTA=0` |
| 5 | remainder F1 | ON | `PS2X_REMAINDER_F1=0` |
| 6 | code region delta | ON | `PS2X_CODEREGION_DELTA=0` |
| 7 | IOP CDVD delta | OFF | 既定 OFF のため通常は対象外 |
| 8 | SPU2 RAM save skip | ON | 該当 env を OFF に（実装時の env 名を確認） |
| 9 | shadow 変換（生成物側） | 生成物 | env 切り戻し不可 → 生成物差し替え（`scratch/genproof_parts_prephase3` 起点のパイプライン再生成） |

## 判定表

- 切り戻し 1 件で PASS → その項目が原因候補（harness の depth 別・first_mismatch を記録し、修正 or 既定 OFF 化を判断）。
- 切り戻し 2 件目で PASS → 1 件目は無罪・2 件目が原因候補。
- 全項目 OFF でも FAIL → 生成物（shadow 変換含む）または harness 自体の問題。生成物を `d3641cfe`（shadow 前）へ差し替えて再実行し、PASS すれば生成物側、FAIL なら harness 側の起因と分類する。
- 同じ失敗が 2 回目に出たら再投入を止め、原因を分類してから再開する（recurrence-prevention-rule）。

## 実行

各切り戻しは `tools/rollback_gate/run_rb_harness_114.ps1`（または dev exe の `docs/ai/tmp/run_rb_harness_local.ps1`）に該当 env を追加して実行する。delta/full 両モード（`PS2X_RB_HARNESS_DELTA=1`／`0`）で確認する。
