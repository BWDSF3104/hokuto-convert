# load_delta_pages_measure 完了通知の遅延（2026-12-28）

**Date**: 2026-12-28
**現象**: `load_delta_pages_measure`（.114・08:39:43 完了）の完了通知がセッションに届かず、ユーザーが実値を直接提供した。

## 実査結果

- worker は正常に終了処理を行った: `scratch\load_delta_pages_measure.ntfy` に 08:47:51 の `ntfy_sent=job finished [remote]: load_delta_pages_measure (exit:0)`（両サーバー）。
- milestone `scratch\load_delta_pages_measure_run.status` は書き込まれ、bg-build-notify が 08:52:53 に `exit:0` で処理（`load_delta_pages_measure_run.notify-done`）。`.status` は通知後クリーンアップで削除される設計のため、後から確認すると存在しない。
- セッション側の通知は届いていたが「セッションが作業中だったため保留」され、ユーザー提供の実値で判定に進んだ。仕組み側の送信失敗ではない。

## 予防

- 通知が来ない形に見えた場合は、まず `scratch\<slug>.ntfy` と `.114` 側 `.status` / `summary.txt` で実物確認し、「未送信」と「保留」を分ける。`.status` の不在は通知済みクリーンアップの証拠であり、未完了の証拠ではない。
- bg-build-notify（plugin 側）の挙動は変更しない。`load_delta_pages_measure.notify-done` の `exit:2`（08:16:00）は起動時の旧記録で、今回の完了判定には使わない。
