# R003 ELF 抽出・解析

**Status**: 進行中（syscall 168 sites 照合済み。-0x54 は PS2Recomp dispatcher 未対応として known issue に記録）
**Date**: 2026-11-26
**Next Action**: 次: -0x54 の runtime 観測条件を KI-20261126-10 に記録済み。静的解決は保留し、R004 の object callback 初期化元 / dynamic entry 供給元を追跡。runtime 変更は行わない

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

### unresolved 5 件の docs/static 解決（2026-11-26）

- raw ELF 検証: `docs\ai\tmp\r003_syscall_raw_immediates.py` で `scratch\extracted\SLPM_666.60` の PHDR0（`offset=0x80`, `vaddr=0x100000`）経由の raw word を decode し、`scratch\r003_syscall_raw_immediates.txt` に保存。合格: `0x102540=0x2403ff02`(-0xFE)、`0x102900=0x2403ffa6`(-0x5A)、`0x10C754=0x2403ffac`(-0x54)、`0x102890=0x2403ffad`(-0x53)、`0x1024F0=0x240300fd`(0xFD)。generated code の `addiu` 符号表記は raw bytes と一致しており、PS2Recomp の符号拡張誤り仮説は棄却。
- 住所訂正: KI-20261126-10 が `0x10C758` としていた命令は実際 `0x10C754` の `addiu $v1, $zero, -0x54` で、`0x10C758` は後続の `syscall 0`。
- `sub_00102810` (`0x102810-0x1029e0`) は 32 件の syscall wrapper 表と確定。各 entry は `addiu $v1, $zero, N` / `syscall 0` / `jr $ra`。使用値: `0x4B,0x4C,0x4D,0x4E,0x4F,0x50,0x51,0x52,-0x53,0x54,-0x55,0x56,0x57,-0x58,0x59,-0x5A,0x5B,0x5C,-0x5C,0x5D,-0x5D,0x5E,-0x5E,0x5F,-0x5F,0x60,0x61,0x62,0x63`。
- PS2SDK `syscallnr.h`（https://ps2dev.github.io/ps2sdk/syscallnr_8h_source.html 取得）と照合: `0x4B GetOsdConfigParam`、`0x4C GetGsHParam`、`0x4D GetGsVParam`、`0x4E SetGsHParam`、`0x4F SetGsVParam`、`0x50 CreateEventFlag`、`0x51 DeleteEventFlag`、`0x52 SetEventFlag`、`0x54 xlaunch`、`-0x55 iPutTLBEntry`、`0x56 __SetTLBEntry`、`0x57 GetTLBEntry`、`-0x58 iProbeTLBEntry`、`0x59 ExpandScratchPad`、`0x5B GetEntryAddress`、`0x5C/-0x5C EnableIntcHandler/iEnableIntcHandler`、`0x5D/-0x5D`、`0x5E/-0x5E`、`0x5F/-0x5F`、`0x60 KSeg0`、`0x61 EnableCache`、`0x62 DisableCache`、`0x63 GetCop0` と一致。
- 一致しない 2 件: `-0x53`（PS2SDK は `iSetEventFlag = +0x53`）と `-0x5A`（PS2SDK は `Copy = +0x5A`）。両者とも wrapper 表内で正値 `0x52` / `0x59` の直後に位置するため、Sony 実ライブラリの i-variant 符号規約が PS2SDK macro と食い違う候補として保持する（確定はしない）。
- `sub_001024D0` は wrapper 3 件: `0x17 = __DisableDmac`、`0xFC = SetAlarm`、`0xFD = PS2SDK 未定義`。`sub_00102530` は wrapper 3 件: `-0x1D = __iDisableDmac`、`-0xFE = PS2SDK 未定義`、`-0xFF = iReleaseAlarm`。PS2SDK は `SetAlarm 0xfc` / `iSetAlarm -0xfd` / `ReleaseAlarm 0xfe` / `iReleaseAlarm -0xff`。本タイトルの表は `0xFC, 0xFD, -0xFE, -0xFF` の並びで、`0xFD` と `-0xFE` が PS2SDK の符号と入れ替わっている。
- `sub_0010C640` (`0x10c640-0x10c880`) は syscall wrapper ではなく本タイトル独自の例外ハンドラと確定。全 GPR を `0x301E80` へ `sq` で保存し、HI/LO/SA を `0x302080..0x3020A0` へ保存、`Status/Cause/EPC/BadVaddr` を read、`EPC = 0x110000 - 0x38C0 = 0x10C740` を set、EXL クリア後 `eret`。`0x10C740` では `lw $at, 0x4F10($at=0x2C0000)` で handler pointer（slot `0x2C4F10`）を読み `$sp=0x301E80` で `jalr`。その後 `0x10C754` で `syscall -0x54`、続いて context 復元と `eret`。したがって `-0x54` は例外ハンドラ復帰経路の syscall で、通常ライブラリ call ではない。
- 現在の結論: unresolved 5 件のうち 4 件（`-0x53`, `-0x5A`, `0xFD`, `-0xFE`）は「隣接する PS2SDK 名の i-variant / 符号規約違い」候補として位置づけられた。`-0x54` は例外ハンドラ復帰経路で使われる値として挙動は特定できたが名前は未確定。runtime 変更は行っていない。
- handler pointer slot `0x2C4F10` の書き込み元は `sub_0010C018`（`0x10c144`: `sw $s1, 0x4F10($v0)`、`$v0 = lui 0x2C`）と確定。読み出しは `sub_0010C640` の `0x10c744`（`lw $at, 0x4F10($at)`）だけ。つまり例外ハンドラ dispatch 用の単一 slot で、`sub_0010C018` がハンドラを登録する側。`-0x53` / `-0x5A` の Sony 実ライブラリ名は `syscallnr.h` 側に正値定義（`iSetEventFlag 0x53` / `Copy 0x5A`）があるため、誤実装とは判断しない。

