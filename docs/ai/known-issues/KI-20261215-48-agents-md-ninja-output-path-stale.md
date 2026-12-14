# AGENTS.md ninja dev 出力パス記載 stale → 旧 exe 指して無効検証 run の原因

**Date**: 2026-12-15
**Status**: Open（文書更新は AGENTS.md write-protected のため user 承認待ち・実害は回避済）

## 症状

AGENTS.md「ビルド実行経路の使い分け」節の jump-in 単点サイクル増分ビルド記載:

> `tools/analysis/r004/ninja_main_dev_noltcg.ps1`、出力は `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`

実際には **`ninja_main_dev_noltcg.ps1` の default BuildDir = `scratch/build/PS2Recomp_unified_dev_noltcg_ninja`**（スクリプト param 定義＋コメント: 「Default BuildDir updated 2026-12-07: the old main_dev build dir cache pointed at the deleted scratch/vendor tree」）。AGENTS.md の記載は 2026-12-07 の変更に追従していない。

## 実害（2026-12-15 深夜・KI-47 検証 run 1）

- KI-47 修正の検証 run スクリプトが AGENTS.md 記載に従い **旧 main ツリー exe**（`PS2Recomp_main_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe`・**2026-12-06 22:05:41・56,807,936 B**）を指した。
- 当該 exe は **KI-47 修正を含まない**（"no reconnect path"/"peer disconnected"/"disconnectFlags" 文字列不在）＋ **`PS2X_WATCH_STACK_DIAG` gate 文字列も不在**（旧 watch 実装 = gate 無効化前の形態 → [watch:write-stack-range] spam が boot logged。現行 source では env ゲート付）。
- 結果: 検証 run は **無効**（旧 binary の挙動: IOP boot IRX id 11 まで到達後・沈黙・300s bash timeout で process tree kill）。build 自体は fresh exe（`PS2Recomp_unified_dev_noltcg_ninja`・04:20:46・60,333,056 B・修正文字列確認済）を正しく生成していた。
- 検出: run 異常（5 分で boot 進行のみ・watch spam・キーマーカー皆無）→ exe 更新時刻・文字列確認で stale 判明。

## 回避（実施済）

- 検証スクリプトの exe path を **unified ツリー**（fresh・修正含）に修正して再実行（ki47_verify_run・background_build 経由）。
- exe 選択時の **更新時刻＋サイズ＋修正文字列（strings）確認**を run 前チェックとして実施（build 成果物の mtime/size 確認 rule の実行側拡張）。

## 未解決・推奨

- **AGENTS.md 記載の修正（user 承認待ち・write-protected）**: 推奨 = 「出力は `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`（2026-12-07 以降の default・スクリプト param `BuildDir` 参照）」へ改訂。
- **旧 `PS2Recomp_main_dev_noltcg_ninja` ツリーの扱い**: cache が削除済 scratch/vendor ツリーを指す時代旧的 build dir。exe（12-06）はいかなる run にも不使用が推奨（stale）。ツリー削除は別判断（不要なら `kilo-safe-rmdir`・user 判断）。
- 類似リスク: build dir の default 変更はスクリプト側で行われ文書に追従しない形になり得る → 文書参照は「スクリプト param default」を正とし、パスの直書きを避ける方向が恒久安全（task file 追加68 に記録）。