# 成果物・エビデンス索引（恒常ルール）

**Date**: 2026-12-27

## 目的と索引源

- 再帰列挙を避け、成果物・エビデンスを索引から直読することを既定にする。
- 索引源は次の有界なものだけとする：`evidence/*/summary.txt`、`evidence/*/manifest.json`、`scratch`直下のディレクトリ名とmtime。再帰しない。
- 出力はプロジェクト直下のgit管理パス `docs/ai/artifact-index.jsonl` のJSONLとする。既存evidence自体は書き換えない。
- summaryが無いevidenceはmanifestからmode/judgment/source/exe/capture条件などを索引側で補完する。manifestも無い場合はディレクトリだけを記録する。

## 生成とクエリ

- 生成：`python tools/analysis/artifact_index.py --root <project-root>`
- クエリ：`python tools/analysis/artifact_index.py --root <project-root> --query <term...> --format <json|paths|count>`
- クエリは大文字小文字を区別せず、全語AND部分一致で同じレコードを対象にする。`paths`は直読用パス、`count`は件数、`json`はJSONLレコードを出力する。
- 索引はatomicに置き換える。生成失敗は非ゼロで報告し、黙って古い索引を残さない。

## 再生成を付ける完了経路

- ビルドmanifest完了：`tools/build/source_manifest.py` のmanifest/sidecar書き込み後に索引を再生成する。索引スクリプトが無い場合は`SKIP`を明示し、生成失敗は非ゼロで報告する。
- オンライン対戦job完了：`tools/run/online_battle_start.ps1`の判定前に索引を再生成する。`probe_battle_run.ps1`はこの経路へ委譲するため同じフックが適用される。
- evidence最終化・visual gate・汎用job完了：`tools/run/run_with_artifact_index.ps1`をcompletion entryとする。内側scriptを別pwshで実行し、成功した索引再生成後に内側のexit codeを保持する。索引再生成失敗はwrapperのexit codeにする。
- wrapperの例：`pwsh -NoProfile -File tools/run/run_with_artifact_index.ps1 -Script tools/run/ggpo_battle_evidence_run.ps1 -ScriptArguments @('-Finalize','-Slug','example','-Judgment','normal')`
- wrapperの別例：`pwsh -NoProfile -File tools/run/run_with_artifact_index.ps1 -Script tools/run/visual_gate_check.ps1 -ScriptArguments @('-EvidenceDir','evidence/example')`
- 既存の`ggpo_battle_evidence_run.ps1`と`visual_gate_check.ps1`の既存working-tree差分は保持し、wrapperで包む形を採用する。
- 新しいevidence・scratch成果物を作ったら、当該job完了後に索引を再生成する。既存evidenceの再判定も再生成対象とする。

## 完了フックの実装（2026-12-27）

- `tools/run/refresh_artifact_index.ps1` は、外部EvidenceDirを `evidence/<slug>` へcopyした後に `artifact_index.py --root <root>` を実行する。destinationが既に存在する場合は上書きを拒否し、別slugを使う。
- `tools/run/launch_job.ps1` はlocal jobを `-IndexRoot <project-root>` 付きで `background_build.ps1` へ渡す。`background_build.ps1` は内側command完了後にrefresh scriptを必ず呼び、index失敗をjob exitへ反映する。wrapperを使わない evidence commandで `-IndexRoot` が無い場合は起動を拒否する。
- `background_build_remote.ps1` は `start-with-index` でsubmitし、terminalでrun artifacts/profile artifactsを回収してからremote evidenceをlocal `evidence/` へcopyし、local indexを再生成する。copy/index失敗はterminal exitへ反映する。
- `.114` の `ssh-dispatch.ps1` と `receive-build.ps1` は `start-with-index` を relay経路へ転送し、direct `start` を全profileで拒否する。`start-with-index` は `local-watch.json` のactive登録を必須とし、accepted後にconsumedとする。heavy build/auto-runも同じrefresh scriptを完了時に呼ぶ。
- 検証: `python -m pytest tools/analysis/tests/test_artifact_index.py -v`、`pwsh -NoProfile -File tools/run/tests/test_launch_job.ps1`、Common_Operationsの `tests/smoke_artifact_index_completion.ps1`。

## 以後の検索規律

- まず `docs/ai/artifact-index.jsonl` をクエリし、該当パスを直接読み込む。
- 索引で見つからない場合だけ再帰検索を許可する。その際は対象範囲と除外（`scratch`、`docs/ai/tmp`、`ps2_recompiled_functions_part_*.cpp`などの生成ファイル）を明示する。
- grepは件数・ファイル名・行番号を先に取り、一致行全文を大量に取り込まない。readは範囲指定を既定とし、大きいファイルの全文読みは理由がある場合だけにする。
- 空の結果を不在の証拠とせず、検索条件と場所の前提を見直す。

## commitとpush

- commit対象は索引生成・テスト・索引JSONL・このルール・関連する完了フック・タスク記録に限定する。無関係なworking-tree差分を混ぜない。
- 既存ancestryの問題があるためpushは行わず、commitまでで完了とする。
