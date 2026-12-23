# VS Code 再起動後 確認チェックリスト（2026-12-24・固定）

対象: 通知プラグイン修正（送信直前に通知先ピンを読み直す・relay 時に実行中ジョブの
通知も新セッションへ移る）の有効化。再起動は `kilo-vscode-restart.cmd --yes <target>`
（現プロジェクト）・正典書き戻し（コミット）後のジョブ無しの切れ目でのみ実施する。

## 再起動前

- [ ] 実行中ジョブが無いこと（.114 `.status` が `state=done`／ローカル status が
      終端・通知受領済み）。
- [ ] 正典書き戻し済み（`git status` に未コミット変更が無い・`task_manager` 更新済み）。
- [ ] 再起動の目的と対象を記録（本チェックリスト・`current-task.tsv` の next_action）。

## 再起動後

- [ ] **サーバー起動時刻**: `docs/ai/tmp/vscode_relaunch_report.txt` を読んで
      起動時刻（JST）と再起動成功を確認する。
- [ ] **プラグイン新版の読み込み**: `C:\Users\fujim\.config\kilo\plugin\bg-build-notify.js`
      の mtime が修正コミット以降であること＋再起動後初回ジョブで `lost` が
      発生しないこと（既存 case 41 回帰テストの再実行は任意）。
- [ ] **実行中ジョブ通知の到達**: 再起動後に投入したジョブ（OFF 対照
      `load_decomp_verify_off`）の開始・完了通知が新セッションに届くことを確認する。
      届かなければプラグインのピン再読が有効化されていないので、ログ
      （`scratch/<slug>_run.log`）と `.status` で実測を判定する。
- [ ] **セッション継続性**: `docs/ai/current-task.tsv` とタスクファイルの
      next_action から作業を再開できること（compaction 前提でコンテキストを
      引き継がない）。
- [ ] 確認結果を task ファイルに記録し、OFF 対照の判定（±5%）へ進む。
