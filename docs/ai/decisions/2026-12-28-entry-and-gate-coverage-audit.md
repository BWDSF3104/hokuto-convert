# 投入入口・checkpoint／visual gate／promotion guard 網羅監査（2026-12-28）

**Date**: 2026-12-28
**Decision**: 投入入口の機械検証と checkpoint／gate／promotion の網羅を確認し、欠落を 1 件補修した。

## 投入入口（`ggpo_battle_evidence_run.ps1`）

| 項目 | 状態 |
|---|---|
| slug 形状 | 検証あり（`^[A-Za-z0-9][A-Za-z0-9_-]*$`） |
| PortBase 範囲 | 検証あり（1〜65534） |
| lever env（`PS2X_IOP_RAM_PAGE_DIFF`／`PS2X_SPU2_RAM_SAVE_SKIP`） | 検証あり（unset／0／1 のみ） |
| extracted hash | 検証あり（`Assert-ExtractedHashes`・5 主要ファイル） |
| exe release gate | 検証あり（`check_run_exe.py`・sidecar flagcheck） |
| capture list | 検証あり（単調増加・menu／battle／最終フレーム） |
| 必須ファイル | 検証あり（exe／ISO／GS DLL／state asset／input） |
| 生成物 live 出自 | **欠落だった** → `-RequireLiveGenerated` を追加（17 parts＋register＋`ps2_recompiled_functions.cpp` を `vendor/new-ggpo` と .NET SHA256 照合・DryRun で PASS 確認）。現行 profile は指定して投入する |

## ビルド入口（`prelaunch_check.ps1`）

- パス長・必要ファイル・ビルド環境・GLOB 完全性・脚本パース・同一コミット由来は既存。
- live 出自（check 7）は 2026-12-28 追加・全テスト 8 件 PASS。

## visual gate（`visual_gate_check.ps1`）

- session／inBattle／rollback／capture 件数・非黒・bracket・run_id 一致を検証。
- bracket は session 後 rollback（loaded > E）に限定するよう修正済み（pre-session rollback は bracket 不可）。

## checkpoint（`checkpoint_register.ps1`）

- route は runner metadata から導出（自己宣言不可）。
- battle は gate PASS・`visual_selection.json`・run_binding（再計算一致）必須。
- generated archive は manifest hash で検証し、新 only（上書き不可）。
- slug／evidence dir 重複拒否。

## promotion（`promotion_check.ps1`）

- gate PASS・manifest judgment（normal／abnormal）・run_id の manifest／summary／binding／ledger 全一致・binding 再計算・visual_record 全 point の verdict／hash／実ファイル照合を検証し、receipt を発行。

## 残欠落

- `ggpo_battle_evidence_run.ps1` の `-RequireLiveGenerated` は既定 OFF（historical build は正当な差異があるため）。現行 build の profile で指定する運用を記録する。
- `checkpoint_fix.ps1` は gate PASS 時に再実行をスキップする（binding の gate_result hash 破壊防止）。gate が FAIL の場合は再実行して fail-fast する。
