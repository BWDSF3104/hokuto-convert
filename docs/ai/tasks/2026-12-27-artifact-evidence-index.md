# 成果物・エビデンス索引の導入

**Status**: 完了
**Date**: 2026-12-27
**Next Action**: 差分を確認し、索引・スクリプト・記録のみをcommit（pushなし）。18日build完了通知が来たら優先

## 意図 / 背景

- ユーザー実測前提: scratchは343,554ファイル／92.36GiBで再帰列挙だけで47.5秒、docs/ai/tmpは7,207ファイル／6.26GiB。gitignoreのためgit索引が効かない。
- evidenceは55ディレクトリでsummary.txtは3/55、manifest.jsonは53/55。横断索引がなく、current-task.tsvは成果物パスの機械可読参照になっていない。
- 18日buildの完了通知を優先し、待ち時間の並行作業として索引を導入する。既存evidenceは書き換えず、新しいevidence・scratch成果物後に再生成する。
- archive_memory_bank.pyのdry-runは817 actionを計画したが、既存入力を含む無関係な削除・移動も含まれるためapplyしない。今回のcommit対象外とする。

## 調査結果 / 変更内容

- 索引源を evidence/*/summary.txt、evidence/*/manifest.json、scratch直下ディレクトリ名・mtimeに限定する。再帰列挙は行わない。
- `tools/analysis/artifact_index.py`を実装し、出力を `docs/ai/artifact-index.jsonl` のJSONLとした。全語AND部分一致クエリと`json`/`paths`/`count`出力を実装する。
- summary無しのevidenceはmanifestから索引側で補完する。既存evidenceは書き換えない。
- `tools/run/run_with_artifact_index.ps1`をcompletion wrapperとして追加し、evidence最終化・visual gate・汎用job完了を包む。既存の未コミットevidence scriptは変更しない。
- `tools/build/source_manifest.py`のmanifest/sidecar完了後と、`tools/run/online_battle_start.ps1`の判定前に索引再生成を組み込んだ。`probe_battle_run.ps1`はonline経路へ委譲する。
- 恒常ルールを `docs/ai/rules/artifact-evidence-index-rule.md` に記録し、`docs/ai/memory-bank-guide.md` から参照できるようにした。

## Verification

- 初回生成: `records=295`、`evidence_directories=55`、`evidence_with_summary=3`、`evidence_with_manifest=53`、`evidence_summary_from_manifest=50`、`scratch_directories=240`。
- 代表クエリ `current single`: `count=1`、結果は `evidence/current_single_evidence_20261226b`。
- 代表クエリ `r013`: `count=34`。先頭は `scratch/r013_check_13700`、`scratch/r013_check_8000`、`scratch/r013_check_9000`。
- `python -m py_compile tools/analysis/artifact_index.py tools/analysis/tests/test_artifact_index.py tools/build/source_manifest.py`: PASS。
- `python -m pytest tools/analysis/tests/test_artifact_index.py -v`: 5 passed。bounded source、manifest補完、ANDクエリ、missing index、completion wrapperのexit保持を確認。
- `pwsh -NoProfile -File docs/ai/tmp/parse_ps1_file.ps1 -Path tools/run/online_battle_start.ps1`: `parse_ok`。wrapperの`-Help`も正常。
- archive_memory_bank.pyはdry-runのみでapplyせず、817 actionの計画を今回のcommit対象外とした。
- commit=`30168420340f028ac579e235bbff6204ae2659ca`（10 files、pushは実施していない）。commit内のcurrent-task.tsvは新規行1件のみで、既存working-tree差分はコミットしていない。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
