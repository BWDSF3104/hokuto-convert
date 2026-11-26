# R003 ELF 抽出・解析

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: syscall $v1 分類完了。残 unresolved 5 件は known-issue 化済み。次は R004 warning 分類または R006 GIBM entry7/entry6 解析へ進む。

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

### 実測（命令集計・PS2Recomp 関数抽出・2026-11-26）

- Capstone による executable PT_LOAD の語単位集計:
  - words `520,416`、decoded `436,060`、invalid `84,356`。
  - COP0 primary `0x10` 3,369、COP1 primary `0x11` 46,731、COP2 primary `0x12` 748、MMI primary `0x1c` 444。
  - COP2 format 内訳は `0x0c` 544 が最多。MMI function 内訳は `0x01` 45、`0x20` 45、`0x09` 43 など。
  - `syscall` mnemonic は 348 件。ただし Capstone invalid と混在するため、実 syscall 数とは別枠で扱う。
- PS2Recomp は本 ELF から `5582` functions、`0` symbols、`8` sections、`0` relocations を抽出した。
- PS2Recomp 生成コード `scratch\ps2recomp_out_skip2\ps2_recompiled_functions.cpp` を解析した結果、`runtime->handleSyscall(...)` 呼び出しは `168` 件。すべて引数 code が `0x0000` で出力されており、PS2Recomp の静的解析だけでは syscall 番号を復元できていない。
- SCE ライブラリ文字列は確認済みだが、関数境界・呼び出し先アドレスの対応は未確定。Ghidra/Capstone または PS2Recomp の jump table 解決が必要。
- `ps2_analyzer.exe` の embedded SCE symbol DB により 423 件の SCE SDK symbol match を発見。292 関数を rename、131 関数を追加。entry point は `_start` (`0x100008`)、entry call は `_InitSys` (`0x1001e8`)、`sub_001029E0` (`0x1001f0`)、`sub_001234D0` (`0x100208`)。
- analyzer TOML には SCE stubs 159 件相当と entry_points が生成された。syscall 番号そのものは PS2Recomp 生成コードで `0x0000` のまま。
- analyzer stdout には Unknown MMI function が 103 件。上位は `0x25` 13、`0x33` 11、`0x24` 9、`0x2f` 9、`0x32` 8。

### syscall `$v1` 候補（2026-11-26）

- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` を静的に走査し、`syscall` 命令直前の `$v1` 設定候補を抽出した。出力は `scratch\hk_syscall_v1_candidates.txt`。
- 検出した syscall comment は 167 件。PS2Recomp の `runtime->handleSyscall(...)` 引数は引き続き `0x0u` のままだが、直前の `addiu $v1, $zero, N` / `lui $v1` + `addiu $v1` から syscall 番号候補が復元できる。
- 上位候補: `0x74` SetSyscall 6 件、`0x5A` Copy 5 件、`0x5B` GetEntryAddress 4 件、`0x3C` InitMainThread/SetupThread 2 件、`0x3D` InitHeap/SetupHeap 2 件、`0x23` ExitThread 2 件、`0x10` AddIntcHandler 2 件、`0x12` AddDmacHandler 2 件、`0x56` _SetTLBEntry 2 件、`0x57` GetTLBEntry 2 件、`0x59` ExpandScratchPad 2 件。
- 負値候補も観測: `-21` 2 件、`-24` 2 件、`-10`〜`-13` 各 1 件など。PS2Tek では負 syscall は interrupt-context variant で、現行 PS2SDK 表と完全には対応しない。対応表は `https://www.psdevwiki.com/ps2/EE_Syscalls` と `ps2sdk/ee/kernel/include/syscallnr.h` を基準に扱う。
- 実装候補は docs/static レベルでは次の 2 案: (1) runtime が `handleSyscall` 実行時に `ctx->regs[3]` を読む、(2) code generator が syscall 直前の `$v1` 即時値を `handleSyscall(code)` へ渡す。ただし runtime 変更は R010 実験承認範囲外なので、まず docs/known-issues 化または analyzer/TOML 側で解決できるか評価する。

### syscall `$v1` 分類（2026-11-26）

