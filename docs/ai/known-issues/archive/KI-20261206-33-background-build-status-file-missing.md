# KI-20261206-33: background_build.ps1 start のラッパーが .status を書かずに終了することがある

**Status**: 未解決・非 blocker
**Date**: 2026-12-06

## Symptom

`unified_regfn_build_1`（2026-12-06・統合ツリー増分ビルド・register_functions.cpp 5.9MB TU + part_007 6MB TU）を `background_build.ps1 start` で起動したが、ビルドは完了（ninja [1/4]〜[3/4] link までログ記録・exe 58,584,064 bytes @23:15:02 に更新）しているのに、`scratch\unified_regfn_build_1.status` が作成されず、bg-build-notify の終端通知も来なかった。wrapper プロセス（pid 9596）は消えていた。

## Impact

完了判定を status 文件に頼ると誤って「進行中」扱いになる。今回のようにログ末尾・プロセス消失・成果物の更新日時/サイズで完了を別経路から確認して対処した（`ninja -C <buildDir> ps2EntryRunner` 直接実行 → `ninja: no work to do` / exit 0）。

## Evidence

- `scratch\unified_regfn_build_1.log`（330 bytes・末尾 `[3/4] Linking CXX executable ps2xRuntime\ps2EntryRunner.exe`・最終更新 23:15:03）
- `scratch\unified_regfn_build_1.status` 存在しない（23:30 時点で Test-Path False）
- exe: `scratch\build\PS2Recomp_unified_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe` 58,584,064 bytes @2026-12-06 23:15:02（前回 58,561,536 @23:01:04）
- 対照: 同一日の `unified_full_build_1` / `unified_rpc_build_1` / `unified_sync_build_1` / `unified_eesched_build_1` / `unified_rpc_gate_build_1` はすべて status `exit:0` + 通知届済み。

## Notes

- AGENTS.md の完了判定規則（プロセス終了＋終了コード・ログ末尾・成果物の更新日時/サイズ）で事象は解消済み。ビルド結果の取りこぼしなし。
- 原因は未切り分け（wrapper の終了ハンドラ・大 TU ビルド時間のいずれか）。再発時は status 欠落を確認したら ninja 直接実行で no-work 検証する。
- 関連: KI-20261202-19（background-build-heavy-exit0-misreport・完了報告の誤表示側）。今回は逆方向（完了しているのに記録が残らない）。
## 解決記録（2026-12-27）
- 現行の完了判定ルール（status だけでは判定しない・ログ末尾と成果物の更新日時・サイズで併合）で運用上は supersede 済み。
- 状態: 解決済み（archive へ移動）
