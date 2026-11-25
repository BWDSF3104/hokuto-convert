# R003 ELF 抽出・解析

**Status**: 進行中（対象 ELF の公開情報を確定。実抽出はブロック中）
**Date**: 2026-11-26
**Next Action**: ISO 受領後に ELF を抽出しセグメント/シンボル/リエロカを解析

## 意図 / 背景

PS2 版の実行コード（EE 側 ELF と IOP 側モジュール）を特定し、再コンパイル対象としての形状（シンボル有無・リエロカ・セグメント構成・命令種別の使用状況）を把握する。

## 調査結果 / 変更内容

### 確定（公開情報）

- 対象 EXE の **EXE date は 2007-01-22、Version 1.00**（redump disc 44595）。通常版・廉価版で同一ディスクハッシュ扱い（R002）。
- PS2 製品版 ELF は一般に**シンボル stripped**（PS2Recomp の推奨ワークフローが「retail or stripped games」向けに Ghidra 経由を推奨していること、Vanguard 実証で ELF symbols 0・SCE シンボル DB 経由で 485 関数を取得した報告がこれに該当）。本タイトルでも stripped 前提で計画する。
- PS2 ELF は EE 側（R5900）コードに加え、IOP 側 IRX モジュールを内包する構成が一般的。PS2Recomp は `ps2xIOP` で R3000A IRX を実行し generic HLE fallback を持つ。

### 実施手順（ISO 受領後）

1. ISO 内の実行ファイルを特定（PS2 実行名の慣例に従う。実名は未確定）
2. ELF ヘッダ・セグメント・リエロカ・シンボル表の有無を `tools/elf-analyzer`（elfio / Capstone）で出力
3. Ghidra で MIPS（R5900）解析 → `ps2xRecomp/tools/ghidra/ExportPS2Functions.java` 互換の TOML/CSV を生成
4. 命令種別の出現頻度を集計（R5900 基本 / MMI / VU0 マクロ / COP1 FPU / SYSCALL 数）→ R004 の入力
5. SCE ライブラリ呼び出し（`sceGs*`, `sceGsKit*`, `sceSif*`, `sceCd*`, `sceSpu2*`, `scePad*`）の出現を列挙 → ゲーム固有スタブ必要量の推定

### 未確定

- ELF の実名・サイズ・セグメント構成・関数数（実測まで未確定）
- IOP 側モジュールの一覧と独自 IRX の有無
- 独自圧縮アーカイブの存在（R006）

## Verification

- redump の EXE date / Version 情報を取得済み。PS2Recomp の stripped 前提と Ghidra 手順は README・issue #351 で確認済み。
- 未実施: 実 ELF の抽出と解析（**ISO パス未受領**）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ELF 解析完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
