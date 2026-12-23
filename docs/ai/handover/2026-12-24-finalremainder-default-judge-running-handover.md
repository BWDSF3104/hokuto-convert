# 引き継ぎ：北斗の拳推進（load 削減主線・finalremainder_default_judge 稼働中）

## 1. 目的

PS2Recomp の rollback depth 4–8 を 16.67 ms 以内に収めるため、Stage 5 以降は
load 削減を主線とする。現行の主作業は FINAL_REMAINDER／IOP_FINAL 既定化
（nested `81a52f9`）の回帰ゲート判定と、rdram dirty 部分復元の監査・probe
投入である。生成器 pilot（段 0–4）は完了済みで主線ではない。

## 2. 背景

- 2026-12-23 14:55 msg-queue `20261223-145538-stage0-start-autonomous-20261223.md` で Stage 0 着手・自律運用承認。
- Stage 5 exclusive-share ゲートは STOP（適格は `sub_00152F30` 93.0µs ＋ `sub_00140BB0` 3.2µs のみ、50% 上限 48.1µs < 400µs）。生成器 pilot 段 0–4 は judge・harness・2-seat verify を通し完了（機構有効・寄与未測定）。
- 2026-12-24 深夜 watch モード: .104 新規ジョブ禁止は解除。判断点以外は止まらず、仮決断を記録して進める（`docs/ai/decisions/2026-12-24-night-watch-provisional-decisions.md`）。
- 2026-12-24 ユーザー指示: FINAL_REMAINDER／IOP_FINAL 既定 ON 化（`=0` で戻し、nested `81a52f9`）。根拠は `finalremainder_verify`（load avg seat1 3,396µs／seat2 3,303µs、決定論 mismatch=0／3,002）。前回の「測定で無効」は probe オーバーヘッドしか測っていなかった誤記録。
- 2026-12-24 ユーザー指示（今回）: relay の修正（`relay.md` §6.5 層1・層2）を先に反映し、区切りでの relay を実施。**今回の relay は judge 完了待ち条件をユーザー明示で上書きして実施した**（judge は relay 投入時点でも `state=building`）。

## 3. 決定済み事項

- FINAL_REMAINDER／IOP_FINAL 既定 ON（nested `81a52f9`）。回帰ゲート失敗時は既定化を戻すこと。
- depth 2 残差は解消済み（load 3,539µs 閾値を下回った）。depth 4 の支配項は load の rdram memcpy（~2,900µs）。STEP 4,183µs は superseded（step_window p50 202／203µs 実測）で予算換算には使わない。
- load base-skip（`PS2X_LOAD_BASE_SKIP`・nested `330b308`）は保持・既定 OFF・寄与なし扱い（§6.186）。
- `PS2X_PAGE_DIFF_BASE` は既定 OFF 維持（§6.155: load +700µs・決定論崩壊 18,236/18,502）。
- GS／iopRam dirty 部分復元は BLOCKED（chokepoint 不在・外部 DLL／IOP エミュレータ直接参照）。rdram のみ chokepoint 実在。
- rdram dirty 部分復元の実装可否は**ユーザー判断待ち**（監査項目1・2完了、項目3・4（推定版）・5 記録済み・§6.188）。実装コードは未投入。
- `relay.md` §6.5（層1・層2の旧セッション宛てメッセージ対策）は反映済み（§6.189）。`kilo-relay enqueue` は `-FromSession` 必須・配信成功後に未配信エントリと `.notify-session` ピンを新セッションへ付け替える。

## 4. 現状

完了:

- 生成器 pilot 段 0–4、ログ適正化（生成ログ 27 行・生成物バイト同一）、`lost` 重複修正（`bdb8382`＋実ジョブ実証）。
- load-decomp 分解実測（rdramMemcpy ~3,000µs・remainder ~76µs・baseSkip 0%・step_window 202／203µs）。
- FINAL_REMAINDER GGPO verify（load −767〜−1,006µs・決定論 PASS）。
- rdram dirty 監査項目1（書き込み網羅・漏れなし）・項目2（PAGE_DIFF_BASE 失敗は anchor 寿命側の未確定要因）・項目3（契約整合＋コスト）・項目4（推定＋判定式）・項目5（設計概要・検証・戻し方）。
- `PS2X_PAGE_DIFF_DIRTY_PROBE` 実装（nested `0b68d84`・既定 OFF・診断のみ）＋ verify プロファイル `pagediff-dirty-verify-114`（main `012f93d8`・canonical profiles MATCH 169本 publish 済み）。

進行中:

- **`finalremainder_default_judge`（.114・profile `unified-release-ltcg-judge-114`・vendor `81a52f9`・generated `11a334f2…`）: `state=building`、pid 5144、08:02 JST 開始**。build.log は LTCG コード生成のバッファリングで停滞するが MSBuild／link.exe 生存を確認済み（runbook §4）。完了通知は新セッション宛て（通知先ピンは precheck で旧セッション向けピンしかなく、本ジョブ用ピンは未確認 — 通知が来なければ新セッションが SMB `.status` を 1 回だけ確認する）。

未着手:

- 回帰ゲート: judge 完了後の manifest 照合 → rollback harness delta/full（既定構成）。
- `pagediff-dirty` judge＋verify 投入（または見送り記録）。
- anchor 寿命診断の実装（項目3の追加観測・未実装）。
- rdram dirty 部分復元の実装（ユーザー判断待ち）。

