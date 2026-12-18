# 長時間 build 前の高速事前チェック（標準手順）

**Date**: 2026-12-18
**Status**: 決定済（ユーザー指示 2026-12-18）
**対象**: 長時間 build（Release LTCG 等）を投入する前の標準手順。ルールの正典は global AGENTS.md「ビルド監視と並行作業」、プロジェクト側のコマンド詳細は HokutoConvert `AGENTS.md` §「ビルド実行経路の使い分け」。

## ルール

長時間 build を投入する前に、実行ですぐ分かるエラーを高速チェックで先に潰す（標準手順・例外ではない）:

1. **C++ 変更時**: 対象 TU の syntax check / compile-only を先に通す（HokutoConvert: dev 増分 build `tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build` — unity TU コンパイル・link 不要・短時間）。エラーなしを確認してから長時間 build（Release LTCG 等）を投入する。
2. **スクリプト変更時**: PowerShell パース確認（`$null = [scriptblock]::Create((Get-Content -Raw <file>))` 等）・Python `py_compile` 等の構文確認を先に行う。
3. 高速チェックで見つかったエラーは修正して再チェックし、通ってから本 build へ進む。
4. 報告には高速チェックの実施有無と結果、および本 build との所要時間の対比を含める。

## 根拠（2026-12-18 実例）

semantic 実装で dev 増分 syntax check（~25 秒）が const エラー 2 件（semantic メンバの GameState 誤参照→StateSlot ring 経由・const rdram ポインタ→非 const `getRDRAM()`）を事前検出 → 修正 → 再チェック pass（exit 0）→ その後の Release LTCG 本 build（41 分 30 秒）を投入。高速チェック（秒〜分）対本 build（分〜時間）で大幅に高速なため、長時間 build の前に必ず実施する。

## 背景

- ユーザー指示 2026-12-18（HokutoConvert AGENTS.md 健全性指摘・項目8）: 当日朝にプロジェクト側 AGENTS.md 本体へ手順＋根拠の全文を記録していたが、毎セッション注入分量の観点から、ルール正典を global AGENTS.md へ上げ、詳細な経緯（本ファイル）とプロジェクト側コマンド詳細へ切り離した。