# HokutoConvert引き継ぎ: $ra全量spill検証（2026-12-25）

## 1. 目的
- `$ra`全量spill修正後の診断runを完了通知から解析し、RA復帰とmissing-targetの解消を確認する。解消後は実PNGの対戦画面判定まで進める。

## 2. 背景
- `part_009.cpp:111522`の対象direct call spill maskを `0x20300084`→`0xFFFFFFFEu`へ修正した（scratch診断のみ）。
- 2026-12-25のユーザー指示: Strata並行作業の詳細は引き継ぎ文の本筋に入れず、記録先へのポインタだけ残してrelayする。

## 3. 決定済み事項
- 修正は `ps2diag_ra_fullspill_build_20261225`でビルド済み。新exeとmanifestを実物照合済み。
- 表示復旧・RA解消は、現行診断runの完了通知解析と実PNG判定まで未確認。mainline統合・既定化・性能主張更新は行わない。

## 4. 現状
- 最後に確認した状態: `ps2diag_ra_fullspill_diag_20261225`は pid=8144で実行中、完了通知は未処理。
- ビルド成果: `scratch/build/ps2diag/ps2xRuntime/ps2EntryRunner.exe`、`56,586,752 B`、`2026-12-25 17:52:57 JST`、SHA256 `F8735B55120688741177F0A7E7C58314BD94F96E9C02A21583C1F04A74EAED3F`。manifest_id `152f7d61ed531020`。
- 修正source SHA256: `76806449F59EFAA81BC7E5174BDF1CAED2E5D5676CBA9767C8AA9ACAA667AB3E`。

## 5. 成果物と正典
- タスク記録: `docs/ai/tasks/2026-12-19-native-first-audit-replan-step-reduction.md` §6.265・§6.266。
- 現況: `docs/ai/current-task.tsv`。
- 診断log: `scratch/ps2diag_ra_fullspill_diag_20261225.log`、status: `scratch/ps2diag_ra_fullspill_diag_20261225.status`。
- parser: `docs/ai/tmp/ps2diag_sp_parse.py`。
- 通知先ピン: `scratch/ps2diag_ra_fullspill_diag_20261225.notify-session`（relayのenqueueで新セッションへ付け替え）。
- 保全commit/push: `027e861161e98e258518782002e85ef08701adc7`。
- Strata並行作業の最終結果は `S:\AppS\strata-ncx-idx-tile\notes\NCX-PP-IDX-TILE-PREP-20261225.md` に記録済み（詳細はここで省略）。

## 6. 判断待ち
- なし。実測検証と実PNG判定を待っている。

## 7. 次手順
1. この文とタスク記録§6.265・§6.266、`current-task.tsv`を読み、現況を確認する。
2. `ps2diag_ra_fullspill_diag_20261225`の完了通知を優先して解析する。すでに届いている場合はそれを処理し、未届なら通知待ちでポーリングしない。log末尾・err/out・exe hashを照合し、`docs/ai/tmp/ps2diag_sp_parse.py`で集計する。
3. `CALL_21D800_SPILLED`で `ctxRa=0x21d808`、AFTERで `ctxPc=0x21d808`、EARLY_RETURN/missing-target `pc=0x1`の有無を確認する。終了コードだけで合格としない。
4. 解消を確認できたら実PNGを取得し、画像確認は必ずサブエージェント経由で行う。メインセッションで画像を直接読まない。
5. 未解消なら実測証拠を記録し、次の診断を準備する。遡り調査・差分・bisectは行わない。

## 8. 制約・注意
- 画像確認はサブエージェント経由。ランナー開始時の Priority 3 通知は既定オフで、明示 `-NotifyUser`時のみ送信（`-Ntfy`は互換エイリアス）。`-NoNtfy`は必須ではなく、job started/finished（Priority 1）はオプションにかかわらず常時有効。
- スリープ・`.status`/`.log`ポーリング・完了待ちループ・同期待ちは禁止。診断runと稼働中Strataエンジンを止めない。
- 遡り調査・差分・bisectは禁止。今週の成果を捨てない。
- scratch診断のmainline統合・commit/pushは行わない。関係ない未コミット変更を巻き込まない。

## 9. 出自
- 元セッション: `ses_d54c27b66ffeJLihmCeRifLECg`（`北斗の拳推進 対戦画面復旧 $spリーク検証`）。
- 日時: 2026-12-25。プロジェクト: `S:\Documents\Kilo_Commons\HokutoConvert`。
