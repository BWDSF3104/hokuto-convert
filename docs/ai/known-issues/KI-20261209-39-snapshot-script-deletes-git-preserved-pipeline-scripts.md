# KI-20261209-39: snapshot_runner_sources.py が git 保全済み tools/r004/pipeline スクリプトを削除する（tmp ソース消失との競合）

**Status**: 未解決（非 blocker・P2-a クローズ時に発見・git restore で復元済み・スクリプト側は未修正）
**Date**: 2026-12-09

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