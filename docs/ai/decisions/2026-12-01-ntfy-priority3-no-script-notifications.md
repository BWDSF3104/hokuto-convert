# ntfy通知はPriority 3で手動送信しrunner scriptへ組み込まない

作成日: 2026-12-01
状態: 有効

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
