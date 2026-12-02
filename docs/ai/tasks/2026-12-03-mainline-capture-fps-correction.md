# リモートタスク（訂正）: 2026-12-02-review-closeout-mainline-capture の8件目への追加

**Status**: 進行中
**Date**: 2026-12-03
**Origin**: remote received
**Source**: 2026-12-03-mainline-capture-fps-correction.md
**Received**: 2026-12-03

受領プロジェクト: HokutoConvert
受領は次の形で、受領プロジェクトを --root で明示して行うこと：
`task_manager --root "S:\Documents\Kilo_Commons\HokutoConvert" receive --file "2026-12-03-mainline-capture-fps-correction.md"`

## 位置づけ

タスク `2026-12-02-review-closeout-mainline-capture.md`（全8件）の8件目（フレームレートの改善）への追加・訂正。本訂正の内容は8件目の本文と合わせて実施すること。本訂正は全2件。

## 実施事項（全2件）

### 1. FPS 系統のビルド時間の改善

8件目の対象に、FPS 系統（vendor_fps 側）のビルド時間の改善を加える。review 系統で実証した Ninja 系統の方式を FPS 系統にも展開し、ビルド時間の改善前後を実測すること。

### 2. 8件目のビルドと run の実施場所

8件目のビルドと run は、従来通り .114 のビルド中継（relay）経由で実施すること（運用に必要な relay プロファイルの追加は本件の範囲に含む。KI-20261201-18 の relay run の注意点も踏まえること）。

## 範囲と進め方

- 変更前に現状態をコミットして保全すること
- 変更対象ファイルの差分が必要分のみで内容が正しいことを確認すること

## 報告

- 報告ファイルは受領プロジェクトの reports/ へ `2026-12-03-mainline-capture-fps-correction-report.md` の名前で作成し、完了後はそのプロジェクト側で commit と push まで行うこと
- 報告には「完了した件数／総数」と「すべて完了したかどうか」を表示すること
