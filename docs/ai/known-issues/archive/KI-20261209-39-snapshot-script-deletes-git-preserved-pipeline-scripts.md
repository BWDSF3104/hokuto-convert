# KI-20261209-39: snapshot_runner_sources.py が git 保全済み tools/r004/pipeline スクリプトを削除する（tmp ソース消失との競合）

**Status**: 解決済み（2026-12-09・ユーザー指示によりスクリプト修正・検証済み・archive へ移動）
**Date**: 2026-12-09

## 解決内容（2026-12-09）

- **修正**: `tools/r004/snapshot_runner_sources.py` の rmtree 対象から `tools/r004/pipeline`（dest_tools）を除外し **merge 方式に変更**（tmp の r004_*.py / r010_*.py / ps2recomp_*.py を上書きコピーするが、既存ファイルは削除しない）。他 5 ディレクトリ（runner_sources/generated・runner・vendor_runtime・runner_config/watch・harvest）はソースが scratch（恒久）のため rmtree＋再生成 semantics を維持。
- **併記修正**: stale な tmp ソース `docs/ai/tmp/r004_external_review_plan_audit.py` のパスを `scratch/vendor/...` → `scratch/vendor_unified/...` に更新（merge の上書きコピーで git 版が stale 版に regress する問題を排除。修正後 tmp と git HEAD 版は content 一致）。
- **検証**: 修正後スクリプト再実行 → `snapshotted_files=663`（従来 598 + pipeline 保全分 ~65）・pipeline `.py` 68 本すべて存在・`git status` で tools/r004/pipeline および runner_sources の **D（削除）ゼロ**・runner_sources 再生成は committed 状態と無差分。LF/CRLF による phantom M のみ（autocrlf=true・content 同一・git restore で解消）。
- **残存リスク（未対処・許容）**: merge 方式のため pipeline は「追加のみ・削除なし」になる。tmp 側でスクリプトが更新されても dest は上書きコピーされるが、**git 保全済みで tmp から消えたスクリプトは永久に残る**（意図どおり）。他ディレクトリ（watch/harvest）のソース（scratch 側）が将来 cleanup された場合は同種の問題が起き得るが、現状ソースは恒久 scratch に存在するため不発生。

## Symptom

P2-a クローズ手順（r004-snapshot-canonical-source-rule: source 編集後 `python tools/r004/snapshot_runner_sources.py` → 検証 → commit）で snapshot 実行すると:
- `tools/r004/pipeline/` の **tracked スクリプト約 60 本が working tree から削除**（git status D）。
- 既存 tracked 1 本（`r004_external_review_plan_audit.py`）が **stale な tmp コピーで上書き**（HEAD は `scratch/vendor_unified/...` パス・tmp コピーは 2026-12-01 付で削除済み旧ツリー `scratch/vendor/...` を参照 = リグレッション）。
- `docs/ai/tmp` 側の r004_*.py は 3 本のみ（7 日 archive ルールで残りが削除済み・snapshot 出力は "picked_scripts=3"）。

## 機構

- snapshot ルール上 `tools/r004/pipeline/` は snapshot 出力先（`docs/ai/tmp/r004_*.py` から `snapshot_runner_sources.py` が rmtree + 再生成）。
- 一方 tmp は global 規約の 7 日 archive 対象で消える。snapshot スクリプトは git 保全状態を考慮せず rmtree するため、tmp ソースが消えた pipeline スクリプトは tracked でも削除される。
- 2026-11-29 の先行例（harvest ファイル直接作成 → 次回 snapshot で削除 → 削除を commit して整合）とは異なり、今回は **canonical な解析ツール群の意図しない大量削除**。

## 影響と対応（2026-12-09）

- P2-a commit には含めず `git restore tools/r004/pipeline/` で HEAD 状態に復元済み（削除 + stale 上書き both 解消）。
- tmp 由来の新規 2 本（`r004_runtime_return_stub_candidates.py` / `r004_runtime_return_stub_historical.py`・return-stub batch 系統）は untracked のまま残置（データ損失なし・commit 判断は R004 系統側）。
- **再発条件**: 誰かが snapshot_runner_sources.py を再実行すると同じ削除が再発する。

## 提案（未実施・別判断）

- snapshot スクリプト側で `tools/r004/pipeline/` の扱いを修正: (a) rmtree せず tmp 存在分のみ merge、(b) pipeline を snapshot 出力先ではなく canonical（tools/ 扱い・AGENTS.md の「正典: tools」に合わせる）、(c) 削除前に git tracked 状態との diff を警告。
- ルール文書（r004-snapshot-canonical-source-rule.md）の「snapshot 出力先」一覧との整合も要確認。