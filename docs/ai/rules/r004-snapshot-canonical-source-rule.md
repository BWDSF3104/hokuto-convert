# Rule: R004 runner snapshot の正典方向

**Status**: 有効（恒久ルール）

## 結論

- `scratch/vendor_unified/PS2Recomp/` は PS2Recomp runner の **実行・ビルド用 scratch 編集元** である。
- `runner_sources/`・`runner_config/`・`tools/r004/pipeline/` は `tools/r004/snapshot_runner_sources.py` が scratch/vendor_unified/docs tmp から生成する **main 側保存 snapshot** である。ただし `tools/r004/pipeline/` は **merge 方式**（KI-20261209-39 修正・2026-12-09 ユーザー指示）: rmtree せず、tmp スクリプトを上書きコピーするが既存ファイルは削除しない（tmp ソースは 7 日ルールでエフェメラルなため）。
- main 側 snapshot は git 上の正典成果物だが、**snapshot 出力先だけを直接編集・追加する運用は禁止**である。同じファイルは次回 snapshot で削除・再生成されうる。

## 実際に起きた失敗

- `tools/r004/snapshot_runner_sources.py` は対象ディレクトリを `shutil.rmtree()` で削除してから再生成する。**ただし `tools/r004/pipeline/` は例外**: 2026-12-09 に merge 方式へ変更済み（KI-20261209-39 修正・git 保全済みスクリプトの削除事故に対するユーザー指示）。他 5 ディレクトリ（runner_sources/generated・runner・vendor_runtime・runner_config/watch・harvest）は rmtree＋再生成のまま。
- そのため、以下のような「snapshot 出力先に直接置いたファイル」は snapshot 操作で失われやすい。
  - `tools/r004/pipeline/r004_filter_applied_candidates.py` を pipeline 直下に作っていたケース
  - `runner_config/harvest/r004_run90_harvest_summary.txt` を harvest 直下に作っていたケース
- 正しくは、snapshot が拾う入力側（`scratch/`・`docs/ai/tmp/`・`scratch/vendor_unified/`）に置き、snapshot 経由で tracked snapshot へ反映する。

## 必須運用

1. C++ source・generated dispatch・register table の編集は `scratch/vendor_unified/PS2Recomp/...` で行う。
2. main 側 `runner_sources/...` は snapshot として扱い、直接編集しない。編集が必要なら vendor scratch 側を編集する。
3. source 編集後は `python tools/r004/snapshot_runner_sources.py` を実行し、直後に audit/build/selftest 検証して commit/push する。
4. snapshot 前に、snapshot 先ディレクトリへ入力側から再生成できないファイルが残っていないか確認する。残っている場合は先に scratch/docs tmp/vendor の正しい入力側へ移動する。
5. upstream vendor repo（`ran-j/PS2Recomp`）へは push しない。vendor clone の local commit は scratch 用安全策であり、main repo snapshot が正典である。
6. 実行には `scratch/vendor_unified/PS2Recomp` 側が必要である。main snapshot だけを更新しても build には反映されない。restore する場合は main snapshot から vendor scratch へコピーする。

## 恒久ファイルの置き場

### safe: snapshot で消えない場所

- `docs/ai/rules/`
- `docs/ai/reference/`
- `docs/ai/decisions/`
- `tools/r004/` 直下（例: `tools/r004/audit_register_symbols.py`, `tools/r004/test_audit_register_symbols.py`, `tools/r004/r004_filter_applied_candidates.py`）

### snapshot 入力側へ置くべき場所

- `scratch/*.watch.json` → `runner_config/watch/`
- `scratch/r004_candidates_diag*.txt` → `runner_config/harvest/`
- `scratch/r004_candidates_diag*_summary.txt` → `runner_config/harvest/`
- `docs/ai/tmp/r004_*.py` → `tools/r004/pipeline/`

### 直接編集を禁止する snapshot 出力先

- `runner_sources/generated/`
- `runner_sources/runner/`
- `runner_sources/vendor_runtime/`
- `runner_config/watch/`
- `runner_config/harvest/`
- `tools/r004/pipeline/`

## 推奨コマンド順

```text
# 1) source 編集は scratch/vendor_unified 内で行う。

# 2) snapshot 更新
python tools\r004\snapshot_runner_sources.py

# 3) 検証
python tools\r004\test_audit_register_symbols.py
python tools\r004\audit_register_symbols.py --candidate runner_config\harvest\r004_candidates_diag49_50_applied.txt

# 4) commit/push（main repo）
git add -A
git commit -m "..."
git push origin <branch>
```

## 判断基準

- 「実行するコード」の編集元は vendor scratch。
- 「git 保存された正典」は main snapshot。
- 「snapshot 出力先」は編集入口にしない。

## candidate file の生成タイミング（2026-11-29 追加）

- `tools/r004/r004_harvest_run_targets.py` の `--out` は `scratch\r004_candidates_diagNN_runMM.txt`（apply 前）。apply 後に同じログで再生成すると、登録済み住所は `ALREADY_REGISTERED` になり `r004_filter_applied_candidates.py` が `REGISTER_*` だけを残すため ledger から欠落する。ledger と audit は apply 前の生成物を使う。
- 2026-11-29 に `runner_config\harvest\r004_candidates_diag53_run91.txt` と `r004_candidates_diag49_53_applied.txt` を snapshot 出力先へ直接作成して commit したところ、次回 snapshot の `rmtree` で削除された（削除を commit して整合）。git に残る `runner_config/harvest/` の該当ファイルは **snapshot が入力側から再生成したコピー**であって、編集・生成の入口ではない。
- 過去世の状態へ照合し直す場合は `git show <commit>:runner_sources/...` で scratch へ取り出し、harvest / audit の `--register`・`--generated-dir` へ渡す（例: `scratch\pre_diag54_snapshot\`）。