### syscall 番号の正式対応（2026-11-26・ps2sdk `ee/kernel/include/syscallnr.h` 照合）

- game 全体の syscall wrapper を機械抽出した（`docs/ai/tmp/r010_syscall_wrappers.py` → `scratch/r010_syscall_wrappers.txt`、168 sites）。
- 確定（ps2sdk と一致）: `func_102780 = SignalSema 0x42`、`func_102790 = iSignalSema -0x43`、`func_1027A0 = WaitSema 0x44`、`func_1027B0 = PollSema 0x45`、`func_1027C0 = iPollSema -0x46`、`func_1027D0 = ReferSemaStatus 0x47`、`func_1027E0 = iReferSemaStatus -0x48`、`func_102B00 = sceSifDmaStat 0x76`、`func_102B10 = iSifDmaStat -0x76`、`func_102B20 = sceSifSetDma 0x77`、`func_102B30 = iSifSetDma -0x77`、`func_102B40 = sceSifSetDChain 0x78`、`func_102B50 = iSifSetDChain -0x78`、`func_1024D0 = _DisableDmac 0x17`、`func_102530 = _iDisableDmac -0x1D`。
- event flag 群（`sub_00102810` の表）は ps2tek の連続番号と games の表記（正値 = 通常版、負値 = interrupt 版）で対応: `0x52 SetEventFlag` / `-0x53 iSetEventFlag`、`0x54 ClearEventFlag` / `-0x55 iClearEventFlag`、`0x56 WaitEventFlag`、`0x57 PollEventFlag` / `-0x58 iPollEventFlag`、`0x59 ReferEventFlagStatus` / `-0x5A iReferEventFlagStatus`、`-0x5C..-0x5F` = iEnable/DisableIntcHandler・iEnable/DisableDmacHandler。→ **`-0x53` と `-0x5A` の不一致は「i-variant の表記違い」として解消**。
- 候補（未確定）: `0xFD` / `-0xFE` / `-0xFF` は `SetAlarm 0xFC` / `ReleaseAlarm 0xFE` 群の interrupt 版。`0x49` は ps2sdk では RFU073。
- **`-0x54` は ps2sdk に定義が無く、games の正値/負値対応（0x53↔-0x53、0x55↔-0x55）にも収まらない**。event flag 群の interrupt 版と整合するが正式名は未確定。確定事項として記載しない。
- 参照: `https://github.com/ps2dev/ps2sdk/blob/master/ee/kernel/include/syscallnr.h`、`https://www.psdevwiki.com/ps2/EE_Syscalls`。

### -0x54 例外ハンドラ登録経路（2026-11-27）

