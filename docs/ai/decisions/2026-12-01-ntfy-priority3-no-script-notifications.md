# ntfy通知はPriority 3で手動送信しrunner scriptへ組み込まない

作成日: 2026-12-01
状態: 有効

## 2026-12-25 補足（最新・優先）: 強い通知は明示オプションでのみ送信

- ランナー開始時の強いユーザー宛て通知（Priority 3）は既定で通知しない。
- オプションは「通知する」側の明示オプション `-NotifyUser` とする。付けたときだけ強い通知を送る。`-Ntfy` は互換エイリアスとして受け付けてよい。
- `-NoNtfy` は「通知しない」側の運用オプションにしない。互換で受け付ける場合も必須にはせず、毎回付ける運用は残さない。
- 監視用 job 通知（job started／job finished、Priority 1）はオプションの有無にかかわらず常時送信し、決して無効化しない。
- `launch_job.ps1` は `-NotifyUser`（または互換の `-Ntfy`）を明示指定した場合に限り、内側スクリプトが対応する正のオプションを宣言していれば転送する。`-NoNtfy` は監視通知には転送しない。正のオプションと `NoNtfy` を両方指定したときは `NoNtfy` が優先する。
- 前の「`-NoNtfy` は必ず付ける」「 `-NoNtfy` を付けない運用」などの指示は superseded。
- 次回投入時の強い通知の非送信、job_started/finished の送信確認と失敗記録は `docs/ai/rules/runner-job-mistake-prevention.md` M2a に従う。

## 指示

- ntfy通知の `Priority` は `3` で送る。
- 同じ通知を短時間で繰り返さない。
- ntfyの自動送信や重複抑制ロジックを `background_build.ps1` / `background_build_remote.ps1` 等のスクリプトへ組み込まない。

## 実装

- `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1` から `Notify*` 系引数と `Send-RunnerStartNotification` を削除した。
- `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` から `Notify*` 系引数、`Send-RunnerStartNotification`、runner開始時の自動ntfy呼び出しを削除した。
- `S:\Documents\Kilo_Commons\Common_Operations\bin\kilo-ntfy-send.ps1` は独立した正典scriptとして、agentが明示的に使う。
- `S:\Documents\Kilo_Commons\Common_Operations\tests\smoke_ntfy_send.ps1` の dry-run例を `Priority 3` に更新した。

## 影響

- 画面確認依頼の例は `-Priority 3 -Tag info` を使う。以前のような `-Priority 5` は使わない。
- `bg-build-notify` による検知と保険wakeupの運用は変更しない。ntfyは重複防止のため agent が同じ slug/profile/host の通知を短時間に再送しない。
