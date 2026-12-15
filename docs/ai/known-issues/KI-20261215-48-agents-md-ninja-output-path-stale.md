# AGENTS.md ninja dev 出力パス記載 stale → 旧 exe 指して無効検証 run の原因

**Date**: 2026-12-15
**Status**: **解消**（2026-12-15・user 承認 04:43 に基づき AGENTS.md 該当箇所修正＋pointer-check 事前 FAIL 修復。詳細は §解決参照）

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

## 解決（2026-12-15 04:4x JST・ユーザー明示承認「KI-48 の AGENTS.md ninja 出力パス stale を実態へ整合してください。変更は該当箇所だけに限定」）

- **AGENTS.md 修正（該当 1 箇所・line 116）**: 出力パス記載を `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`（スクリプト default BuildDir・2026-12-07 変更）に修正＋旧 `PS2Recomp_main_dev_noltcg_ninja` ツリーの exe は stale（cache が削除済 vendor ツリーを指す時代のもの）で run に不使用＋「迷ったらスクリプト param default を正とする」注記を追加。残存確認: `main_dev_noltcg_ninja` の stale 参照なし（line 87 は既に unified 正しい・line 123 正典コマンドは出力パス直書きなし）。
- **副次発見と修復（pointer-check 事前 FAIL）**: 修正後 `tools/analysis/agents_pointer_check.py` 実行で **line 113 の bare 名 `ninja_main_dev_noltcg.ps1` MISSING**（result=FAIL）— **pre-existing**（HEAD 同一・030bbc3 2026-12-11 追加・Resolver が repo root＋vendor worktree サフィックスしか見ないため tools/ 配の bare script 名を解決できない）。本 AGENTS.md 修正が原因ではないことを `git show HEAD:AGENTS.md` 照合で確認（line 113 は HEAD と同一・本修正は line 116 のみ）。修復 = SKIP_EXACT に `ninja_main_dev_noltcg.ps1` 追加（script は tools/analysis/r004/ に実在・`task_manager` と同カテゴリの正当参照・英文コメント付き）→ **再実行 result=OK（checked=41・archive_bound_refs=0）**。
- **旧 `PS2Recomp_main_dev_noltcg_ninja` ツリー**: **削除済み**（2026-12-15・user 承認・`kilo-safe-rmdir` → ゴミ箱・復元可能）。削除前の stale 確認（最終更新 2026-12-07・cache `CMAKE_HOME_DIRECTORY` = 削除済 `scratch/vendor/PS2Recomp`）、削除後の現行ツリー（`PS2Recomp_unified_dev_noltcg_ninja`）＋コピーフォルダ無傷を確認。
- **恒久教訓**: build dir default の変更はスクリプト側で行われ文書に追従しない形になり得る → 文書参照は「スクリプト param default」を正とする方針を AGENTS.md 注記に反映（パス直書きは残すが default 正拠を明記）。exe 選択時は更新時刻＋サイズ＋修正文字列確認を run 前チェックとして実施（追加68 記録どおり）。