- `python tools\analysis\r006_dump_func_disasm.py sub_0010C018` で `sub_0010C018` を確認。`0x10c128` 以降は handler installer で、`lui $v0, 0x2C` / `sw $s1, 0x4F10($v0)` により引数 `$a0` を handler pointer slot `0x2C4F10` へ保存し、`$s0 = 0x110000 - 0x39C0 = 0x10C640` を `$a1` として `func_102410` を `$a0 = 1, 2, 3` で 3 回呼ぶ。
- `python tools\analysis\r006_dump_func_disasm.py sub_00102410 sub_00102420` で wrapper を確認。`func_102410` は `addiu $v1, $zero, 0xD` / `syscall 0`、`func_102420` は `addiu $v1, $zero, 0xE` / `syscall 0`。ps2tek では `0x0D = SetVTLBRefillHandler`、`0x0E = SetVCommonHandler`、`0x0F = SetVInterruptHandler` である。したがって `sub_0010C018` の installer は V handler 登録 syscall 群を使う例外ハンドラ登録候補。
- `python tools\analysis\r006_callers.py func_102410` は direct caller 4 件を返し、すべて `sub_0010C018` 内。`python tools\analysis\r006_callers.py func_10C018` は direct caller 1 件を返し、`sub_002980B0` の `0x2980f0` から呼ばれる。`sub_002980B0` は `lui $a0, 0x30` / `addiu $a0, -0x7340` で `$a0 = 0x2F8CE0`（`\MODULES\MODULE.PAK;1` path 候補）を渡す。
- `python tools\analysis\r006_dump_func_disasm.py sub_0010C278` で SetSyscall installer を確認。`0x10c294` で `$s0 = 0x2C4F60` を作り、`0x2C4F60` / `0x2C4F68` / `0x2C4F70` の syscall number / handler pair を `func_10C268`（`syscall 0x74 = SetSyscall`）へ渡す。さらに `0x2C4F78` 以降の pair を `func_10C258` 経由で解決して `func_10C268` へ渡す。`python tools\analysis\r006_callers.py func_10C278` は direct caller 1 件を返し、startup `sub_0010CC58` の `0x10cc98` から呼ばれる。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --findhex 0xffffffac --out scratch\hk_elf_ffac_find.txt` は `count=0` を返した。ELF data 側に `-0x54` を u32 として保持する table entry は見つかっていない。したがって `-0x54` は SetSyscall table 経由で game 側 handler を差し替えた証拠ではなく、例外ハンドラ復帰経路で直接 `syscall` される kernel 側 syscall 番号候補として残る。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x10C128 --out scratch\hk_elf_10c128_refs.txt` は `count=0` を返した。`0x10C128` installer 自体は data pointer 参照を持たず、`sub_002980B0` からの direct call 経由で実行される。
- 現在の解釈更新: `-0x54` の名前は ps2sdk / psdevwiki の event flag 群では確定できない。ただし使用箇所は `sub_0010C640` 例外ハンドラが user handler を呼んだ直後の復帰 syscall であり、`sub_0010C018` が `0x2C4F10` slot と syscall `0xD` 群でハンドラを登録する経路と接続した。正式名は未確定のまま、R003 の docs/static blocker として保持する。runtime 変更は行わない。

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
- `docs\ai\tmp\r003_syscall_raw_immediates.py` で raw ELF word を decode。合格: `scratch\r003_syscall_raw_immediates.txt` に 5 命令の raw word と surrounding 命令を保存し、PS2Recomp の符号拡張表記が raw bytes と一致することを確認。`docs\ai\tmp\r006_dump_func_disasm.py` で `sub_001024D0` / `sub_00102530` / `sub_00102810` / `sub_0010C640` の命令列を保存。PS2SDK `syscallnr.h` 全文を取得し `sub_00102810` の 29 値中 27 値を照合一致。失敗点: `-0x54` の syscall 名は未確定。
- `python tools\analysis\r006_dump_func_disasm.py sub_0010C018 sub_00102410 sub_00102420 sub_0010C278 sub_0010CC58` を実行。合格: `scratch\r006_dump_func_disasm.txt` に handler installer、syscall `0xD` / `0xE` wrapper、SetSyscall installer、startup 呼び出し列を保存。失敗点: `-0x54` の正式名は未確定。
- `python tools\analysis\r006_callers.py func_102410 func_10C018 func_10C278` を実行。合格: `scratch\r006_callers.txt` に `sub_002980B0 -> sub_0010C018`、`sub_0010CC58 -> sub_0010C278`、`sub_0010C018` 内の syscall wrapper 呼び出しを保存。失敗点: installer 自体の data pointer 参照は未検出。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --findhex 0xffffffac --out scratch\hk_elf_ffac_find.txt` を実行。合格: `count=0` を保存。失敗点: ELF data 側に `-0x54` table entry がないことは kernel 側 syscall 番号の可能性を排除しない。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x10C128 --out scratch\hk_elf_10c128_refs.txt` を実行。合格: `refs to 0x0010c128: count=0` を保存。失敗点: indirect call 不在を意味しない。
- 未実施: Ghidra による SCE 呼び出し完全列挙、リエロカ詳細、syscall 番号の runtime 解決実装、IOP `module.pak` の詳細解析。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（ELF 解析完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
