# ntfy トピック正本の移行（2026-12-23）

batch ファイル探索がトピック欠落（2026-12-22 16:17 以降の通知ゼロ）の根本原因だったため、正本を専用設定ファイルに移した。トピック値そのものは記録・報告・commit に含めない。

## 正本

- 場所: `%USERPROFILE%\.config\kilo\kilo-ntfy.json`（`C:\Users\fujim\.config\kilo\kilo-ntfy.json`）。全送信スクリプトから `Join-Path $env:USERPROFILE '.config\kilo\kilo-ntfy.json'` で参照でき、git 管理外・改名されにくい。61 バイト。
- 形式: JSON 単一行 `{"topic": "<値>"}`。移行脚本: Common_Operations `tests/migrate_ntfy_topic_to_config.ps1`（旧 batch バックアップから抽出・読み戻し照合のみ・値は出力しない）。
- 解決順序: `-Topic` 引数 > `KILO_NTFY_TOPIC`（プロセス／User／Machine 環境変数・上書き可）> 設定ファイル（正本）。batch 探索・プロセスコマンドライン探索はすべて削除済み。

## 適用範囲

- `kilo-ntfy-send.ps1`（sender 本体）、`background_build.ps1`（normal）、`background_build_remote.ps1`（remote・detached 子プロセスも同一スクリプト）、`background_build_heavy.ps1`（heavy・worker スケジュールタスク `Kilo-Background-Build-Heavy-Worker` 経由含む）: 設定ファイルのみ参照する。
- strata-watch 本体（Rust バイナリ・Strata インストール配下）は Kilo 側の変更範囲外。strata-watch 自身の通知はそのバイナリの設定に従う（本移行の対象外として明記）。

## 失敗の可視化

- 設定ファイルが無い／読めない／`topic` が空の場合は送信失敗として扱い、normal／remote は `<log>.ntfy`（remote は `scratch\<slug>.ntfy`）に `ntfy_send_failed` と理由を記録する。heavy は heavy ログに `status=skipped reason=no_topic` 等を記録する（既存挙動）。
- 設定欠落時の実証: 設定ファイルを一時退避して noop ジョブを走らせ、started／finished とも `ntfy_send_failed` が `.ntfy` に残ることを確認した（復元済み）。

## 検証

- `ntfy_config_verify`（normal）: started／finished とも両サーバ `ntfy_sent`。
- `python -m pytest tests/ -q` 129 passed・`tests/smoke_ntfy_send.ps1` 0 failures・編集 5 ファイル parse OK（Common_Operations）。
- commit: Common_Operations `experiment/ntfy-notification-restore` `1612d3e`（直前 `8107624`）。