## 5. 成果物と正典

- 保全コミット: main `7d3eae61`（4 ファイル: `rdram-dirty-audit-report.md` §3・§4・§5 深掘り記録、`next-candidate-decision-2026-12-24.md` FINAL_REMAINDER 採用候補化、タスクファイル §6.188／§6.189、`current-task.tsv` next_action 更新）。
- 監査レポート: `docs/ai/reference/rdram-dirty-audit-report.md`（項目1–5）。
- 設計具体化: `docs/ai/reference/rdram-dirty-partial-restore-design.md`、失敗要因監査: `docs/ai/reference/page-diff-base-failure-audit.md`、書き込み網羅: `docs/ai/reference/rdram-write-path-audit.md`。
- 予算表: `docs/ai/reference/depth-budget-table.md`（depth 2 解消・depth 4 支配項 rdram memcpy）。
- 投入前 precheck: `docs/ai/reference/baseskip-post-judge-runbook.md` §3.5（profiles MATCH・SyncOnly・SHA256 確認）。
- タスク記録: `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md` §6.186–§6.189。
- nested HEAD: `0b68d84`（`PS2X_PAGE_DIFF_DIRTY_PROBE`）。judge 対象は `81a52f9`。
- main HEAD（保全後）: `7d3eae61`、branch `experiment/r010-callback-stack-isolation`。
- relay 手順: `C:\Users\fujim\.config\kilo\command\relay.md`（§6.5 含む）。
- 実行中ジョブ: `finalremainder_default_judge`（`.114`・`\\192.168.2.114\Build\jobs\finalremainder_default_judge\.status`／`build.log`）。

## 6. 判断待ち

- rdram dirty 部分復元の実装可否（推奨: probe 実測と anchor 寿命診断を先に実施してから判断。dirty 率 < 30%（probe は上限値）かつ決定論ゲート通過なら実装候補。理由: 書き込み網羅は確認済みだが anchor 寿命が未確定で、§6.155 の決定論崩壊の再発リスクがある）。
- FINAL_REMAINDER 既定化の維持可否は回帰ゲート結果次第（失敗時は即時 `=0` 復帰）。
- 既定化（`PS2X_LOAD_DELTA_PAGES` 等）の既定化判断は検証後・別途。

## 7. 次手順

1. `\\192.168.2.114\Build\jobs\finalremainder_default_judge\.status` を 1 回だけ確認する。`state=building` なら pid／build.log の進捗を runbook §4 に従い 1 回だけ確認し、通知待ちにする（ポーリングしない）。`state=done` なら 2 へ。
2. manifest 照合（vendor `81a52f9`・generated `11a334f2…`・exe サイズ／mtime・flagcheck pass）。
3. rollback harness delta/full を既定構成で投入し、回帰ゲート判定（`pass=true`・`first_mismatch_frame=-1`・`load_failed=false`・全 depth count ≥ 8）。失敗時は既定化を戻し、§6.187 に記録する。
4. `background_build_remote.ps1 -SyncOnly` で tools を同期し、`pagediff-dirty-judge`（vendor `0b68d84`）→ `pagediff-dirty-verify-114` を投入（profiles は MATCH 169本・publish 済み）。投入前に `python tools/build/check_relay_profiles.py` で MATCH を再確認する。見送る場合は理由を §6.188 に記録する。
5. probe 結果を `rdram-dirty-audit-report.md` §4 に確定記録し、dirty 率 < 30%（上限値）なら実装可否をユーザーへ提示する（推奨と理由を付ける）。

## 8. 制約・注意

- 録画プロセス（`EpgDataCap_Bon`・`Amatsukaze`・`x264*`・`x265*`）には絶対に触らない。.114 使用前のホストゲート（CPU>50%／録画稼働／空き内存<2048MB／録画予約30分以内で FAIL）は省略しない。
- ビルドは `background_build.ps1 start`／`background_build_remote.ps1` 経由のみ。同期待ち・`.status` ポーリング・`Start-Sleep` 禁止。完了は通知で受ける。
- nested `scratch/vendor_unified/PS2Recomp` は push 禁止・ローカルコミットのみ。`vendor/unified`（凍結）・`vendor/new-ggpo`・main への同期はしない。
- ソースコメントは英語。`current-task.tsv` は `task_manager` 経由のみ。ファイル削除は `kilo-safe-remove`／`kilo-safe-rmdir` のみ。
- 診断 run・調査・実測は確認なしに自律的に進める。止まるのは真の判断点のみ（mainline 統合・設計確定・実装着手）。
- 旧セッション（`ses_d5e1720faffeugPcwK5HigdO6D`）は再利用しない。旧宛てのメッセージが届いたら `relay.md` §6.5 層2に従い転送のみで停止する。

## 9. 出自

- 元セッション: タイトル「北斗の拳推進」・ID `ses_d5e1720faffeugPcwK5HigdO6D`。
- 日時: 2026-12-24 08:30 JST 前後（UTC 2026-12-23 23:29）。
- プロジェクト絶対パス: `S:\Documents\Kilo_Commons\HokutoConvert`。
- 引き継ぎ理由: ユーザー指示「今すぐrelay実施」（judge 完了待ち条件を上書き）。