- `docs\ai\tmp\hk_classify_syscall_candidates.py` を実行し、`scratch\hk_syscall_v1_classification.txt` を生成した。
- `runtime->handleSyscall(...)` 呼び出し 167 件すべてに直前の `$v1` 候補が対応し、`UNMATCHED_CANDIDATE_ADDRESSES=0` だった。
- 内訳: `ps2sdk` 137、`uncertain wiki collision` 8、`unresolved` 5、`wiki other` 4、`ps2sdk/wiki other` 3、`ps2sdk alias RFU060` 2、`ps2sdk alias RFU061` 2、`ps2sdk arbitrary` 2、`wiki other collision` 2、`other symbol` 1、`ps2sdk RFU` 1。
- 上位名: `SetSyscall` 6、`Copy` 5、`GetEntryAddress` 4、`SetupThread` 2、`SetupHeap` 2、`ExitThread` 2、`AddIntcHandler` 2、`AddDmacHandler` 2、`iPutTLBEntry` 2、`_SetTLBEntry / WaitEventFlag?` 2、`GetTLBEntry / PollEventFlag?` 2、`iProbeTLBEntry` 2、`ExpandScratchPad / ReferEventFlagStatus?` 2。
- unresolved 5 件は `sub_00102530` の `-254`、`sub_00102810` の `-90` と `-83`、`sub_0010C640` の `-84`、`sub_001024D0` の `253`。PS2SDK `syscallnr.h` には `SetAlarm 0xfc`、`ReleaseAlarm 0xfe`、`iSetAlarm -0xfd`、`iReleaseAlarm -0xff`、`isceSifSetDChain -0x78` などが定義されているが、これら 5 値は正/負いずれの macro とも一致しない。
- 現行 runtime は `handleSyscall` の encoded id が `0` のとき `$v1` を読むため、167 件のうち 162 件は PS2SDK / wiki 名へ静的分類可能。残る 5 件は `docs\ai\known-issues\KI-20261126-10-syscall-v1-unresolved-values.md` として保留した。runtime / code generator 変更は本次行わない。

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
- `docs\ai\tmp\elf_disasm.py` で Capstone 命令集計を実施し、`scratch\elf_disasm_report.txt` に保存。合格: COP0/COP1/COP2/MMI 内訳を出力。
- `ps2_recomp.exe scratch/ps2recomp_hokuto_skip2.toml` で `5582` functions / `0` symbols / `8` sections / `0` relocations を確認。合格: `scratch\ps2recomp_stdout_skip2.txt` に report 保存。
- `docs\ai\tmp\ps2recomp_handle_syscall_scan.py` で生成コードの `handleSyscall` を集計し、`scratch\ps2recomp_handle_syscall_report.txt` に保存。結果: 168 件、すべて code `0x0000`。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2_analyzer` 成功。合格: `scratch\build\PS2Recomp\ps2xAnalyzer\Release\ps2_analyzer.exe` 生成。
- `ps2_analyzer.exe scratch/extracted/SLPM_666.60 scratch/ps2recomp_analyzer.toml` 成功。合格: SCE SDK symbol match 423 件、rename 292 件、added 131 件を `scratch\ps2_analyzer_stdout_summary.txt` に保存。
- `docs\ai\tmp\hk_syscall_v1_scan.py` で `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の syscall 直前 `$v1` 候補を抽出。合格: `scratch\hk_syscall_v1_candidates.txt` に 167 件の syscall と上位 `$v1` 候補を保存。失敗点: 負値候補の一部は現行 PS2SDK 表と直接対応しない。
- `docs\ai\tmp\hk_classify_syscall_candidates.py` で `$v1` 候補を PS2SDK / wiki 名へ分類。合格: `scratch\hk_syscall_v1_classification.txt` に `MATCHED_SYSCALL_CALLS=167`, `UNMATCHED_CANDIDATE_ADDRESSES=0`, `unresolved=5` を保存。失敗点: unresolved 5 値は `KI-20261126-10` として保留。
- 未実施: Ghidra による SCE 呼び出し完全列挙、リエロカ詳細、syscall 番号の runtime 解決実装、IOP `module.pak` の詳細解析。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ELF 解析完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
