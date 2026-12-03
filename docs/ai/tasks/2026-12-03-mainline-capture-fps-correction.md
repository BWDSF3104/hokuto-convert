# リモートタスク（訂正）: 2026-12-02-review-closeout-mainline-capture の8件目への追加

**Status**: 進行中(事項2のSMB共有到達は2026-12-03に復旧確認済み。KI-20261202-21はarchive済み。現行FPS remote系統は継続成功。この訂正タスクの残はafter実測が後続FPS検証へ吸収されているか確認)
**Next Action**: fps_ninja_gate_1系のafter実測が必要かを2026-12-02-review-closeout-mainline-capture側のFPS検証状況と突き合わせて判定。吸収済みならこの訂正タスクを閉じ、未反映ならremote再送。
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

## 進捗記録（2026-12-02 夜）

- 事項2: 完了 — remote profiles.json へ `fps-dev-noltcg-ninja` 追加（batch 16・parallel 4・runner script/receiver 自体は未変更。バックアップ `C:\Build\relay\profiles.json.bak-20261202-fps-ninja`）。job `fps_ninja_gate_1` を `-SyncVendorFps` で送信（ntfy Priority 3 送信済み）。
- 事項1 前後実測: before 確定値（.114・VS・新 buildDir）= `fps_remote_gate_debug_ui_off_1` configure 4分10秒 / build 35分06秒 / run 8分31秒。増分例 = `fps_remote_gate_full_diag_1` build 5秒。after = `fps_ninja_gate_1` 完了時に build.log タイムスタンプから実測予定。
- 関連発見: KI-20261202-20（remote ninja unity batch 32 で C1002 → 新プロファイルは batch 16）。

## 送信到達の訂正（2026-12-02 深夜・ユーザー実測）

- `fps_ninja_gate_1` は .114 に未到達（dispatch.log start ゼロ・job フォルダなし・プロセスなし）。原因は submitter の SMB sync 認証失敗（KI-20261202-21）。remote 側アカウントは無変更で、ローカル資格情報ストレージの破損が原因。
- 修復（ユーザーの資格情報再登録）後に再送し、job フォルダと `.status` の出現で到達を確認してから「送信済み」と記録する。
- relay ゲート仕様（ユーザー教示・`docs/ai/decisions/2026-12-02-114-relay-encoder-gate-queue.md`）: .114 が Amatsukaze エンコード中は job は `state=queued`（blockedBy=encoder）で最大 6 時間待つ。正常な待ちであり失敗ではない。現在 .114 はエンコード中のため再送後も当面 queued。
