# frame32 診断の完了通知未達の特定（2026-12-28）

**Date**: 2026-12-28

## 投入経路（実物）

- スクリプト: `background_build_remote.ps1 -Slug rb_harness_deltapages_full_diag -Profile rb-harness-deltapages-full-diag-114`（既定のジョブスクリプト）。
- `job.json`: requestedAt 2026-12-28T11:23:16+09:00（再投入）、`completionHook: true`。
- 初回投入は `.114` の relay profiles.json が古く `-ExePath` を欠いていたため共有 exe が走った（run.log の run 行に `-ExePath` なし）。同期後 11:23 に再投入し、buildExit=0・pid 8832 で実行中。

## 止まった場所（実物）

- `.114` `.status`: state=done、updated 10:35:46、buildExit=0、runExit=1。
- ローカルミラー `scratch\rb_harness_deltapages_full_diag_run.status`: 10:36:23 に `exit:1` で反映。**送信（ミラー）はされていた**。
- セッションへの配信はされなかった。セッションは並行作業＋コンパクション（11:12-11:17）で busy であり、bg-build-notify は busy 中は通知を保留する仕様（過去例 load_delta_pages_measure: ntfy 送信 08:47:51 → プラグイン処理 08:52:53）。保留通知はコンパクションを経て再配信されなかった。
- 区別: **送信されなかったのではない。送信されたが保留／未配信だった**。

## 過去の成功例との差

- load_delta_pages_measure / r9: busy が短く、保留後 idle で再配信された。
- diag: busy がコンパクション（約5分）を含む長期間で、保留通知が失われた。

## 再発防止（仕組み）

- `background_build_remote.ps1` の開始出力に `local-mirror=` 行を追加（`scratch\<slug>_run.status` の終端 exit 行を 1 回読む）。
- `job_common.ps1` の Write-JobGuidance に「通知が届かなくても local-mirror が終端 exit 行なら完了済みと扱い、待ち状態を書かない」を追加。
- 待ち状態を書く前に必ず `.status`／local-mirror を 1 回確認する（既存 status-once と併用）。
