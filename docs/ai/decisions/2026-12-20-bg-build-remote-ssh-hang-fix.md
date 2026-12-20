# bg-build-remote ポーラー SSH ハング修正（2026-12-20）

## 事象

`baseinterval60_judge_114`（.114 判定ビルド・12:14 JST 投入）の detached stdout は 12:27 JST から `remote_state=building` の更新が止まり、完了通知が来なかった。実状態は: .114 側のビルドは 12:49 JST に完了（exe 57,349,632B・vendor 662821c 済み）していたが、ローカルポーラー（pid 15036・`background_build_remote.ps1 -PollSeconds 60`）が生存したまま stdout 更新を停止し、同期バックも終端通知も発生しなかった。2時間後の bg-build-notify stale 判定で初めて監視から外された（14:14 JST）。

## 根本原因（実ログ・実測）

- **送信側**: .114 のビルド自体は正常完了。`C:\Build\jobs\baseinterval60_judge_114\.status` は 12:49:38 に書き込まれていた。
- **受信側**: ローカルポーラーの `Invoke-Ssh`（`background_build_remote.ps1:187`）が **ConnectTimeout・ServerAliveInterval を一切持たず**、さらに非ゼロ終了時に即 `exit` する設計だった。12:27 JST の SSH 呼び出し（`status` ポール）がブロックした時点でポーラーが永久停止し、再ポールも同期も起きなかった。.114 側 sshd は 12:28:36 に開始したセッションが ~0 CPU・9.3MB のまま残存（ブロックしたネットワーク/ファイル操作の痕跡）。
- **除外した要因**: .114 のメモリは 31.9GB 総量・空き 26GB（プローブ実測）＝メモリ不足ではない。tailscaled は常時高 CPU だがこれは通常状態。relay の `status` コマンド自体は `.status` ファイルの読み取りのみで軽い。

## 修正

`S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` の `Invoke-Ssh`:

1. `ssh` 呼び出しに `-o ConnectTimeout=20 -o ServerAliveInterval=15 -o ServerAliveCountMax=3` を追加（ハングした接続は最大で数十秒で切断）。
2. `-AllowFailure` スイッチを追加し、ポールループの `status` 呼び出しは失敗時に `exit` せず `remote_state=unknown (ssh poll failed, retrying)` を出して次ポールへリトライする。

`start` 呼び出しは従来どおり失敗即終了（`-AllowFailure` なし）。parse チェック OK。

## 実証

修正後に投入した `cdvd_delta_judge_114`（.114 判定ビルド）の完了通知到達で実証する（完了時にこの文書へ結果を追記）。直接確認（成果物・マニフェストの直接確認）は補助手段として残すが、本筋は通知自体の正常化。

## 再発防止（運用）

- 通知が来ない場合はまず detached stdout の最終更新時刻と `.114` の `C:\Build\jobs\<slug>\.status` を直接確認する（補助手順）。
- ポーラープロセスが生存しているのに stdout が止まっている場合は、SSH ハングの可能性を疑い、必要ならポーラーを終了して再投入する（`114b` の事例）。
