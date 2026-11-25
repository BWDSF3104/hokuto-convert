# R003 ELF 抽出・解析

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: Ghidra/Capstone で MIPS 命令種別と SCE 呼び出しを計数し R004 へ渡す

## 意図 / 背景

PS2 版の実行コード（EE 側 ELF と IOP 側モジュール）を特定し、再コンパイル対象としての形状（シンボル有無・リエロカ・セグメント構成・命令種別の使用状況）を把握する。

## 調査結果 / 変更内容

### 確定（公開情報）

- 対象 EXE の **EXE date は 2007-01-22、Version 1.00**（redump disc 44595）。通常版・廉価版で同一ディスクハッシュ扱い（R002）。
- PS2 製品版 ELF は一般に**シンボル stripped**（PS2Recomp の推奨ワークフローが「retail or stripped games」向けに Ghidra 経由を推奨していること、Vanguard 実証で ELF symbols 0・SCE シンボル DB 経由で 485 関数を取得した報告がこれに該当）。本タイトルでも stripped 前提で計画する。
- PS2 ELF は EE 側（R5900）コードに加え、IOP 側 IRX モジュールを内包する構成が一般的。PS2Recomp は `ps2xIOP` で R3000A IRX を実行し generic HLE fallback を持つ。

### 実測（ISO 受領後・2026-11-26）

- 実行ファイル: `/SLPM_666.60`、サイズ `2,082,224` bytes。`SYSTEM.CNF` の `BOOT2 = cdrom0:\SLPM_666.60;1` と一致。
- ELF: 32-bit little-endian MIPS、`e_type=2`（EXEC）、`e_machine=8`、entry `0x00100008`、flags `0x20924000`。
- Program header 2 個:
  - PHDR0: offset `128`、vaddr/paddr `0x00100000`、filesz `2,081,664`、memsz `2,732,288`、flags `RWX`。
  - PHDR1: offset `2,081,792`、vaddr/paddr `0x0039b100`、filesz `0`、memsz `0`、flags `RW`。
- Section table は 8 個あるが、通常 ELF の `.symtab` / `.strtab` 相当の明確なシンボル表は観測できない。`hstrtab` / `shstrtab` と名乗る領域はあるが、retail stripped 前提で扱う。
- 文字列抽出で確認した SCE ライブラリ参照: `PsIIlibgraph3100`、`PsIIlibdma`、`PsIIlibkernl3100`、`PsIIlibcdvd`、`PsIIlibmc`、`PsIIlibdbc`、`PsIIlibpad2`。
- 文字列抽出で確認した IOP 起動参照: `cdrom0:\MODULES\IOPRP310.IMG;1`。ISO 内に対応ファイル `/modules/ioprp310.img` が存在。
- `/modules/module.pak` も ELF ヘッダを持つ。IOP 側モジュール群の一部として R003 後続で解析する。
- 文字列に `GetFreeFARCBurstInfo No WORK!!` があり、R006 の `FARC` アーカイブと実行コードの関連を示唆する。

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
- `docs\ai\tmp\pycdlib_probe.py` で `/SLPM_666.60` を `scratch\extracted\SLPM_666.60` へ抽出。
- `docs\ai\tmp\elf_probe.py` で ELF ヘッダ・program header・section table を解析し `scratch\elf_probe_report.txt` に保存。
- `docs\ai\tmp\elf_strings.py` で ASCII 文字列 8,137 件を抽出し、SCE ライブラリ参照と IOPRP 起動参照を確認。
- 未実施: Ghidra/Capstone による命令種別集計、リエロカ詳細、関数一覧、SCE 呼び出しの完全列挙。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ELF 解析完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
