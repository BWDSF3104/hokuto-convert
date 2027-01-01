# background_build_heavy が link 失敗ビルドを exit:0 として報告した

作成日: 2026-12-02
状態: Open

## 現象

`review_combined_grouped_ninja_build_1`（elapsed 28分07秒）は link 失敗なのに、監視系は成功として報告した。

- 実結果: grouped 17 obj は全コンパイル成功、link 失敗。未解決外部シンボル `FUN_0026d860_0x26d860` 1件（`unity_0_cxx.cxx.obj` の `GeneratedFunctionTableInitializer` 参照）→ LNK2019 → LNK1120 → `ninja: build stopped`。
- wrapper（`tools/analysis/r004/ninja_review_dev_noltcg.ps1`）は `command failed with exit 1` で throw。
- それでも heavy script（`S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_heavy.ps1`）は log 末尾に `build_exit=0` を記録し、bg-build-notify は `state=exit:0`（成功扱い）で通知した。
- 成果物 `scratch/build/PS2Recomp_review_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`（build_3 の 99,109,376 bytes）は link 失敗で消失（`Test-Path` False）。

## 影響

- 通知だけを見ると「ビルド成功→runner 実行」へ誤進行する。今回も通知受信後にログ末尾確認で失敗を検出した。
- Stage 3 項目5の gate 判断には影響なし（失敗を検出して re-run へ移行済み）。

## 運用方針（恒久）

- 完了判定は通知・status の exit 行だけでは行わない。ログ末尾の `LNK` / `error` / `ninja: build stopped` / `command failed` 行と、成果物の存在・mtime・サイズを併せて確認する（AGENTS の「成果物の存在だけでは成功としない」の対偶: exit 行だけでは成功としない）。
- heavy worker の exit 記録側の調査は Common_Operations 側の領分（本プロジェクトでは行わない）。ここでは監視信頼性の記録のみ保持する。

## 証拠

- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\review_combined_grouped_ninja_build_1.log`（末尾に LNK2019 / LNK1120 / `ninja: build stopped` と `build_exit=0` 行が併存）
- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\review_combined_grouped_ninja_build_1_metrics.csv`（末尾サンプル cl 0 / link 0）
- `S:\Documents\Kilo_Commons\HokutoConvert\scratch\review_combined_grouped_ninja_build_1.status`

## 再発

- `review_combined_grouped_ninja_build_3`（12-02 16:47・elapsed 4分1秒）も unity_0 コンパイル失敗（C4430 / C2369 / C2065・`ninja: build stopped`・wrapper exit 1）に対し notify `state=exit:0` / log `build_exit=0` で報告された。誤報告は 2 件目。

## 関連

- `docs/ai/tasks/archive/2026-12-02-drivereview-stage3-split-compare.md` 項目5 進捗記録
- 原因側（head ブロック欠落）は task 記録と backlog へ記録（パイプライン恒久課題）

## 解決記録（2026-12-27）
- 現行の完了判定ルール（ログ末尾＋成果物の更新日時・サイズ・終了コードの併合、bg-build-notify v2.6 の log-stall 検知）で運用上は supersede 済み。exit 行単独での完了判定は恒久禁止。
- 状態: 解決済み（archive へ移動）
