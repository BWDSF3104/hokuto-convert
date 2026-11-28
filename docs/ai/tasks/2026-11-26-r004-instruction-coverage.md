# R004 命令対応率の測定

**Status**: 進行中（run86 23a2d0 監視起動）
**Date**: 2026-11-26
**Next Action**: run86 監視通知を解析し、0x23a2d0 実行・次の missing target・target 到達・black/performance transition を確認

## 意図 / 背景

PS2Recomp が本タイトルの ELF をどの程度翻訳できるかを、デコード可能率だけでなく**意味論の正確さ**と**実行到達**まで含めて測定する。「再コンパイルできること」と「ゲームが正常動作すること」を分離して判定する。

## 調査結果 / 変更内容

### 測定は 3 層に分ける（判定基準の確定）

| 層 | 測定内容 | 測定方法 | 合格基準（暫定） |
|---|---|---|---|
| L1 翻訳 | decode 失敗・Unhandled instructions | `ps2_recomp` を ELF に対して実行し出力を計数・opcode 別に集計 | decode 失敗 0（他タイトル実証で達成例あり） |
| L2 意味論 | 翻訳結果の値が PS2 と一致するか | 命令単位の回帰テスト（PS2Recomp 同梱 `ps2x_tests` ＋ 追加テスト）で不一致を列挙 | 不一致 0。既知の不一致（下表）は修正済みであること |
| L3 実行 | ブートして対戦画面に到達するか | `ps2xRuntime` で起動し PCSX2 とフレーム比較 | 対戦 1 試合を完走 |

**「命令対応表」は L1 だけでなく L2 の不一致を含む表として作成する**（decode できるが誤値の命令が実測で確認されているため）。

### 確定（PS2Recomp 側の既知の L2 不一致・2026-11 時点の open issue）

- `PSLLH/PSRLH/PSRAH` shift 16-31（#434）／`PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW`（#397）／`PROT3W`（#435）
- VU0 macro-mode `VRNEXT/VRGET/VRINIT/VRXOR`（#439）／VU1 interpreter の vf0 タイミング（#393）
- `BC0T/BC0TL` 常に不成立・`BC0FL/BC0TL` delay slot 無条件実行
- 過去修正例: MMI2 の `PMADDH/PHMADH/PMSUBH/PHMSBH` opcode 誤写（#194・2026-08 に修正）→ **修正が進行中であり、使うコミット時点の網羅性は固定できない**

### 参考実測値（他タイトル・issue #351）

- 4.89MB retail ELF・18,876 関数・**decode 失敗 0**・生成 7.31M 行（生成 51 秒）・MSVC unity ビルド 28.6 分・guest 実行到達
- 教訓: L1 は達成例あり。L3 は stub 134 設定（適用 133）＋ runtime の GS/VU 未完成が壁。生成コードの巨大さ（7.31M 行）はビルド時間・メモリ負荷として本プロジェクトにも乗る（`low_memory_mode` は単一出力 worker になる制約あり）

### 暫定実測（Capstone・2026-11-26）

- 対象: `/SLPM_666.60` の executable PT_LOAD。offset `128`、vaddr `0x00100000`、filesz `2,081,664`、語数 `520,416`。
- Capstone MIPS32 little-endian での語単位試行: decoded `436,060`、invalid `84,356`。invalid にはデータ領域・R5900 独自命令・Capstone 未対応命令が混在するため、この値を PS2Recomp の decode 失敗率と同一視しない。
- 上位 mnemonic: `nop` 61,671、`addiu` 55,611、`jal` 35,433、`lui` 29,261、`lw` 25,146、`sw` 22,226、`mtc1` 18,477、`lwc1` 14,379、`swc1` 12,565、`b` 11,325。
- 主要 primary opcode（PS2Recomp の `instructions.h` 定数で読み替えた値）: `0x00` SPECIAL 148,260、`0x09` ADDIU 55,611、`0x11` COP1/FPU 46,731、`0x03` JAL 35,433、`0x0f` LUI 29,866、`0x23` LW 25,146、`0x2b` SW 22,226、`0x1e` LQ 10,447、`0x1f` SQ 10,422、`0x37` LD 9,023、`0x3f` SD 7,641、`0x10` COP0 3,369、`0x1c` MMI 444、`0x12` COP2/VU0 macro 748、`0x32` LWC2 474、`0x3a` SWC2 508、`0x36` LDC2/LQC2 76、`0x3e` SDC2/SQC2 56。
- COP1 系は `mtc1` 18,477、`lwc1` 14,379、`swc1` 12,565、`cvt.s.w` 4,310、`add.s` 3,902、`sub.s` 2,616、`mul.s` 2,125、`div.s` 1,619 など多く、FPU 依存が高い。
- COP2/VU0 関連は primary `0x12` 748、`0x32` 474、`0x3a` 508、`0x36` 76、`0x3e` 56。COP2 format 内訳では `0x0c` 544 が最多。
- MMI primary `0x1c` は 444。MMI function 内訳は `0x01` 45、`0x20` 45、`0x09` 43、`0x02` 34、`0x29` 32、`0x28` 30 など。
- `syscall` 348 が観測され、SCE syscall stub が必要になる下限の目安になる。
- `0x1e` / `0x1f` は PS2Recomp 側では LQ/SQ として扱われ、大量に存在する。MMI/VU0 macro 系とは別枠で扱う必要がある。

### 実測（PS2Recomp・2026-11-26）

- PS2Recomp は `scratch\vendor\PS2Recomp` を shallow clone し、`scratch\build\PS2Recomp` で CMake 設定・`ps2_recomp` ターゲットビルドに成功した。使用コンパイラは Visual Studio 2022 BuildTools の MSVC 19.44.35230.0。
- 最小 TOML `scratch\ps2recomp_hokuto.toml` で本 ELF を処理した結果:
  - Functions discovered: `5582`
  - Symbols: `0`, sections: `8`, relocations: `0`
  - Functions processed: `5582`, recompiled: `5582`, stubs: `0`, skipped: `0`, decode failures: `0`
  - Generated functions: `5582`
  - Indirect fallback promotions: `204`（fallback entries `151300`）
  - Unhandled instructions: `8015`
  - Warnings: `204`, errors: `8015`
- 上記 8015 件の内訳は `scratch\ps2recomp_report_summary.txt` に保存。上位は `SPECIAL 0x1` 739、`COP2 0xC` 577、`opcode 0x3A` 518、`opcode 0x32` 488、`opcode 0x1D` 287、`opcode 0x13` 273、`opcode 0x3C` 271、COP0 format 系多数。
- unhandled の大半は 2 関数に集中: `sub_002C7D80` 4968 件、`sub_002EF348` 2842 件。次点 `sub_002EEC88` 96 件、`sub_002EE290` 81 件、`sub_002C4BE0` 26 件。これらは関数境界誤認またはデータ混入の可能性が高い。
- 上記 7 関数を TOML の `skip` で除外した再実行 `scratch\ps2recomp_hokuto_skip.toml` では:
  - Functions processed: `5582`, recompiled: `5575`, skipped: `7`, decode failures: `0`
  - Unhandled instructions: `1`
  - Warnings: `192`, errors: `1`
  - Indirect fallback promotions: `192`（fallback entries `42192`）
  - 唯一の error は `sub_002EF308 addr=0x2ef33c - Unhandled COP0 instruction format: 0x1C raw=0x43800000`
- 除外後の残 warning はすべて `unresolved JR/JALR` の control-flow warning で、関数内間接分岐の fallback entry 昇格。decode 失敗そのものではなく、jump table / indirect call の解決不足として扱う。
- `sub_002EF308` を追加除外し、`output_worker_threads = 1` で再実行した `scratch\ps2recomp_hokuto_skip2.toml` では:
  - Functions processed: `5582`, recompiled: `5574`, skipped: `8`, decode failures: `0`
  - Unhandled instructions: `0`
  - Warnings: `192`, errors: `0`
  - Indirect fallback promotions: `192`（fallback entries `42192`）
- `output_worker_threads = 4` の追加除外実行では `Internal error: combined output completion queue is missing index 5580` が発生し、`output_worker_threads = 1` で解消した。生成物出力の並列 worker に関する再現実験が必要。
- `scratch\ps2recomp_stdout_skip2.txt` の control-flow warning を集計した結果: warnings `192`、unique functions `96`、unique unresolved addresses `177`、promoted fallback entries `42192`。
- promoted 上位: `sub_00270A50` 10568、`sub_00242E80` 3888、`sub_001330A0` 2312、`sub_0013F940` 1816、`sub_00104548` 1676、`sub_001342D0` 1392、`sub_0011B860` 1196、`sub_00137000` 1096。
- 各 warning は最大 2 件で、同一関数内の複数 indirect branch を指す。jump table 候補として TOML の `jump_tables` / `entry_points` / `patches` を試す対象は、promoted 上位関数から優先する。
- `ps2_analyzer.exe` をビルドし、`scratch\ps2recomp_analyzer.toml` を生成した。embedded SCE symbol DB から 423 件の SCE SDK symbol match を発見し、292 関数を rename、131 関数を追加した。entry point は `_start`、entry call は `_InitSys`、`sub_001029E0`、`sub_001234D0`。
- analyzer TOML に 8 関数 skip、`single_file_output = true`、`output_worker_threads = 1`、`patch_syscalls = true` を適用して再実行した結果: Functions processed `5613`、recompiled `5446`、stubs `159`、skipped `8`、decode failures `0`、Additional entrypoints `66579`、Indirect fallback promotions `186`（fallback entries `41632`）、Unhandled instructions `0`、Warnings `186`、Errors `0`。
- analyzer 適用で control-flow warning は 192 から 186 に減少したが、promoted 上位関数は同じ。`jump_tables` の自動生成は analyzer TOML に含まれず、手動 jump table 解決は未実施。
- `ps2_runtime` / `ps2x_tests` / `ps2EntryRunner` は `scratch/vendor/PS2Recomp` への MSVC 互換最小パッチでビルド成功。L2 は `ps2x_tests` 523/523 合格。L3 は `ps2EntryRunner.exe` が本 ELF を load し、entry `0x100008` 実行、IOP module.pak 読み込み、GS 初期化、`\DATA\HK_I.IDX;1` 検索成功まで到達。実験パッチで invalid 0xFF path と `cdvdman:84` を解消し、tick 130 まで frame upload 継続。その後 pc=0x6 直接分岐で停止。
- 生成物: `scratch\ps2recomp_out\ps2_recompiled_functions.cpp` 113,089,673 bytes、`register_functions.cpp` 10,599,470 bytes。除外版は `scratch\ps2recomp_out_skip\`、追加除外版は `scratch\ps2recomp_out_skip2\` に生成。

### L3 missing target の直接原因（run21・2026-11-26）

- `scratch\ps2EntryRunner_run21.txt` で、`sub_0028E300` の保存 `$ra` 候補 `0x1feff80` が `sub_00292250` の `sq $s0, 0x0($sp)` によって `0x6` に上書きされる順序を確認した。
- 直接経路: `sub_0026DBF0` が `0x1feff80` に `0x12324c` を保存 → `0x12324c` から `sub_0028E300` 呼び出し → `sub_0028E300` が同じ `0x1feff80` に `0x123254` を保存 → `sub_00297FE0` 内の `0x298034` から `sub_00292250` 呼び出し → `sub_00292250` が callee frame base `0x1feff80` に `$s0=0x6` を書き込み → `sub_0028E300` epilogue の `jr $ra` が `ra=0x6` になる。
- `sub_00292250` は frame `-0x50` で `$ra` を保存しない。`target=0x292250` の caller `sp=0x1feffd0` なら callee frame base は `0x1feff80` となり、`sub_0028E300` の frame `-0x40` / saved `$ra` 領域と重なる。
- `func_297FE0` への直接 `jal` / 直接参照は生成コードにない。run21 trace は `0x1027a0 -> 0x297fe0 -> 0x1201b0 -> 0x1027c0 -> 0x292250` を示し、syscall stub 経由または return target 経由の dynamic entry 候補が残る。
- `sub_001027A0` / `sub_001027C0` は syscall stub で、`handleSyscall(rdram, ctx, 0x0u)` 後に `jr $ra` する。strict return diagnostics 無効時は return target が `dispatchGuestBranch` を通らず、`target=0x297FE0` の watch-call が出ない可能性がある。

### L3 missing target の callback stack overlap 候補（run22・2026-11-26）

- `scratch\ps2EntryRunner_run22.txt` は strict return diagnostics ON で実行し、run21 と同じ saved `$ra` 破損を再現した。
- `SetupThread(stack=-1, size=0x10000)` は main `$sp` を `0x1FF0000` に設定し、`excludeAsyncCallbackStackRange(0x1FF0000, 0x2000000)` を呼ぶ。
- `reserveAsyncCallbackStack()` は callback stack top から `0x10` 引いた `0x1FEFFF0` を返し、`EeScheduler` は callback invocation の `$sp==0` をこの値に正規化する。
- callback 側 `sub_00297FE0` は frame `-0x20` で `0x1feff80` に保存 `$ra` を置き、`0x298034` から `sub_00292250` を呼ぶ。
- `sub_00292250` は frame `-0x50` で `$ra` を保存せず、callee frame base `0x1feff80` に `sq $s0, 0x0($sp)` で `0x6` を書く。
- main 側 `sub_00123020` は caller `$sp=0x1feffb0` から `sub_0028E300` を呼び、`sub_0028E300` は frame `-0x40` で同じ `0x1feff80` に保存 `$ra` を置く。
- run22 では `target=0x292250 source=0x298034 callerSp=0x1feffd0 savedRaAddr=0x1feff80` の watch-call 後、`pc=0x292258 sp=0x1feff80` で `0x1feff80` に `0x6` が書かれ、main thread の `sub_0028E300` epilogue `jr $ra` が `ra=0x6` になる。
- 第一候補は async callback stack の隔離。callback stack が main stack の保存 `$ra` 領域と重ならない領域へ移れば、この破損は解消する可能性がある。
- PS2Tek/Play! 参照により、`SetupThread(stack=-1)` の main stack は RAM 上位の予約領域として扱われることを確認した。本 runtime の exclusion `[0x1FF0000,0x2000000]` は main stack 予約領域の上位側であり、run22 で観測される main stack 使用領域 `[0x1FE0000,0x1FF0000)` を保護していない。第一候補は `SetupThread` の exclusion を `sp-stackSize..sp` にし、callback stack を `0x1FE0000` 以下へ確保する案。runtime の heap hard limit `0x1F00000` と callback floor を静的評価した範囲では `0x1FDC000..0x1FE0000` 確保は衝突しない。
- 未確認: callback queue から `sub_00297FE0` へ入る直接ログ、callback return `target=0x6` の直接ログ、`SetupThread` exclusion が直接原因である最終確認。

### L3 callback stack 隔離実験（run24・2026-11-26）

- `SetupThread` の `stack=-1` exclusion を `sp-stackSize..sp`、つまり `0x1FE0000..0x1FF0000` へ変更した実験版を build した。Build log は `scratch\build_ps2EntryRunner_callback_isolation.log`、成果物更新日時は `2026/11/26 13:21:08`。
- `PS2X_CALLBACK_STACK_DIAG=1` で実行した `scratch\ps2EntryRunner_run24_callback_isolation_diag.txt` では、`callback-stack:setup-thread` が `exclusionBase=0x1fe0000 exclusionEnd=0x1ff0000` を出力し、callback reserve は `oldTop=0x1fe0000 newTop=0x1fdc000 returnedSp=0x1fdfff0` になった。
- 以前の `EeScheduler:missing-target thread=1 entry=0x100008 branch_pc=0x28e514 ra=0x6 sp=0x1feffb0` は 0 件で、tick 10680 まで `run:tick` が継続した。
- `guest-branch:missing-target` は 16 件残るが、すべて `kind=Return op=JR $ra target=0x0` であり、以前のような saved `$ra=0x6` による EeScheduler 停止ではない。詳細は `docs/ai/known-issues/KI-20261126-08-ps2entryrunner-return-target-zero.md`。

### jump table 候補（2026-11-26）

- promoted 上位 `sub_00270A50` の末尾付近に明示的な jump table 候補がある。生成コード `scratch\ps2recomp_out_analyzer_skip\ps2_recompiled_functions.cpp` では `0x275e98` の `lhu $v0, 0x0($a1)`、`0x275e9c` の `addiu $v0, $v0, -0x4E20`、`0x275eb0` の `sll $v0, $v0, 2`、`0x275eb4` の `lui $v1, 0x2F` / `addiu $v1, $v1, 0x5200`、`0x275ebc` の `lw $v0, 0x0($v0)`、`0x275ec0` の `jr $v0` として出力されている。
- 対応する table base は guest vaddr `0x2F5200`、file offset `0x1F5280`、52 entries と推定した。dump は `scratch\hk_elf_jump_table_2f5200.txt`。targets は `0x275EC8`〜`0x276154` の分岐先で、生成コード内の switch 候補と一致する。
- TOML の `[[jump_tables.table]]` は `address`, `base_register`, `entries = [{index,target}]` を受け取る。`base_register` は config_manager で parse されるが、`CodeGenerator::setConfiguredJumpTables()` は `address -> targets` の map しか作らず、`ControlFlowAnalyzer` も table address 検出後の lookup にしか使わない。つまり現行実装では `base_register` は control-flow 解決に直接影響しない。
- `scratch\ps2recomp_analyzer_jump_tables.toml` で `0x2F5200` の 52 entries を明示指定して `ps2_recomp` を再実行した。結果は Functions processed `5613`、recompiled `5446`、stubs `159`、skipped `8`、decode failures `0`、Additional entrypoints `66579`、Indirect fallback promotions `186`（fallback entries `41632`）、Unhandled instructions `0`、Warnings `186`、Errors `0` で、analyzer skip 版から変化しなかった。
- 理由候補: `0x275EC0` の `jr $v0` は自動 jump table 解決で switch 化済みであり、`sub_00270A50` の warning は `0x272308`, `0x275C6C`, `0x275C80` の `JALR` を指す。`0x275C6C` は table `0x2E3E60` 経由だが table entries が関数外 call target である可能性が高く、configured jump table が local switch targets を増やせない場合は warning は残る。
- warning 一覧を `scratch\hk_jump_warnings_summary.txt` に保存した。186 warning rows は重複を含む 93 関数、174 unique addresses。promoted 上位は `sub_00270A50` 10568、`sub_00242E80` 3888、`sub_001330A0` 2312、`sub_0013F940` 1816、`sub_00104548` 1676。

### warning 分類（2026-11-26）

- `docs\ai\tmp\hk_classify_jump_warnings.py` で `scratch\ps2recomp_stdout_analyzer_jump_tables.txt` の control-flow warning を再解析し、`scratch\hk_jump_warning_classification.txt` を生成した。
- 結果: warning rows `186`、unique functions `93`、unique indirect jump addresses `174`、生成コード comment との match `174`。
- 重要: `unresolved JR/JALR at ...` の後続アドレス列は jump target ではなく、その関数内で unresolved として fallback 昇格された indirect JR/JALR 命令アドレスの列。以前 `hk_jump_warnings_summary.txt` の `targets=` は target 候補ではなく warning 対象命令アドレスの集合だった。
- 命令内訳: `jalr` 173 件、`jr` 1 件。runtime dispatch 内訳: `IndirectCall` 173 件、`IndirectJump` 1 件。
- 唯一の `jr` indirect jump は `sub_00104548` の `0x1045FC` で、`jumpTarget = GPR_U32(ctx, 4)` から `$a0` 経由の dynamic jump。残りは `JALR` による indirect call。
- 関数別の indirect branch 数上位: `sub_0011B860` 48、`sub_00104548` 46、`sub_002C5250` 34、`sub_00119150` 8、`sub_00137000` / `sub_001CE960` / `sub_00270A50` / `sub_00280D00` / `sub_00281720` 各 6。
- 現行 `ControlFlowAnalyzer` の configured jump table 解決は、`lw` + `addu` + `jr` パターンから推定した table address を lookup する。warning 対象の多くは `JALR $reg` の dynamic call で、warning 命令アドレスそのものを configured jump table の key にしても local switch 化は期待できない。
- したがって jump table 実験で削減できなかった warning の大半は、local switch 解決ではなく dynamic entry / indirect call dispatch 側で扱うべき候補として分類した。

### dynamic entry 候補の静的評価（2026-11-26）

- `sub_00104548` の唯一の `JR` indirect jump `0x1045FC` は、生成コード上で `lui $v0, 0x2F`、`addiu $v0, -0x1AF0`、`sll $v1, $a0, 2`、`addu $v1, $v1, $v0`、`lw $a0, 0x0($v1)`、`jr $a0` の computed jump table として読める。table base は guest vaddr `0x2EE510`、index limit は `sltiu $v1, $a0, 0x59` から 89 entries と推定した。
- `docs\ai\tmp\hk_jump_table_2ee510.py` で ELF から table を dump した。合格: `scratch\hk_jump_table_2ee510.txt` に 89 entries を保存。全 target は `0x104604`〜`0x104d14` の `sub_00104548` 内アドレスであり、external dynamic entry ではない。
- `docs\ai\tmp\hk_make_jump_table_toml2.py` で `0x2EE510` の 89 entries を追加した `scratch\ps2recomp_analyzer_jump_tables2.toml` を生成し、`ps2_recomp.exe` を再実行した。合格: `scratch\ps2recomp_stdout_analyzer_jump_tables2.txt` に decode failures `0`、Unhandled instructions `0`、Warnings `186`、Errors `0` を保存。失敗点: `0x2EE510` 明示指定だけでは warning/promoted 数が `186` / `41632` から変化しなかった。
- 理由: `sub_00104548` の warning は `0x1045FC` の `JR` だけでなく、`0x104B0C` 以降の 45 件 `JALR $v1` を含む。代表例 `0x104B0C` は `lw $v1, 0x44($sp)` 後に `jalr $v1` し、return address は `0x104B14`。同型の `lw $v1, 0x44($sp)` / `jalr $v1` が複数箇所にある。
- 現在の解釈: `sub_00104548` の `JR` は local switch であり configured jump table で解決可能な候補だが、warning 本体は stack frame に保存された function pointer 経由の indirect call である。jump table 解決ではなく、runtime の indirect call dispatch または function pointer table の静的特定が必要。
- 次の検証: `sub_0011B860` / `sub_002C5250` の high-count JALR についても、`lw $reg, offset($sp)` 由来の function pointer 呼び出しか、register 経由の virtual dispatch かを docs/static で分類する。runtime 変更は行わない。

### high-count JALR 関数の静的分類（2026-11-26）

- `docs\ai\tmp\hk_high_count_jalr_context.py` で `sub_0011B860` と `sub_002C5250` の warning 対象命令アドレスを stdout から抽出し、生成コード上の直前命令を `scratch\hk_high_count_jalr_context.txt` に保存した。
- `sub_0011B860` の warning 対象は stdout 上で 24 unique addresses（classification の 48 は warning row 重複を含む）。全 `JALR` が `$s7` を呼ぶ。`docs\ai\tmp\hk_sub_0011B860_s7_writes.py` による関数内 `$s7` 書き込みは `0x11b880` の `daddu $s7, $a3, $zero` と `0x11b93c` の `ld $s7, 0x98($sp)` の 2 系統。したがって `sub_0011B860` は引数 `$a3` または stack `0x98($sp)` から受け取った function pointer を呼ぶ dispatcher である。
- `sub_002C5250` の warning 対象は stdout 上で 17 unique addresses（classification の 34 は warning row 重複を含む）。`JALR $v0` / `JALR $v1` の直前に `lw $v0, 0x4760($v1)`、`lw $v1, 0x474C($v0)`、`lw $v1, 0x4750($v0)`、`lw $v1, 0x475C($v0)`、`lw $v1, 0x4754($v0)`、`lw $v1, 0x4758($v0)`、`lw $v0, 0x4734($v1)`、`lw $v0, 0x473C($v1)`、`lw $v0, 0x4740($s2)` などが現れる。`lui $v1, 0x8007` と組み合わせると `0x80074734`〜`0x80074764` 付近の固定 high-memory function pointer table 経由の dispatch として読める。
- 現在の解釈: high-count JALR 関数は local jump table ではなく、register / stack / fixed high-memory table から function pointer を取得して呼ぶ dispatcher である。configured jump table で local switch 化できる対象ではなく、runtime の indirect call dispatch または function pointer table の静的特定が必要。
- `0x80074000`〜`0x800747A8` は public info で `libosd` kernel patch area として知られる。`sub_002C5250` 内で `lui $v0/$v1/$s2, 0x8007` 後に `0x4734`〜`0x47A8` offset を load/store する pattern が確認でき、`0x80074780` と `0x800747A8` も同じ範囲内にある。したがって `sub_002C5250` の high-count JALR は単なる game-local table ではなく、libosd patch area 内の function pointer / patch state を参照する dispatch として読むのが妥当。
- `sub_0011B860` の direct caller を 1 件確認した。`0x292038` の `jal func_11B860` 直前に `lui $a3, 0x29` / delay slot `addiu $a3, 0x20A0` があり、`$a3 = 0x2920A0` を渡している。生成コードには `sub_002920A0_0x2920a0` が存在するため、この caller では `sub_0011B860` が `sub_002920A0` を呼ぶ function pointer dispatcher として使われている。
- `sub_002C5250` 内の high-memory load/store を抽出した。`0x8007` base に対する offset は `0x4700`, `0x4728`, `0x472C`, `0x4730`, `0x4734`, `0x4738`, `0x473C`, `0x4740`, `0x4744`, `0x4748`, `0x474C`, `0x4750`, `0x4754`, `0x4758`, `0x475C`, `0x4760`, `0x4764`, `0x4768`, `0x476C`, `0x4770`, `0x4778`, `0x47A8` で、`0x80074700`〜`0x800747A8` の libosd patch area 内を dense に参照する。JALR 直前の load は `0x4760`, `0x4764`, `0x474C`, `0x4750`, `0x475C`, `0x4754`, `0x4758`, `0x4734`, `0x473C`, `0x4740` などで、function pointer table 候補として整合的。
- `sub_0011B860` の `0x98($sp)` 経路は外部 function pointer 供給ではなく、関数入口で `$s7` を stack に save し、後で reload する callee-saved spill/reload と確認した。`0x11b86c` の `sd $s7, 0x98($sp)` と `0x11b93c` の `ld $s7, 0x98($sp)` のみが関数内で `0x98($sp)` を参照する。
- public info で libosd patch は `ExecPS2`, `SetOsdConfigParam`, `GetOsdConfigParam` を newer version に置換し、`SetOsdConfigParam2`, `GetOsdConfigParam2` を追加する。syscall numbers は `SetOsdConfigParam=0x4a`, `GetOsdConfigParam=0x4b`, `SetOsdConfigParam2=0x6e`, `GetOsdConfigParam2=0x6f`。`sub_002C5250` は `0x800747A8` の bit を読み、`$a0` の bitfield を mask/or/write で更新するため、OSD config helper 候補として妥当。ただし関数名や syscall entry との直接対応は未確定。
- `sub_0011B860` には `0x11bf14` の recursive `jal func_11B860` があり、直前に `daddu $a3, $s7, $zero` で同じ function pointer を再渡している。したがって `sub_0011B860` は外部 caller から渡された function pointer を保持して再帰的に呼ぶ dispatcher でもある。
- `sub_002C5250` の `0x800747A8` bitfield 更新は `ConfigParam` の bitfield 写しと一致した。確認した mask/or は bit0 (`0x1`), bits1-2 (`0x6`), bit3 (`0x8`), bit4 (`0x10`), bits5-12 (`0x1FE0`), bits13-15 (`0xE000`)、さらに offset `0x2` の halfword copy である。これは `spdifMode`, `screenType`, `videoOutput`, `japLanguage`, `ps1drvConfig`, `version`, そして language/timezone を含む上位 halfword に対応する。したがって `sub_002C5250` は libosd patch area の OSD config word を user buffer へ読む GetOsdConfigParam 系と、user buffer から patch area へ書く SetOsdConfigParam 系の両方を含む helper として強い候補になった。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `0x11B860u` / `0x11b860u` を検索した結果、関数定義、switch label、内部 recursive call、`0x292038` の direct call 以外に直接参照はなかった。したがって生成コード上で確認できる recursive 以外の caller は `0x292038` の 1 件だけである。残る dynamic entry は indirect call 側であり、静的 caller 一覧からは追加特定できない。
- `sub_00104548` の stack function pointer 供給元を静的に特定した。`sub_00104548` は入口で `$a0` を `0x44($sp)` に保存し、warning 対象の `JALR $v1` は `lw $v1, 0x44($sp)` 後に `$v1` を呼ぶ。`scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `jal func_104548` を検索すると direct call は `sub_00105308` 内 4 件と `sub_00105448` 内 2 件だけである。
- `sub_00105448` は `$a0` を `$s0` に保存し、`sub_0010C9A0` を呼んだ後、`lui $a0, 0x10` / `addiu $a0, 0x52B8` で `$a0 = 0x1052B8` を作り、`$a1 = $sp`, `$a2 = 0xFFFFFFFF`, `$a3 = $s0` として `sub_00104548` を呼ぶ。したがって `sub_00105448` 経由では `sub_00104548` の JALR target は固定 `0x1052B8` である。
- `sub_00104548` は `$a3` を `$s6` に保存し、`sub_00104370` を呼ぶ際に `lw $a0, 0x44($sp)` で元の `$a0` を再渡す。`sub_00104370` は `$a0` を `$s5` に保存して `sub_00105308` へ渡し、`sub_00105308` は `$a0` を変更せず `sub_00104548` へ再帰的に渡す。つまり `sub_00104548 -> sub_00104370 -> sub_00105308 -> sub_00104548` の direct cycle は function pointer を保存・再渡すだけで、target を変更しない。
- `sub_00104548` 内の JALR 直前では `$a2` に `0x28`, `0x6`, `0x75`, `0x29`, `0x30`, `0x20` などの syscall number 相当 constant を設定している。public info の PS2SDK syscall numbers では `0x20=CreateThread`, `0x28=EnableDispatchThread`, `0x29=ChangeThreadPriority`, `0x30=ReferThreadStatus`, `0x6=__LoadExecPS2`, `0x75=__print` である。
- `sub_00104548` が呼ぶ `0x1052B8` は `$a2` を `$a0` に写して `sub_001041F8` を呼ぶ。`sub_001041F8` は `0x2C4B18` の counter を読み、`0x30D600 + counter` へ syscall number byte を書き、counter を増やして `sub_00103C50` を呼ぶ。したがって `sub_00104548` の dynamic JALR は、少なくとも direct call chain 上では syscall number queue helper `0x1052B8` への固定 call として分類できる。
- `sub_002C5250` を追加で静的解析した。関数内には `0x80074000`, `0x80074088`, `0x80074138`, `0x800742A8`, `0x80074350`, `0x80074498` の byte load、`0x800747B0` 先頭への 0x80-byte copy、`0x80074760` / `0x80074764` などの function pointer load、`0x1000f000` への `sw 4` と `0x1000f000` bit 4 polling が含まれる。public info で `0x1000f000` は EE INTC_STAT である。
- 現在の解釈更新: `sub_002C5250` は OSD config helper だけでは説明が狭く、libosd patch area の state/function pointer を参照しつつ EE interrupt status を扱う patch-state helper 候補として広い。runtime syscall override へ直接反映するより、まず patch area state と interrupt status の初期値・更新順序を docs/static で整理すべき。
- 次の検証: `sub_002C5250` の helper 候補を runtime syscall override へ反映するかは、実装開始指示があるまで docs/static 判定に留める。`sub_00104548` の残る dynamic entry 候補は、外部から `0x1052B8` 以外の `$a0` を渡す indirect caller があるかだが、生成コード上の direct caller では `0x1052B8` 供給が確認できた。runtime 変更は行わない。

### sub_00104548 direct caller cluster 再整理（2026-11-27）

- `python tools\analysis\r006_callers.py func_104548` の現行生成コード逆引きで、`func_104548` の direct caller は 6 件と再確定した。内訳は `sub_00105308` 内 4 件、`sub_00105448` 内 1 件、`sub_001054C8` 内 1 件である。以前メモにあった `sub_00105448` 2 件は、`sub_001054C8` を含めた direct caller 数として読み替える必要がある。
- `sub_00105308` の入口 `0x105308` は `$a0` を変更せず `func_104548` を呼ぶ。この `$a0` は caller `sub_00104370` から `$s5` 経由で渡された function pointer である。`sub_00104370` の direct caller は `sub_00104548` 内 `0x104ad0` の 1 件だけで、`lw $a0, 0x44($sp)` により `sub_00104548` 入口で保存された元の `$a0` を再渡している。したがって `sub_00104548 -> sub_00104370 -> sub_00105308 -> sub_00104548` は function pointer を保存・再渡す direct cycle であり、外部から新しい target を供給する経路ではない。
- `sub_00105308` 内の残り 3 件の direct call は `$a0` を固定 helper へ設定する。`0x10537c` と `0x1053c4` は `lui $a0, 0x10` / `addiu $a0, 0x5260` で `$a0 = 0x105260` を作り、`0x105418` は `sub_0010C9A0` 経過後に `lui $a0, 0x10` / `addiu $a0, 0x52B8` で `$a0 = 0x1052B8` を作る。
- `sub_00105448` は `$a0` を `$s0` に保存し、`sub_0010C9A0` 経過後に `$a0 = 0x1052B8`、`$a1 = $sp`、`$a2 = 0xFFFFFFFF`、`$a3 = $s0` として `func_104548` を呼ぶ。`sub_001054C8` は同型で `$a0 = 0x1052E0` を作る。したがって外部 direct caller 群は `0x1052B8` / `0x1052E0` への固定 helper call として分類できる。
- helper target の静的分類:
  - `0x105260` は `$a1` の count、`$a2` の byte value、`$a3` の cursor を受け取り、count が 0 なら 1 を返し、`$a2 < 0x100` なら cursor 先へ byte を書き cursor と count を更新する queue writer 候補。
  - `0x1052B8` は `$a2` が非ゼロなら `func_1041F8($a2)` を呼ぶ syscall queue helper。`func_1041F8` は `0x2C4B18` の counter を読み、`0x30D600 + counter` へ syscall number byte を書き、counter を増やし、条件により `func_103C50` で flush する。syscall `0xA` には flush 経路が明示されている。
  - `0x1052E0` は `$a2` が非ゼロなら `func_1042A8($a2)` を呼ぶ syscall helper。`func_1042A8` は syscall `0xA` に対して `func_1041C0(0xD)` 後に `func_1041C0(0xA)` を呼び、それ以外では `func_1041C0($a2)` を呼ぶ。`func_1041C0` は `0x1000F130` の bit `0x8000` が clear な場合に syscall number byte を `0x1000F180` へ書く。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x104548 --out scratch\hk_elf_104548_refs.txt` は `refs to 0x00104548: count=0` を返した。ELF data 側に `0x104548` への直接 pointer は見つかっていない。生成コード検索でも `0x104548u` は関数定義、switch label、direct call dispatch にのみ現れ、data pointer 候補はない。
- 現在の解釈更新: `sub_00104548` の unresolved JALR 群は、local jump table ではなく syscall helper cluster の indirect call dispatch として説明できる。direct caller 上では `$a0` は `0x105260` / `0x1052B8` / `0x1052E0` の helper target、または `sub_00104548` 自身の保存 pointer の再渡りに限定される。残る未解決は、生成コード/data pointer から見えない runtime indirect caller が `0x104548` へ別の function pointer を渡す経路の有無である。runtime 変更は行わない。

### sub_0011B860 sort comparator dispatch（2026-11-27）

- `python tools\analysis\r006_callers.py func_292038` は direct caller 0 件を返した。`python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x292038 --out scratch\hk_elf_292038_refs.txt` も `refs to 0x00292038: count=0` を返した。`0x292038` は独立関数ではなく、`sub_00291F90` 内の `jal func_11B860` 命令アドレスである。
- `python tools\analysis\r006_callers.py func_291F90` は direct caller 1 件を返した。`sub_001234D0` の `0x123530` から `jal func_291F90` が呼ばれる。`python tools\analysis\r006_callers.py func_1234D0` は direct caller 1 件を返し、`sub_00100008` の `0x100208` から呼ばれる。したがって静的 direct chain は `0x100008 -> sub_001234D0 -> sub_00291F90 -> sub_0011B860` である。
- `sub_00291F90` の `0x292028`〜`0x29203c` は `lui $a0, 0x31` / `addiu $a0, 0x7000` で `$a0 = 0x317000`、`lui $a3, 0x29` / `addiu $a3, 0x20A0` で `$a3 = 0x2920A0`、`addiu $a2, $zero, 0x8` で `$a2 = 8` を作り、`jal func_11B860` を呼ぶ。`$a1` は `0x291fac` の `lw $a1, -0x7960($gp)` で global counter から供給される。gp 既定値 `0x300000` なら counter address は `0x2F86A0` だが、実行ログの実測 gp は `0x304070` であり、その gp 基準では `0x2FC710` になる。
- `sub_002920A0` は comparator 候補である。`lwc1 $f1, 0x4($a1)` / `lwc1 $f0, 0x4($a0)` で float を比較し、一致時は `lw $v1, 0x0($a0)` / `lw $v0, 0x0($a1)` の int 値で `-1` / `1` を返し、不一致時は `c.le.s` により `1` / `-1` を返す。
- `sub_0011B860` 入口は `$a0` を `$s6`、`$a2` を `$s3`、`$a3` を `$s7` に保存し、`$a1` を `0x0($sp)` に保存する。`$s6` と `$s3` の alignment 検査、`$s3` の element size 検査、`0x0($sp)` の count 検査、`mult $t6, $t5, $s3` による byte size 計算、`ld` / `sd` による 8-byte swap、`jalr $s7` による comparator call が確認できる。したがって `sub_0011B860` の high-count JALR は dynamic entry ではなく、sort comparator dispatch として説明できる。
- 現在の解釈更新: `sub_0011B860` の warning 対象 `jalr $s7` は、`sub_00291F90` が渡す comparator `0x2920A0` を呼ぶ generic sort helper の call である。`sub_0011B860` 自体の外部 indirect caller を追加特定する必要はなく、R004 の jump table blocker としては comparator function pointer の静的解決側で扱える。runtime 変更は行わない。

### 0x317000 sort table と count 供給経路（2026-11-27）

- `python tools\analysis\r006_dump_func_disasm.py sub_00291F90` で `sub_00291F90` の `$a1` 供給元を再確認。`0x291fac` は `lw $a1, -0x7960($gp)` であり、sort 対象 count は global counter `gp-0x7960` から供給される。gp 既定値 `0x300000` なら address は `0x2F86A0` だが、実行ログの実測 gp `0x304070` 基準では `0x2FC710` になる。gp 相対の供給元自体は CONFIRMED、絶対 address は gp 実測値に依存。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x2F86A0 --out scratch\hk_elf_2f86a0_refs.txt` は `refs to 0x002f86a0: count=1` を返した。ELF data 側に `0x2F86A0` への pointer が 1 件あるが、初期値そのものは PT_LOAD 外側・実行時 global として扱う。実測 gp 基準の `0x2FC710` に対する aligned pointer 検索は `scratch\hk_elf_gp_2fc710_refs.txt` で `count=0`。
- `python tools\analysis\r006_dump_func_disasm.py sub_002920F0` で counter 初期化を確認。`sub_002920F0` の `0x29210c` は `sw $zero, -0x7960($gp)` で count を 0 に戻す。同じ関数は `0x322B80` を base に stride `0x40`、count `0xBB8` の初期化 loop を持ち、`0x292140` で `func_29AA80` へ tail jump する。
- `python tools\analysis\r006_dump_func_disasm.py sub_00292DA0` で counter 増加と table 書込を確認。`sub_00292DA0` は末尾 `0x292fa8`〜`0x292fb0` で `lw $v1, -0x7960($gp)` / `addiu $v1, $v1, 0x1` / `sw $v1, -0x7960($gp)` を行い、entry 追加時に count を 1 増やす。
- `sub_00292DA0` の `0x292ef8`〜`0x292f28` は `lw $t0, -0x7960($gp)` で現在 count を読み、`lui $a0, 0x31` / `addiu $a0, 0x7000` で `0x317000` を作り、`sll $a3, $t0, 3` で `count * 8` を計算し、`sw $t0, 0x0($a2)` で `0x317000 + count*8` へ現在 count を書く。さらに `0x292f04` / `0x292f10` / `0x292f48` / `0x292fa4` 付近で `0x317004 + count*8` へ float 相当値を書く。したがって `0x317000` table は 8-byte entry `{u32 index; float value}` 候補である。STRONGLY_SUPPORTED。
- `sub_00292DA0` は同時に `lui $a1, 0x32` / `addiu $a1, -0x5180` で `0x31AE80` を作り、`sll $s0, $t0, 4` で `count * 16` を計算し、`0x31AE80 + count*16` へ float / u16 / byte などの entry payload を書く。`0x317000` の index は `0x31AE80` 側の 16-byte entry を指す可能性が高い。STRONGLY_SUPPORTED。
- `python tools\analysis\r006_dump_func_disasm.py sub_00291E80` で sort 後の entry 処理を確認。`sub_00291F90` は `0x317000 + i*8` の先頭 u32 を読み、`sll $v1, $v1, 4` で 16 倍して `0x31AE80` base に加え、`jal func_291E80` を呼ぶ。`sub_00291E80` は entry `+4` / `+6` の u16 を読み、`gp-0x795C` base の別テーブルを参照し、entry 先頭を 0 にして `func_290FA0` を呼ぶ。これは sort 後の index indirect table 処理として整合する。CONFIRMED。
- `python tools\analysis\r006_callers.py func_292DA0 func_2661F0 func_152F30` で entry 追加経路を確認。direct chain は `sub_00152F30 -> sub_002661F0 -> sub_00292DA0` である。`sub_002661F0` は `0x26634c` で `jal func_292DA0` を呼び、`$a0 = $sp + 0x10`、`$a1` に object 内の count、`$a2 = 0x40` を渡す。`sub_00292DA0` はこの追加件数に応じて `0x317000` / `0x31AE80` / global count を更新する。
- `0x317000` table の最大 entry 数は静的に 2000 と確定できる。`0x31AE80 - 0x317000 = 0x3E80 = 16000` bytes であり、entry size 8 なら 2000 entries。`sub_00291F90` の `slti $v0, $a1, 0x7D0` も 2000 上限と一致する。CONFIRMED。
- 現在の解釈更新: `sub_00291F90` の dynamic entry 問題は、`0x317000` 自体が jump table ではなく `{index, float}` の sort 用 index table として説明できる。`sub_0011B860` の `jalr $s7` は comparator dispatch、`sub_00291F90` の `lw $v1, 0x0($s0)` は index table 読み取り、`sub_00291E80` は index 経由の entry 処理である。残る未解決は、`0x317000` / `0x31AE80` の実行時内容と、`sub_002661F0` の上位 caller がどのゲーム状態から entry を追加するかである。runtime 変更は行わない。

### entry 追加経路の上位と indirect dispatch 残候補（2026-11-27）

- `python tools\analysis\r006_callers.py func_281D10` で `sub_00281D10` の direct caller 28 件を確認。caller は `sub_001500A0`, `sub_00150DD0`, `sub_00150FA0`, `sub_001512F0`, `sub_001518F0`, `sub_00151F00`, `sub_001520F0`, `sub_001521D0`, `sub_001524B0`, `sub_00152770`, `sub_00152BA0`, `sub_00152F30`, `sub_00154890`, `sub_001548F0`, `sub_00155B10`, `sub_00155BA0`, `sub_00155E20`, `sub_00156450`, `sub_001565A0`, `sub_00156840`, `sub_001569F0`, `sub_00156CB0`, `sub_00156E10`, `sub_00157160`, `sub_00157B90`, `sub_00158710`, `sub_00158810`, `sub_00158840` である。
- `sub_00281D10` は `0x281f6c`〜`0x282504` 付近で `func_1512F0`, `func_1518F0`, `func_152F30`, `func_150FA0`, `func_150DD0`, `func_1548F0`, `func_158840` などを呼ぶ状態分岐候補である。`sub_001500A0` / `sub_00150FA0` / `sub_001512F0` は `sub_00281D10` を呼ぶため、`0x150000` 番地群と `sub_00281D10` は相互参照を持つ状態機械 cluster として扱う。STRONGLY_SUPPORTED。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x281D10 --out scratch\hk_elf_281d10_refs.txt` と `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x150000 --out scratch\hk_elf_150000_refs.txt` を実行。`0x281D10` への aligned data pointer は 0 件、`0x150000` への aligned data pointer は 0 件（102 件は unaligned 一致）。したがって上位 entry は direct call / static data pointer ではなく dynamic dispatch 候補。UNKNOWN。
- `sub_00242E80` の warning 対象 `0x2433b4` は `lw $v0, 0x64($s1)` / `lw $v0, 0x28($v0)` / `jalr $v0` である。object field `+0x64` が handler table pointer、`+0x28` が handler function pointer 候補。jump table ではなく object callback dispatch。CONFIRMED。
- `sub_001330A0` の warning 対象 `0x1332b8` も `lw $v0, 0x64($s4)` / `lw $v0, 0x28($v0)` / `jalr $v0` であり、`sub_00242E80` と同じ object callback dispatch pattern。CONFIRMED。
- `sub_0013F940` の warning 対象 `0x13f984` / `0x13f9d8` は `lw $v1, 0x5C($s2)` 経由で `+8` / `+0` の function pointer を呼ぶ。object field `+0x5C` が handler table pointer 候補。jump table ではなく object callback dispatch。CONFIRMED。
- `sub_001342D0` の warning 対象 `0x134c48` は `lw $s0, 0x44($s2)` 後に `jalr $s0` である。object field `+0x44` が function pointer 候補。jump table ではなく object callback dispatch。CONFIRMED。
- `sub_00137000` の warning 対象 `0x137090`, `0x1372ec`, `0x137334` は `lw $v0, 0x64($s4)` / `lw $v0, 0x28($v0)` 経由の object callback dispatch、および `lw $v0, 0x201C($s0)` 経由の global table dispatch を含む。jump table ではなく callback / global table dispatch。CONFIRMED。
- `sub_00270A50` の warning 対象 `0x272308`, `0x275C80` は `$s6` を呼ぶ。`sub_00270A50` 入口 `0x270a70` で `$s6 = $a2` である。direct caller `sub_002700B0`, `sub_00270150`, `sub_00270160`, `sub_002701D0`, `sub_00270250`, `sub_002702B0` は `$a2` に `0x27140`, `0x27350`, `0x271C0`, `0x27360`, `0x27320`, `0x27330` の固定 handler address を渡す。したがって `sub_00270A50` の `jalr $s6` は unknown dynamic entry ではなく、caller が供給する callback handler dispatch として説明できる。STRONGLY_SUPPORTED。
- `sub_00270A50` の `0x275c6c` 付近には table load 由来の `jalr $v0` もある。これは callback iterator 内の table dispatch 候補だが、table 初期値・実行時内容は未特定。UNKNOWN。
- 現在の解釈更新: R004 の high-count indirect dispatch 残候補は、local jump table ではなく object callback dispatch / caller-supplied handler dispatch に分類できる。`sub_00242E80`, `sub_001330A0`, `sub_0013F940`, `sub_001342D0`, `sub_00137000` は object field 経由の function pointer call、`sub_00270A50` は `$a2` 経由の callback dispatch、`sub_00104548` は syscall helper cluster、`sub_0011B860` は sort comparator dispatch である。残る未解決は、`0x150000` 番地群の状態機械 entry 供給元、object field `+0x64` / `+0x5C` / `+0x44` の初期化元、`sub_00270A50` 内 table dispatch の table 内容である。runtime 変更は行わない。

### dynamic task dispatcher（2026-11-27）

- `python tools\analysis\r006_dump_func_disasm.py sub_00123A30` で `sub_00123A30` を確認。入口 `0x123a3c` は `lw $s0, -0x7CC4($gp)` で current task pointer を読み、`0x123a58` の `lw $v0, 0x0($s0)` / `0x123a5c` の `jalr $v0` で task 先頭 field `+0x00` を function pointer として呼ぶ。delay slot で `lw $a0, 0x4($s0)` を読み、task field `+0x04` を引数として渡す。CONFIRMED。
- `sub_00123A30` の task node layout 候補: `+0x00` function pointer、`+0x04` argument、`+0x08` flags、`+0x0C` next pointer、`+0x10` next pointer / queue link。`0x123a64`〜`0x123ab4` で flags bit 1 / bit 2 に応じて `+0x0C` / `+0x10` を queue head/tail global へ反映し、`0x123ab8` / `0x123abc` で `+0x00` / `+0x08` を 0 にして task を消費する。STRONGLY_SUPPORTED。
- `python tools\analysis\r006_callers.py func_123A30` で direct caller 3 件を確認。`sub_00123020` の `0x1232f8`、`sub_001234D0` の `0x123550`、`sub_00288B70` の `0x288fc4` から呼ばれる。`sub_00123020` は main init、`sub_001234D0` は main loop 候補、`sub_00288B70` は別状態機候補。CONFIRMED。
- `python tools\analysis\r006_callers.py func_12FEA0` で `sub_0012FEA0` の direct caller 1 件を確認。`sub_0012F1D0` の `0x12f39c` から呼ばれる。`sub_0012FEA0` は `lw $a0, 0xE0($s3)` で得た object field に `+0x00 = $s2`、`+0x04 = 0`、`+0x08 = $s1`、`+0x0C = $s0` を書き、`0x13FF40` 相当値を `0xD0($s3)` へ保存する。task queue 本体とは別候補だが、object callback / task record 初期化候補として関連する。HYPOTHESIS。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x2F833C --out scratch\hk_elf_2f833c_refs.txt` を実行。gp 既定値 `0x300000` における `gp-0x7CC4` の絶対 address は `0x2F833C`。ELF data 側の aligned pointer 参照は `count=0`。これは static data pointer ではなく実行時 queue head であることを支持する。CONFIRMED（静的参照不在のみ）。
- 実行ログの実測 gp `0x304070` 基準では `gp-0x7CC4` は `0x2FC3AC`、`gp-0x7CC0` は `0x2FC3B0`。`scratch\hk_elf_gp_2fc3ac_refs.txt` と `scratch\hk_elf_gp_2fc3b0_refs.txt` の aligned pointer 参照は `count=0`。gp 相対 dispatch は CONFIRMED、絶対 queue head address は gp 実測値に依存。
- 現在の解釈更新: `0x150000` 番地群の dynamic entry 供給元の一つとして、`sub_00123A30` の task queue dispatch が静的に特定できた。task node 先頭 `+0x00` の function pointer が `jalr $v0` され、`+0x04` が引数になる。残る未解決は、task node の enqueue 元、`gp-0x7CC4` / `gp-0x7CC0` の初期化元、`0x150000` 番地群の各 handler がどの task record 経由で登録されるかである。runtime 変更は行わない。

### gp 実測値と task allocator 候補（2026-11-27）

- 実行ログの `run:tick` では `gp=0x304070` が観測される。gp 既定値 `0x300000` を前提にした絶対 address 変換は、実行時 gp 基準では次になる。
  - `gp-0x7CC4` = `0x2FC3AC`
  - `gp-0x7CC0` = `0x2FC3B0`
  - `gp-0x7960` = `0x2FC710`
- `hk_elf_ref_lookup.py` による aligned pointer 検索:
  - `0x2FC3AC`: `count=0`
  - `0x2FC3B0`: `count=0`
  - `0x2FC710`: `count=0`
  - 出力: `scratch\hk_elf_gp_2fc3ac_refs.txt`, `scratch\hk_elf_gp_2fc3b0_refs.txt`, `scratch\hk_elf_gp_2fc710_refs.txt`
- `sub_00123710` は pool base `0x31B114` 付近から object/task record を取り出し、`func_124090` で空き index を取得し、`func_123FD0` で list へ連結し、`func_11EB30` で初期化する候補。`0x150000` 番地群の多数の caller から呼ばれる。STRONGLY_SUPPORTED。
- `sub_00123FD0` は pool object の `0x2C($pool)` / `0x30($pool)` を head/tail として、node `+0x08` / `+0x0C` を双方向 link する list append 候補。`sub_00123A30` の `gp-0x7CC4` / `gp-0x7CC0` と同一 queue かどうかは未確定。HYPOTHESIS。
- `sub_001CEDC0` は object field `+0xE0` が 0 の場合に `func_123710` を呼び、その結果を `0xE0($object)` へ保存する。`sub_0012FEA0` は `0xE0($object)` 先頭に `+0x00 = $s2`、`+0x04 = 0`、`+0x08 = $s1`、`+0x0C = $s0` を書く。task-like record 初期化候補。STRONGLY_SUPPORTED。
- 未解決: `gp-0x7CC4` / `gp-0x7CC0` へ current task pointer を設定する direct store は `sub_00123A30` の消費更新と `sub_00123AF0` / `sub_00123B00` の clear 以外に見つかっていない。enqueue 元は list append 経由、object field 経由、または runtime での dynamic write のいずれか。runtime 観測へ移行する場合は、`gp=0x304070` における `0x2FC3AC` / `0x2FC3B0` の書き込みと、`sub_00123710` 返り値の object/task record 追跡が有効。

### 0x150000 cluster の task record 初期化候補（2026-11-27）

- `sub_001500A0` の `0x150420` で `func_123710` を呼び、返り値 `$v0` を `0x28($s4)` が指す object の `+0xE0` へ保存する。生成コード `scratch\ps2recomp_out_analyzer_jump_tables2\ps2_recompiled_functions.cpp` line 391836〜391862。
- 続けて `0x150460` で `0xE0($v0)` を読み、task-like record の次を書き込む。
  - `+0x00 = 0`
  - `+0x04 = float`
  - `+0x10 = $s2`
  - `+0x14 = $s2`
  - `+0x18 = float`
  - `+0x1C = float`
- `sub_001500A0` は `func_123710` の返り値 object へ `+0xD4 = 0x157B90` も設定する。これは state machine / handler table 候補。STRONGLY_SUPPORTED。
- `sub_0012FEA0` の `0xE0($s3)` への `+0x00` / `+0x04` / `+0x08` / `+0x0C` 書き込みと、`sub_001500A0` の `0xE0($v0)` 初期化は同じ object field `+0xE0` task record を扱う候補だが、同一 layout と断定はできない。HYPOTHESIS。
- `gp-0x7CC4` / `gp-0x7CC0` への direct store は静的生成コード上では `sub_00123A30` の queue 消費更新と clear 以外に見つからない。task record が queue へ連結される経路は、`sub_00123FD0` の list append、object field 経由、または runtime dynamic write のいずれかとして未確定。

### runtime task queue watch run39（2026-11-27）

- 隔離実験として `ps2TraceGuestWrite` に `0x2FC3AC` / `0x2FC3B0` watch を一時追加し、`ps2EntryRunner` を再ビルドして baseline ELF を実行した。実行後に header 変更を revert し、baseline executable を復元した。
- log: `scratch\r004_task_watch_run39.log`。
- 観測:
  - `pc=0x100160` の初期 zero write で `0x2fc3a0` size 0x10 が `0x2FC3AC` を含み、`0x2fc3b0` size 0x10 が `0x2FC3B0` を含む。
  - `pc=0x123b1c` / `pc=0x123b20` で `0x2FC3B0` / `0x2FC3AC` への zero write。これは `sub_00123B00` の queue clear 候補。
  - tick 1920 までの範囲で、non-zero の task head / tail 設定 write は観測されなかった。
- 失敗点: baseline heap 上限のままのため `[r010:alloc-fail]` 12 件。task queue へ non-zero current task を設定する write は、この実行範囲では未観測。
- 次の runtime 観測条件: 案 B heap 上限隔離ビルドで task queue watch を有効化し、`0x2FC3AC` / `0x2FC3B0` への non-zero write、`pc`、`ra`、`gp`、`valueLo` を取得する。静的解析だけでは enqueue 元を確定できない。

### runtime task queue watch run40（case B・2026-11-27）

- 隔離実験として case B の heap constants / callback floor 分離と task queue watch を scratch 内 PS2Recomp に一時適用し、`ps2EntryRunner` を再ビルドして `scratch\extracted\SLPM_666.60` を実行した。実行後に scratch 実験変更を revert し、baseline executable を復元する。
- build: `r004_caseb_watch_build`、`state=exit:0`、成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe`、55,473,152 bytes、2026/11/27 12:40:58。警告は既存の `LNK4006` / `LNK4088` のみ。
- run: `r004_caseb_watch_run40`、launcher pid `4560`、child `ps2EntryRunner` pid `10644`。tick 9120 到達後に launcher と child を停止した。
- log: `scratch\r004_caseb_watch_run40.log`。
- R010 heap 側は成功を再現:
  - `[guestMalloc:target-candidate] addr=0x8cb140 size=0x1700040 alignment=0x10 heapEnd=0x1fcb180`
  - `[r010:dl-return] source=0x119a04 v0=0x8cb140 top=0x2c81d8 topSize=0x0 binMap=0x0 sbrkCur=0x39b100`
  - `[r010:mgr-create] source=0x1231d4 mgrBefore=0x0`
  - `[r010:alloc-fail]` 0 件、`[r010:heap-guard]` 0 件。
- callback stack 側は case B の floor 分離を維持:
  - `[callback-stack:init] callbackFloorLimit=0x1f00000 floor=0x1f00000 top=0x2000000`
  - `[callback-stack:exclude-applied] base=0x1fe0000 end=0x1ff0000 newTop=0x1fe0000 floor=0x1f00000`
  - `[callback-stack:reserve] oldTop=0x1fe0000 newTop=0x1fdc000 returnedSp=0x1fdfff0 floor=0x1f00000`
  - 2 回目の reserve で `oldTop=0x1fdc000 newTop=0x1fd8000 returnedSp=0x1fdbff0 floor=0x1f00000`
- task queue watch 観測:
  - `pc=0x100160` の初期 zero write: `0x2fc3a0` size 0x10 が `0x2FC3AC` を含み、`0x2fc3b0` size 0x10 が `0x2FC3B0` を含む。
  - `pc=0x123b1c` / `pc=0x123b20` で `0x2FC3B0` / `0x2FC3AC` への zero write。queue clear 候補。
  - tick 9120 までの範囲で、non-zero の task head / tail 設定 write は観測されなかった。
- 進行状態: tick 9120、`pc=0x2a46b0`、`activeThreads=4`、`dma=1`、`gif=1`、`gsw=0`、`vif=0`。
- 判定: case B は R010 heap 確保失敗の解消を task queue watch 付きビルドでも再現したが、R004 の task queue enqueue 元はこの実行範囲では未特定。次は object callback field / task record link を対象にした追加 watch、またはより長い実行窓での観測条件を設計する。mainline 実装は行わない。

### object callback field +0x64 初期化候補（2026-11-27）

- `sub_00242E80` 内の `0x244528` で `func_20D090` から object を取得し、`+0x50` / `+0x54` / `+0x58` / `+0x5C` / `+0x60` / `+0x64` を初期化する列がある。この列では `+0x64 = 0`。
- 一方 `sub_00253F90` 候補では、`func_1CDBE0` 経由で得た object `$s0` の `+0x4` が `0xB` の場合に、`func_20D090` が返す新 object の `+0x64` へ `$s0` を保存する。生成コード line 1687050〜1687095。
- 同じ `+0x64` が object 型によって handler table pointer、source object pointer、または callback context になり得る。単一構造体とは断定しない。STRONGLY_SUPPORTED。
- `sub_0013F940` の `+0x5C` 経由 dispatch と `sub_00242E80` の `+0x5C` 初期化は関連候補だが、同一 object 型かは未確定。HYPOTHESIS。

### object callback +0x64 / +0x28 静的追跡（2026-11-27）

- `sub_00253F90` の caller を `python tools\analysis\r006_callers.py` で確認した。direct caller は `sub_00289160` の `0x28936c`、`sub_002C0CD0` の `0x2c0d0c` / `0x2c0d2c` の 3 件。
- `sub_00253F90` 内部は `func_1CDBE0` の返り値を `$s0` に保持し、続いて `func_20D090` を呼ぶ。`func_20D090` 返り値 `$v0` に対して source object の `+0x4` を検査する:
  - `+0x4 == 0xB` のとき `sw $s0, 0x64($v0)`。生成コード line 1687094〜1687095。
  - `+0x4 == 0xA` のとき `sw $s0, 0x50($v0)`。生成コード line 1687113〜1687114。
- これは `+0x64` が object 型 `0xB` の source object 参照、`+0x50` が object 型 `0xA` の source object 参照になり得ることを示す。STRONGLY_SUPPORTED。
- `sub_00242E80` 側の初期化列 `0x244528` 以降は `func_20D090` 返り値 object へ `+0x50=0`、`+0x54=0`、`+0x58=0`、`+0x5C=0x3DF5C28F`、`+0x60=0x41A00000`、`+0x64=0` を書く。生成コード line 1604426〜1604460。
- `sub_00242E80` 内の consumer `0x24337c` / `0x243398` は `lw $v0, 0x64($s1)` 後 `lw $v0, 0x28($v0)` を読み、`0x2433a0` で `$v0 == 0` を検査する。生成コード line 1595573〜1595679。`+0x64` が handler table pointer、`+0x28` が handler function pointer 候補であることは CONFIRMED として維持できる。
- `sub_001330A0` の consumer `0x13329c` / `0x1332a0` も `lw $v0, 0x64($s4)` 後 `lw $v0, 0x28($v0)` を読む。caller は `sub_00131650` の `0x131a1c`。`sub_00137000` は `sub_001330A0` の `0x133260` と `sub_001342D0` の `0x13495c` から呼ばれる。
- `sub_00297FE0` の direct caller は 0 件。callback queue / dynamic entry 経由の到達という従来の解釈は維持。
- `func_123710` の caller は 817 件、`func_20D090` の caller は 787 件。task record / object allocator は広範囲の状態機械 cluster から呼ばれるため、単一の enqueue 元を静的に絞るには object pointer・type・field 値の runtime 観測が必要。
- 次の観測条件: 固定 address watch ではなく、`sub_00253F90` / `sub_00242E80` / `sub_001330A0` / `sub_00137000` / `sub_0013F940` / `sub_00123710` / `sub_00123FD0` / `sub_0012FEA0` / `sub_001500A0` の呼び出し時に object pointer、`+0x4` type、`+0x50` / `+0x5C` / `+0x60` / `+0x64` / `+0xE0` field 値を有限回ログする隔離実験。これにより `+0x64` 初期化元と consumer 側の object 型対応を runtime で対応付ける。

### object field 診断 run41（baseline heap・2026-11-27）

- 隔離実験として scratch 内 `ps2_runtime.cpp` の `dispatchGuestBranch` に object field 診断を追加し、baseline heap 上限のまま `ps2EntryRunner` を実行した。
- build: `r004_obj_diag_build`、`state=exit:0`。
- run: `r004_obj_diag_run41`、launcher pid `15732`、child `ps2EntryRunner` pid `14980`。tick 3240 到達後に launcher と child を停止した。
- log: `scratch\r004_obj_diag_run41.log`。
- 観測:
  - `[r004:obj-entry]` / `[r004:obj]` は 0 件。
  - `[r010:alloc-fail]` が複数件。`heapBase=0x0` / `heapEnd=0x1700000` / `freeHead=0x0` / `freeCount=1` の baseline heap 失敗パターン。
  - `[r010:mgr-create] source=0x1231d4 mgrBefore=0x0` は観測されるが、record manager 生成前の heap 失敗が残る。
  - tick 3240 まで `pc=0x1cddc4` / `0x1cddcc` 中心、`gsw=0` / `vif=0`。
- 判定: object field 診断対象関数はこの実行範囲では dispatch 経由で到達していない。baseline heap 上限のままでは R010 heap 失敗が上流に残り、R004 の object callback / task dispatch 経路へ進む前に停止する。
- 次の観測条件: object field 診断は case B の heap limit `0x2000000` / callback floor `0x1F00000` 分離と同時適用が必要。次回は case B constants + object field 診断を同一 scratch ビルドに適用し、`[r004:obj-entry]` / `[r004:obj]` を取得する。
- 実験後、scratch 診断変更は revert し、baseline executable を復元済み。実験差分は `scratch\r004_obj_diag_vendor.diff` に保存。

### object field 診断 run42（caseB heap + object field・2026-11-27）

- 隔離実験として scratch 内 `ps2_runtime.cpp` の `dispatchGuestBranch` に object field 診断を追加し、case B の heap limit `0x2000000` / callback floor `0x1F00000` 分離を同一 scratch ビルドに適用して `ps2EntryRunner` を実行した。
- build: `r004_caseb_obj_diag_build`、`state=exit:0`。
- run: `r004_caseb_obj_diag_run42`、launcher pid `9256`、child `ps2EntryRunner` pid `7504`。tick 25080 到達後に launcher と child を停止した。
- log: `scratch\r004_caseb_obj_diag_run42.log`。
- 観測:
  - `[r004:obj-entry]` / `[r004:obj]` は 0 件。診断対象 `0x253F90` / `0x242E80` / `0x1330A0` / `0x137000` / `0x13F940` / `0x123710` / `0x123FD0` / `0x12FEA0` / `0x1500A0` への `dispatchGuestBranch` target は 0 件。
  - `[r010:alloc-fail]` は 0 件。`[guestMalloc:target-candidate] addr=0x8cb140 size=0x1700040 heapEnd=0x1fcb180`、`[r010:dl-return] source=0x119a04 v0=0x8cb140`、`[r010:mgr-create] source=0x1231d4 mgrBefore=0x0` を観測。
  - callback stack は `floor=0x1f00000`、reserve 後 top `0x1fdc000` / `0x1fd8000` を維持。
  - tick 25080 の `[run:tick]` は `pc=0x2a46b0` / `ra=0x28182c` / `activeThreads=4` / `dma=1` / `gif=1` / `gsw=0` / `vif=0`。
  - 末尾付近の `dispatch:watch-call` は `target=0x292250` / `source=0x298034` の callback loop が継続し、`0x292250 -> 0x297fe0 -> 0x1201b0 -> 0x1027c0` の反復が見える。
- 判定: case B heap 成功時は R010 の boot 初期 heap 失敗は消えるが、object field 診断対象関数は `dispatchGuestBranch` 経由では到達しない。`dispatchGuestBranch` は生成コードが dispatch として emit した分岐のみ観測するため、対象関数が直接 C++ 呼び出しへ最適化されている場合、または実行前に callback loop で停止している場合はこの診断では取得できない。
- 次の観測条件: `dispatchGuestBranch` の target list 拡張だけでは不十分。scratch 内の generated function entry 側、または `ps2_recompiled_functions.cpp` の対象関数入口に object field 診断を追加し、直接呼び出し経路を含む到達を確認する。task queue watch は今回のビルドには含めていない。
- 実験差分は `scratch\r004_caseb_obj_diag_vendor.diff` に保存。実験後は scratch 実験変更を revert し、baseline executable を復元する。

### callback loop 静的確認（run43 準備・2026-11-27）

- run42 末尾の `target=0x292250` / `source=0x298034` は `sub_00297FE0` 内 `0x298034` の `jal func_292250` である。`sub_00297FE0` の direct caller は 0 件で、callback queue / dynamic entry 経由の候補として維持。
- `sub_00292250` 入口は `gp-0x7984`（gp 実測 `0x304070` なら `0x2FC6EC`）を読み、値が 1 でない場合は末尾 `0x2926ec` の `jr $ra` で抜ける。`gp-0x7984` は `sub_00292D00` が 1 に設定し、`sub_00292250` 内の `0x2926e4` で 0 に戻す。`sub_00292D00` の direct caller は `sub_00292700` / `sub_002B3B30` / `sub_002B3DC0` の 3 件。
- `sub_00297FE0` は `gp-0x7910` をインクリメントし `func_1201B0` を呼ぶ。条件分岐後に `gp-0x7908`、`gp-0x7DA8`、`gp-0x7DAC` を読み、`func_1027C0` / `func_102790` / `func_292250` を呼ぶ。したがって run42 の反復は GS callback 相当 entry から `sub_00292250` の state machine を呼ぶ窓として説明できる。
- run43 準備として scratch 内 generated function entry に `[r004:gen-entry]` / `[r004:gen-obj]` / `[r004:gen-task]` 診断を追加した。対象は `sub_00253F90` / `sub_00242E80` / `sub_001330A0` / `sub_00137000` / `sub_0013F940` / `sub_00123710` / `sub_00123FD0` / `sub_0012FEA0` / `sub_001500A0` / `sub_00123A30` / `sub_00289160` / `sub_002C0CD0` / `sub_00292250` / `sub_00297FE0`。caseB heap constants も再適用し、build `r004_gen_diag_build` を開始した。実験差分は `scratch\r004_gen_diag_vendor.diff` と `scratch\r004_gen_diag_generated.diff` に保存。
- task dispatcher 候補 `sub_00123A30` の direct caller は `sub_00123020` `0x1232f8`、`sub_001234D0` `0x123550`、`sub_00288B70` `0x288fc4` の 3 件。`sub_00123FD0` の direct caller は 8 件、`sub_0012FEA0` は 1 件、`sub_001500A0` は 2 件。run43 の `[r004:gen-task]` がこれらの direct call 経路で観測されるかを確認する。
- run43 起動直後の tick は `pc=0x2a46b0` 付近で継続している。生成コード上 `0x2a46b0` は `sub_002A45D0` 内の block で、`lw $v0, 0x8($a0)` 後 `$v0 < 6` なら `0x2a4880` へ分岐し、それ以外は `lui $v1,0x30` / `addiu $v1,-0x6310` / `$v0*4 + $v1` の jump table から `$v0` を読み `jr $v0` する object dispatch 候補である。次診断では `sub_002A45D0` entry と `$a0` object field、jump table target を観測する価値が高い。`sub_002A45D0` の direct caller は `sub_002A4260` 内 `0x2a44c8` / `0x2a4530` の 2 件。

### generated entry 診断 run43（caseB heap・2026-11-27）

- build: `r004_gen_diag_build`、`state=exit:0`、成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe`、56,357,376 bytes、2026-11-27 14:13:03。
- run: `r004_gen_diag_run43`、launcher pid `5168`、child `ps2EntryRunner` pid `19120`。tick 34440 到達後に launcher と child を停止した。
- log: `scratch\r004_gen_diag_run43.log`。集計: `docs\ai\tmp\r004_gen_diag_summary.py` → `scratch\r004_gen_diag_run43_summary.txt`。
- 観測:
  - `[r004:gen-entry]` は `sub_00297FE0` 32 件、`sub_00292250` 32 件、`sub_00123A30` 1 件。診断上限 32 件に達しているため、callback loop 関連の総発生件数は 32 件以上。
  - object target 候補 `sub_00253F90` / `sub_00242E80` / `sub_001330A0` / `sub_00137000` / `sub_0013F940` / `sub_00123710` / `sub_00123FD0` / `sub_0012FEA0` / `sub_001500A0` / `sub_00289160` / `sub_002C0CD0` の generated entry は 0 件。
  - `[r004:gen-task]` は 1 件: `gp=0x304070`、`head=0x0`、`tail=0x0`。`sub_00123A30` 入口時点の task queue は空。静的に `sub_00123A30` は `gp-0x7CC4` から読んだ current task が 0 の場合 `0x123ad8` 経由で return するため、この観測は dequeue 対象なしを示す。
  - `[r004:gen-obj]` は `sub_00123A30` の入口 `s0=0x30b110` について 1 件だけ。これは `sub_00123A30` が `gp-0x7CC4` を読む前の caller 由来 `$s0` であり、current task node と確定できない。
  - R010 heap 成功: `target_candidates=1`、`dl_returns=1`、`mgr_create=1`、`alloc_fails=0`、`heap_guards=0`。
- 判定: generated entry 診断は `dispatchGuestBranch` 経由でない direct call を捕捉できる。run43 では callback loop と task dispatcher への direct call は確認できたが、object callback / task record 候補関数は tick 34440 までの観測窓で到達していない。task queue の head/tail は観測された dispatcher 呼び出しで 0 であり、enqueue 元は依然未解決。
- 次の観測条件: tick 停滞位置 `sub_002A45D0` / `sub_002A4260` の object dispatch を診断対象に追加する。`sub_002A45D0` entry の `$a0`、`+0x4` / `+0x8`、jump table target、および `sub_002A4260` が `sub_002A45D0` 返り値から読む `+0x4` / `+0x8` を観測する。

### object dispatch 診断 run44 準備（2026-11-27）

- run43 実験後、scratch vendor の caseB constants を baseline へ戻し、generated file を `scratch\r010_baseline_runner_generated\ps2_recompiled_functions.cpp` から復元し、baseline executable を `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` へ戻した。
- 次実験として `sub_002A45D0` / `sub_002A4260` の generated entry に `[r004:gen-entry]` / `[r004:gen-obj]` / `[r004:gen-dispatch]` を追加した。`sub_002A45D0` では `$a0` の `+4` / `+8` を明示ログする。
- caseB heap constants を再適用し、build `r004_gen_diag2_build` を開始した。実験差分は `scratch\r004_gen_diag2_vendor.diff` と `scratch\r004_gen_diag2_generated.diff` に保存。
- `sub_002A45D0` の object dispatch jump table を ELF から静的抽出した。出力: `scratch\r004_sub_2a45d0_jump_table.txt`。table base は `0x2F9CF0`、object `+8` 値 0..5 はそれぞれ `0x2a46f0` / `0x2a4760` / `0x2a4850` / `0x2a478c` / `0x2a47d4` / `0x2a4864` へ分岐し、6 以上は `0x2a4880` で return 候補。
- 静的な分岐先候補:
  - `+8=0` -> `0x2a46f0`: `func_264B80` / `func_1CB7A0` / `func_264C60` / `func_195190` 等。
  - `+8=1` -> `0x2a4760`: `func_195180` / `func_195160` / `func_27EDC0` 等。
  - `+8=2` -> `0x2a4850`: `func_2A3870` 後、object `+8` を 5 に更新。
  - `+8=3` -> `0x2a478c`: `$s1+0xC` から index を取り `0x2E7190 + index*12` 付近の table から `+8` を読み `func_1444D0` を呼ぶ。
  - `+8=4` -> `0x2a47d4`: `$s1+0x14` を `func_146C70` へ渡す。
  - `+8=5` -> `0x2a4864`: `func_1CD000` / `func_120AE0(1)` 後、object `+8` を 0 に戻す。

### run44待機中の静的追跡（build中・2026-11-27）

- 待機対象: `r004_gen_diag2_build`。status: `scratch\r004_gen_diag2_build.status`、log: `scratch\r004_gen_diag2_build.log`。完了条件: statusが `exit:0`、成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` が更新されること。
- 復帰時に確認するファイル: `scratch\r004_gen_diag2_build.status`, `scratch\r004_gen_diag2_build.log`, `scratch\r004_gen_diag2_vendor.diff`, `scratch\r004_gen_diag2_generated.diff`, `scratch\r010_baseline_runner_generated\ps2_recompiled_functions.cpp`, `scratch\r010_baseline_ps2EntryRunner.exe`。
- 復帰後の次工程: build成功なら `PS2X_CALLBACK_STACK_DIAG=1` で `r004_gen_diag2_run44` を起動し、`scratch\r004_gen_diag2_run44.log` を `docs\ai\tmp\r004_gen_diag2_summary.py` で集計する。その後 docs更新、runner停止、scratch revert、baseline exe復元を行う。
- `sub_002A4260` の direct caller は `sub_002A3150` 5件、`sub_002A3930` 5件、`sub_002BA0B0` 1件。`sub_002A45D0` の direct caller は `sub_002A4260` 内 `0x2a44c8` / `0x2a4530` の2件。
- `sub_002A4260` は `$s1 = $a0` として object を保持し、`+0x8` state、`+0xC` index、`+0x14` value を読む。`0x2a44c8` で `func_2A45D0` を呼び、返り値 object の `+0x4` を `$a0`、`+0x8` を `$a1` として `func_1444D0` へ渡す。`0x2a4530` でも `func_2A45D0` を呼び、返り値 object の `+0x8` を `0xFFFF` と比較して `$s1+0x8` を更新する。
- `sub_002A45D0` の object dispatch block `0x2a46b0` は `$s1 = $a0`、`$v0 = +0x8`、`$v0 < 6` なら jump table `0x2F9CF0 + $v0*4` へ分岐し、`0x2a4880` で return する。分岐先では `+0x8` を `1`, `3`, `5`, `4`, `2`, `0` などへ更新する状態機械として読める。
- 上位連鎖候補: `sub_00288B70 -> sub_002B9800 -> sub_002B9DF0 -> sub_002B9FA0 -> sub_002BA0B0 -> sub_002A4260 -> sub_002A45D0`。もう一方は `sub_00288B70 -> sub_002B9800 -> sub_002B9B60 -> sub_002B9CE0 -> sub_002BA0B0 -> sub_002A4260 -> sub_002A45D0`。
- `sub_00288B70` は `sub_00289510` の `0x289b70` / `0x289bb4` から呼ばれる。`sub_00288B70` 内には `0x288ed8` の `jal func_2B9800` と、別 block `0x288fc4` の `jal func_123A30` がある。したがって run43で観測された task dispatcher direct call と run44対象の object dispatch は、同じ `sub_00288B70` 状態機械 cluster の別 block として関連する可能性が高い。
- `sub_002BA0B0` は `$s2 = $a0`、`$s1 = $a2` を保持し、stack `0x40($sp)` へ 0x4CF 語を copy した後、`func_29EA60` の index から `$s1 + index*12` 付近の table valueを読み、条件により `func_2A4260` を `0x2ba158` で呼ぶ。`sub_002A4260` の `$a0` は `0x40($sp)` 付近の stack object 候補である。
- run44解析用集計 script を `docs\ai\tmp\r004_gen_diag2_summary.py` に追加した。出力予定: `scratch\r004_gen_diag2_run44_summary.txt`。
- `sub_00289510` は `gp-0x7A24` の state object を読み、`+0xC` state を多数の値で分岐する状態機械候補。`gp=0x304070` 基準では state object base は `0x2FC64C`。`0x289b70` / `0x289bb4` で `func_288B70` を呼び、delay slot で `lw $a0, 0x10($v0)` により state object `+0x10` を渡す。
- `sub_00288B70` の block `0x288f00` は `$s1 = $a0` として state object `+0x10` を受け取り、`+0x8` state を読む。同じ block で `func_123610` の返り値 `$s1` を条件に `func_123A30` を `0x288fc4` で呼ぶ。したがって task dispatcher 呼び出しは state object `+0x10` 経由の cluster 内にある。
- `sub_00288B70` の block `0x289004` 付近は `func_289160` を呼び、返り値を `$s0` に保持して `func_289050` を呼ぶ。`sub_00289160` は `0x28936c` で `func_253F90` を呼ぶ jump table 分岐を持ち、table base は `0x2F7D70`、index は `$s0 < 0xA` の範囲。これにより object callback 初期化候補 `sub_00253F90` も `sub_00288B70` 状態機械 cluster と直接接続する。
- `sub_002B9800` は `$a1` から 0x4CF 語を stack `0x20($sp)` へ copy し、`gp-0x7854` の byte 状態に応じて `func_2BA1E0` / `func_2B9DF0` / `func_2B9B60` へ stack buffer を渡す。`sub_002B9DF0` は stack buffer を `0x30($sp)` へ copy し、`func_2A3930` と `func_2B9FA0` を呼ぶ。`sub_002BA0B0` は stack buffer を `0x40($sp)` へ copy し、`func_29EA60` の index から table value を読んで `func_2A4260` を呼ぶ。
- run44初期ログの `tick=8760 pc=0x2a46b0 ra=0x28182c` に対し、`ra=0x28182c` は `sub_00281720` 内 `0x281824` の `jalr $v0` の return address である。`sub_00281720` は `gp-0x7A78` の object を読み、`$a0 = object+0x10`、`$v0 = object+0x30`、`$v0 = [object+0x30]` として `jalr $v0` する。gp 実測 `0x304070` 基準では `gp-0x7A78` 変数住所は `0x2FC5F8`、ELF data 側の aligned pointer 参照は 0 件。
- `sub_00281720` の direct caller は `sub_00122F10` の `0x122fb8` だけ。したがって `sub_002A45D0` 付近の object dispatch は、`sub_00122F10 -> sub_00281720 -> object+0x30 function pointer` 経由の dynamic call 候補として `sub_00288B70` cluster とは別の入口を持つ可能性がある。
- `sub_00122F10` の direct caller は `sub_001234D0` の `0x123528`。`sub_001234D0` は以前 task dispatcher direct caller として確認した main loop 候補であり、`sub_00122F10` は `func_148470` 返り値 object の `+0x58` bit0 が立っている場合に `func_281720` を呼ぶ。したがって main loop -> object `+0x30` function pointer -> `sub_002A45D0` 付近という入口候補が成立する。
- `sub_00281720` は `gp-0x7A78` の state object を中心に `+0x00` state、`+0x06` sub-state、`+0x08` flag、`+0x0C` counter、`+0x24` value、`+0x30` handler pointer を更新する状態機械候補。`0x281818` で `$a0 = object+0x10` を作り、`0x28181c` の `lw $v0, 0x30($v0)` / `0x281820` の `lw $v0, 0x0($v0)` / `0x281824` の `jalr $v0` で handler を呼ぶ。返り値が 1 なら `+0x00` を 1、返り値が 0 なら `+0x00` を 2 へ進める。
- `sub_00281A50` は state object の `+0x30` handler pointer を設定する候補。`$s1` を state index として `0x2E4B50 + $s1*12` 付近の table から handler address を選び、`sw $a0, 0x30($object)` で object へ保存する。同時に `+0x02` に `$s1`、`+0x0A` に object の旧 `+0x02`、`+0x04` に `-1`、`+0x00` に 0、`+0x0C` に 0 を書く。したがって `sub_00281720` の `jalr [object+0x30]` は、この state transition によって設定された handler 候補である。

### object dispatch 診断 run44（caseB heap・2026-11-27）

- build: `r004_gen_diag2_build`、`state=exit:0`、成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe`。警告は既存の `LNK4006` / `LNK4088` のみ。
- run: `r004_gen_diag2_run44`、launcher pid `16276`。tick 40320 到達後に launcher と child を停止した。
- log: `scratch\r004_gen_diag2_run44.log`。集計: `docs\ai\tmp\r004_gen_diag2_summary.py` → `scratch\r004_gen_diag2_run44_summary.txt`。
- 観測:
  - `[r004:gen-entry]` / `[r004:gen-obj]` / `[r004:gen-dispatch]` は 0 件。診断対象 `sub_002A4260` / `sub_002A45D0` の generated function entry は観測されなかった。
  - R010 heap 成功: `target_candidates=1`、`dl_returns=1`、`mgr_create=1`、`alloc_fails=0`、`heap_guards=0`。
  - 最終 tick は `tick=40320 pc=0x2a46b0 ra=0x28182c sp=0x1feff90 gp=0x304070`。`pc=0x2a46b0` は `sub_002A45D0` の object dispatch block 内だが、`ra=0x28182c` は `sub_00281720` の `jalr [object+0x30]` 後の return address である。
  - 末尾付近の dispatch watch は `target=0x292250 source=0x298034` の callback loop が継続し、`0x292250 -> 0x297fe0 -> 0x1201b0 -> 0x1027c0` と `0x10d850 -> 0x10d290 -> 0x10d600 -> 0x10d2a0` の反復が見える。
- 判定: caseB heap では boot 初期 heap 失敗は消えるが、`sub_002A4260` / `sub_002A45D0` の generated function entry 診断には到達しない。tick pc が `0x2a46b0` 付近にあることは object dispatch 候補の現在位置を示すが、generated function entry 診断が 0 件であるため、この実行では `sub_002A45D0` が診断付き C++ 関数入口から呼ばれていない。`dispatchGuestBranch` 経由でもない。
- 次の観測条件: `sub_00281720` の `jalr [object+0x30]` 直前/直後、または `sub_00281A50` の handler pointer 設定を観測する診断が必要。単体 object dispatch 関数入口診断だけでは、state object `+0x30` が未設定または別 handler へ分岐している可能性を区別できない。
- 実験後、scratch vendor の caseB constants を baseline へ戻し、generated file を `scratch\r010_baseline_runner_generated\ps2_recompiled_functions.cpp` から復元し、baseline executable を `scratch\r010_baseline_ps2EntryRunner.exe` から復元した。

### state object handler 診断 run45 準備（2026-11-27）

- run44で `sub_002A4260` / `sub_002A45D0` の generated function entry 診断が 0 件だったため、次は `sub_00281720` と `sub_00281A50` を診断対象にする。
- `sub_00281720` 入口で `gp-0x7A78` state object の `+0x00`, `+0x02`, `+0x04`, `+0x06`, `+0x08`, `+0x0C`, `+0x10`, `+0x24`, `+0x30` をログし、`+0x30` handler pointer が RAM 内なら handler 先頭 word もログする。
- `sub_00281A50` 入口で同じ state object field をログし、handler pointer 設定前後の状態を比較できるようにする。
- 挿入 script: `docs\ai\tmp\r004_insert_gen_diag3.py`。実験差分: `scratch\r004_gen_diag3_vendor.diff`, `scratch\r004_gen_diag3_generated.diff`。
- caseB heap constants を再適用し、build `r004_gen_diag3_build` を開始した。完了後は `PS2X_CALLBACK_STACK_DIAG=1` で `r004_gen_diag3_run45` を実行し、`[r004:gen-entry]`, `[r004:gen-state]`, `[r004:gen-handler]` を解析する。
- `sub_00281A50` が state object `+0x30` へ保存する table base `0x2E4B50` の stride 12 entries を ELF から dump した。出力: `scratch\r004_281a50_handler_table.txt`。
- table index 21 の `+0` は `0x002a46b0`、`+4` は `0x002a4670`、`+8` は `0x002a45f0`。run44最終 tick の `pc=0x2a46b0` は、この table entry の handler 先頭アドレスと一致する。したがって `sub_00281720` の `lw $v0, 0x30($object)` / `lw $v0, 0x0($v0)` / `jalr $v0` は、`sub_002A45D0` 内 block `0x2a46b0` を直接呼ぶ object dispatch 候補である。
- これは `sub_002A45D0` の関数入口 `0x2a45d0` ではなく、関数内 object dispatch block への dynamic entry である可能性が高い。関数入口診断だけでは捕捉できない理由として整合する。
- state object pointer の初期化経路を静的に特定した。`sub_00123020` の `0x12302c` で `func_120B20` を呼び、`func_120B20` は `0x310000 - 0x76E0 = 0x308920` を返す。delay slot 経路により `sub_00123020` の `$s1` は `0x308920` になる。
- `sub_00123020` の `0x123194` で `func_281CA0` を呼び、delay slot で `$a0 = $s1 + 0xC = 0x30892C` を渡す。`sub_00281CA0` は `$a0` が RAM 内であることを確認後、`func_11EB30(0, 0x34)` 相当の初期化と `func_281A50(0)` を呼び、`gp-0x7A78` へ `$s0 = 0x30892C` を保存する。
- したがって `sub_00281720` / `sub_00281A50` が参照する state object pointer は、gp 実測 `0x304070` 基準の `gp-0x7A78` 変数に保存された `0x30892C` 候補である。`gp-0x7A78` 自体は `0x2FC5F8` だが、保存されている object pointer は `0x30892C` 側。
- run45 診断初版は `gp-0x7A78` の住所を object base として扱っていたため、`gp-0x7A78` に保存された pointer 値を読み、その pointer 先頭の field をログする形へ修正した。修正後の generated diff は `scratch\r004_gen_diag3_generated.diff`。
- build `r004_gen_diag3_build` 初回は `exit:1`。ログは `Unity_0_cxx.obj` を別のプロセスで使用しているため `CL.exe` を実行できない MSB6003。`ps2EntryRunner` プロセスが不在であることを確認後、同じ build を再実行して `exit:0` を確認した。
- run45集計 script を `docs\ai\tmp\r004_gen_diag3_summary.py` に追加し、`python -m py_compile docs\ai\tmp\r004_gen_diag3_summary.py` で syntax 確認済み。出力予定: `scratch\r004_gen_diag3_run45_summary.txt`。
- run45 を `PS2X_CALLBACK_STACK_DIAG=1` で起動した。launcher pid `4768`、log: `scratch\r004_gen_diag3_run45.log`。
- run45初期ログで `sub_00281A50` / `sub_00281720` の `[r004:gen-entry]` を観測した。例: `sub_00281A50` entry `ra=0x281cf4`, `gp=0x304070`, `a0=0x0`, `v0=0x30892c`。`sub_00281720` entry `ra=0x122fc0`, `gp=0x304070`, `a0=0xab588c`, `v0=0x0`, `s0=0x308920`。
- `[r004:gen-state]` は `obj=0x2fc5f8`, `+0=0x892c`, `+2=0x30`, `+4=0x0`, `+6=0x0`, `+8=0x0`, `+C=0x0`, `+10=0x0`, `+24=0x0`, `+30=0x0` を示した。`gp=0x304070` 基準で `gp-0x7A78` の住所は `0x2FC5F8` であり、その住所の先頭 32-bit は `0x0030892C` 候補。したがって state object pointer 候補 `0x30892C` は gp 変数の値として整合する。
- ただし `[r004:gen-state]` の `obj` が `0x2FC5F8` だった。これは修正前の診断が `gp-0x7A78` の住所を object base として扱っていた場合と一致する。生成 file 自体は `stateObj = READ32(gp-0x7A78)` を読む形に修正済みだが、実行 exe が古い診断のままだった可能性が高い。run45を停止し、`ps2EntryRunner.exe` を recycle bin へ送って `r004_gen_diag3_build2` で再ビルドした。
- `sub_00281720` / `sub_00281A50` の disasm では `lw $v0, -0x7A78($gp)` が複数箇所にある。`gp=0x304070` 基準の gp 変数住所は `0x2FC5F8` であり、以前 docs に書いた `0x2FC658` は計算誤り。正しくは `0x304070 - 0x7A78 = 0x2FC5F8`。
- 再ビルド後の `r004_gen_diag3_run45b` でも `[r004:gen-state] obj=0x2fc5f8` を観測した。生成 code は `stateObj = READ32(gp-0x7A78)` を読む形だが、runtime の gp 変数値が `0x2FC5F8` である可能性が高い。この場合 state object base は `0x30892C` ではなく `0x2FC5F8` 候補。
- `sub_00123020` の disasm では `$s1` は `func_120B20` ではなく `func_26D880` の返り値から作られる。`func_26D880` は `lw $v0, -0x7AE4($gp)` を delay slot で返し、`gp=0x304070` 基準では `gp-0x7AE4` 住所は `0x2FC58C`。`sub_00123020` の `0x123194` で `func_281CA0` を呼び、delay slot で `$a0 = $s1 + 0xC` を渡す。したがって `sub_00281CA0` が `gp-0x7A78` へ保存する値は `func_26D880` 経由の値 + 0xC 候補であり、`func_120B20` 由来の `0x30892C` という以前の見立ては未確認。
- `sub_00123020` の `0x123274` で `func_281A50` を呼び、delay slot で `$a0 = 0x15` を渡す。これは handler table index 21 に対応し、`sub_00281A50` が object `+0x30` へ table entry address `0x2E4C4C` を保存する経路と整合する。run45b初期ログの `sub_00281720` entry では `+30=0x0` だったが、これは診断が object base を誤って `0x2FC5F8` として読んでいる可能性、または `sub_00281A50(0x15)` の store 経路が分岐でスキップされた可能性のどちらか未確定。

### run45b集計結果（2026-11-27）

- run45b は tick 36600 到達後に停止した。集計: `scratch\r004_gen_diag3_run45b_summary.txt`。
- R010 heap は成功: `target_candidates=1`, `dl_returns=1`, `mgr_create=1`, `alloc_fails=0`, `heap_guards=0`。
- generated entry 診断: `sub_00281A50` 2件、`sub_00281720` 1件。`sub_00281A50` の 2件目は `ra=0x12327c`, `a0=0x15` で、main init の index 21 呼び出しと一致。
- state 診断は全件で `obj=0x2FC5F8`, `+0=0x892C`, `+2=0x30`, `+30=0x0`。`gen-handler` は 0件。
- 最終 tick は `pc=0x2a46b0 ra=0x28182c`。これは `sub_00281720` の `jalr` 先 `0x2a46b0` 側で状態機械が継続していることを示すが、entry 側 state 診断では handler pointer が見えない。
- 次の診断として `sub_00281720` の dynamic call 直前 `0x28181c` / `0x281820` と、`sub_00281A50` の handler store `0x281b98` へ絞ったログを追加した。追加ログ tag: `[r004:call-site]`, `[r004:call-handler]`, `[r004:handler-store]`。
- 実験差分: `scratch\r004_gen_diag4_vendor.diff`, `scratch\r004_gen_diag4_generated.diff`。build: `r004_gen_diag4_build`。
- `sub_00281720` の dynamic call 直前では `$v0 = gp-0x7A78` の値を state object base として使い、`$a0 = state object + 0x10` を handler へ渡す。handler 先頭 `0x2a46b0` は `$a0` を object として `+0x8` state を読み、`state < 6` なら jump table `0x2F9CF0 + state*4` へ分岐する。したがって handler に渡る object は state object そのものではなく `state object + 0x10` 候補。

### run46 call-site 診断結果（2026-11-27）

- run46 は tick 70920 到達後に停止した。集計: `scratch\r004_gen_diag4_run46_summary.txt`。
- R010 heap は成功: `target_candidates=1`, `dl_returns=1`, `mgr_create=1`, `alloc_fails=0`, `heap_guards=0`。
- `gp-0x7A78` の値は `0x30892C` であることが runtime で確認できた。run45b で `obj=0x2FC5F8` に見えたのは、診断 exe が古い / 参照誤りだったためで、state object base は `0x30892C` 候補で確定。
- `sub_00281A50` の handler store 経路を実測:
  - `pc=0x281b98`, `obj=0x30892C`, `tableEntry=0x2E4B50`, `obj+30=0x2E4B50`
  - `pc=0x281b98`, `obj=0x30892C`, `tableEntry=0x2E4C4C`, `obj+30=0x2E4C4C`
- `sub_00281720` の dynamic call 直前を実測:
  - `pc=0x28181C`, `gp=0x304070`, `gpObj=0x30892C`, `obj=0x30892C`, `obj+30=0x2E4C4C`
  - `pc=0x281820`, `tableEntry=0x2E4C4C`, `handler=0x2A46B0`
- これにより `sub_00281720 -> [object+0x30] table entry -> table entry +0 handler -> jalr 0x2A46B0` の object dispatch 経路が runtime で確認できた。
- ただし `sub_00281720` generated entry 診断は 1 件、call-site 診断も 1 件。tick 末尾では `pc=0x2A46B0 ra=0x28182C` が継続しており、初回 dynamic entry 後は `sub_002A45D0` 内 object dispatch block 側で状態機械が継続している可能性が高い。
- 次の診断として `sub_002A45D0` の dynamic entry 直後 `0x2a46c4` で handler へ渡された object の `+0x8` state、`+0xC` index、`+0x14` value をログする `[r004:dispatch-block]` を追加した。build: `r004_gen_diag5_build`、generated diff: `scratch\r004_gen_diag5_generated.diff`。
- run47 は tick 16920 で停止した。集計: `scratch\r004_gen_diag5_run47_summary.txt`。`[r004:dispatch-block]` は 0 件。`sub_002A45D0` の generated switch に `0x2a46b0` case がないため、dynamic entry は generated function 内を通過していない可能性が高い。
- run47 では run46 後に scratch を baseline へ revert していたため caseB heap が適用されておらず、`alloc_fails=12` を観測した。次 run では caseB を再適用する。
- 次の診断として `PS2Runtime::dispatchGuestBranch` で `targetPc == 0x2a46b0` を捕捉する `[r004:dispatch-entry]` を追加した。差分: `scratch\r004_gen_diag6_vendor.diff`, `scratch\r004_gen_diag6_generated.diff`。build: `r004_gen_diag6_build`。
- `bg-build-notify` による build 完了通知は正しかった。`r004_gen_diag6_build` の `exit:0` 通知後、exe 更新日時 `2026-11-27 17:06:24` とサイズ `56,301,568` を確認して run48 を起動した。ビルド完了確認の `schedule_wakeup` 方式は廃止する。
- run48 は tick 8760 到達後に停止した。集計: `scratch\r004_gen_diag6_run48_summary.txt`。R010 heap 成功: `target_candidates=1`, `dl_returns=1`, `mgr_create=1`, `alloc_fails=0`, `heap_guards=0`。
- `[r004:dispatch-entry]` を 1 件観測:
  - `target=0x2a46b0`, `source=0x281824`, `fallthrough=0x28182c`, `kind=IndirectCall`
  - `ra=0x28182c`, `a0=0x30893C`, `+8=0x0`, `+C=0x0`, `+14=0xFFFFFFFF`
- これにより `sub_00281720` の `jalr` から `sub_002A45D0` 内 `0x2a46b0` block への dynamic entry が runtime で確認できた。渡される object は state object `0x30892C + 0x10 = 0x30893C` であり、初期 state は `+8=0x0`。

### sub_002A45D0 object dispatch block 静的状態遷移（2026-11-27）

- `0x2a46b0` block は `$s1 = $a0` を保存し、`$v0 = object+0x8` state を読む。`state < 6` なら jump table `0x2F9CF0 + state*4` へ分岐し、`state >= 6` では `v0=0` で return する。
- jump table targets:
  - state 0: `0x2a46f0`
  - state 1: `0x2a4760`
  - state 2: `0x2a478c`
  - state 3: `0x2a47d4`
  - state 4: `0x2a4850`
  - state 5: `0x2a4864`
- 静的に確認できた状態遷移:
  - state 0: 複数の初期化 / 参照系 call 群を実行し、`object+0x8 = 1` として return。
  - state 1: `func_195180`, `func_195160`, `func_27EDC0`, `func_281A40(0)` を実行し、`object+0x8 = 3` として return。`func_281A40` は state object `+0x4` へ引数を保存する。
  - state 2: `object+0xC` を index として table `0x2E7190 + index*12` を読み、entry `+0x8` を `func_1444D0(0x50434947, entry+0x8, 0, 0, t0=5)` へ渡す。返り値を `object+0x14` に保存し、`object+0x8 = 4` として return。
  - state 3: `func_146C70(object+0x14)` が 0 なら return 0。非 0 なら `object+0x14` が `-1` かを確認し、そうでなければ `func_146CE0(object+0x14)` を呼んで `object+0x14 = -1` にする。その後 `object+0xC` を 1 増やし、table `0x2E7190 + (object+0xC+1)*12` の `+0x8` が `0xFFFF` であれば `object+0x8 = 2` かつ `object+0xC = 0`、そうでなければ `object+0x8 = 3` として return。
  - state 4: `func_2A3870` を実行し、`object+0x8 = 5` として return。`func_2A3870` は `gp-0x788C` byte が `0xFF` でない場合に `func_11A700(sp+0x10, 0, 0xC)` を呼ぶ。`func_11A700` は generated code 上で `ps2_stubs::memset` であり、stack 上の 12 byte を 0 で埋める。その後その stack 上の 3 word（0）を absolute address `0x398E70`, `0x398E74`, `0x398E78` へ書き、`func_29EBD0`, `func_29EA30`, `func_2A4020` を呼び、`gp-0x788C = 0xFF` で初期化済みフラグを立てる。以前 docs に書いた `gp-0x7190` / `gp-0x718C` / `gp-0x7188` は生成コードの `lui $a0, 0x3A` 基準の absolute address であり、gp 相対ではない。
  - state 5: `func_1CD000`, `func_120AE0(1)` を実行し、`object+0x8 = 0`, `object+0xC = 0`, return value `1`。
- table `0x2E7190` の初期値には `+4=0x50434947`, `+8=0x7670` の entry と、`+8=0xFFFF` sentinel が存在する。state 2/3 はこの table を index 単位で scan / consume する状態機械候補。
- `func_1444D0` は `func_146D90` を呼び、8 slot の object / task slot allocator から空き slot を確保する候補。`func_146D90` は slot flag byte を見つけて `+0x18C` 付近を set し、slot counter を増やす。`func_146C70` は slot flag を検査し、`func_146CE0` / `func_146D10` は slot flag と counter を clear する。したがって state 3 の `object+0x14` は table entry ではなく allocator slot index として扱う方が整合する。
- task queue global `gp-0x7CC4` / `gp-0x7CC0` への write は generated code 上で `sub_00123A30` 内のみ。`sub_00123A30` は dequeue 側であり、enqueue 元は未特定。初期化 write と enqueue を混同しないため、次は task node の `+0x10` / `+0x0C` を設定する供給元を追う。
- run49 は tick 22800 到達後に停止した。集計: `scratch\r004_gen_diag7_run49_summary.txt`。R010 heap 成功。`[r004:dispatch-entry]` は 1 件だけで、`pc=0x2a46b0` が tick 末尾まで継続した。dynamic entry 後の状態遷移は `dispatchGuestBranch` を経由していない可能性が高い。
- 次の診断として、tick log 内で `pc=0x2a46b0` のときに `gp-0x7A78` の object pointer と `object+0x10` の `+8/+C/+14` をログする `[r004:dispatch-tick]` を追加した。build: `r004_gen_diag8_build`、vendor diff: `scratch\r004_gen_diag8_vendor.diff`。
- run50 は tick 165480 まで進んだが、`[r004:dispatch-tick]` の 64 サンプルすべてで `gpObj=0x30892C`, `obj=0x30893C`, `+8=0x0`, `+C=0x0`, `+14=0xFFFFFFFF` が不変だった。R010 heap 成功。これは object dispatch block が state 0 へ入ったまま状態を進めていない、または dynamic entry が generated function 内で実行されず scheduler が `pc=0x2a46b0` で停止している可能性を示す。
- 検証実験として、generated code の `sub_002A45D0` switch に `case 0x2a46b0u: goto label_2a46b0;` を追加し、`0x2a46b0` block 先頭に `label_2a46b0:` を定義した。これにより `dispatchGuestBranch` の dynamic entry が generated function 内へ直接进入できるか確認する。build: `r004_gen_diag9_build`、generated diff: `scratch\r004_gen_diag9_generated.diff`。
- run51 は tick 28080 まで進み、`[r004:dispatch-tick]` 64 件すべてで `gpObj=0x30892C`, `obj=0x30893C`, `+8=0x0`, `+C=0x0`, `+14=0xFFFFFFFF` が不変だった。集計: `scratch\r004_gen_diag9_run51_summary.txt`。R010 heap 成功。
- run51 の静的/実行ログ照合で、`case 0x2a46b0u` / `label_2a46b0` 追加だけでは dynamic entry が generated function 内へ入らないことを確認した。原因は function table 登録不足。`register_functions.cpp` には `0x2a4684` と `0x2a46f0` の登録があるが `0x2a46b0` の登録がない。`PS2Runtime::hasFunction(0x2a46b0)` は false になる。
- `dispatchGuestBranch` は call target に対して `hasFunction(targetPc)` が false だと missing function 扱いにし、既定 policy `ContinueToTarget` では `ctx->pc = targetPc` として `false` を返す。caller 側 generated code は `if (!runtime->dispatchGuestBranch(...)) return;` で抜けるため、`0x2a46b0` の generated switch へは到達しない。
- `EeScheduler::run()` は実行前に `m_runtime.hasFunction(context.pc)` を検査する。`pc=0x2a46b0` で function table 不在のため `[EeScheduler:missing-target]` を出し、main thread を dormant にする。run51 log の `line 1589` dispatch-entry 直後に `line 1590` `[EeScheduler:missing-target] thread=1 entry=0x100008 branch_pc=0x197474 ra=0x28182c` が出ている。以後の `[run:tick] pc=0x2a46b0` は dormant main thread の stale debug context であり、`0x2a46b0` が実行され続けている証拠ではない。
- 次の実験予定: generated `register_functions.cpp` の dense table に `0x2a46b0` を `sub_002A45D0_0x2a45d0` として登録する。slot は `0x2a4684` が `430495`、`0x2a46f0` が `430522` であり、`0x2a46b0` は `430506` 相当で未使用。これと `case 0x2a46b0u` / `label_2a46b0` を同時に適用し、`dispatchGuestBranch` が target function を直接呼び出せるか確認する。必要なら `label_2a46f0`, `label_2a4758`, `label_2a4880` に state 遷移診断を追加する。
- run51 実験後、scratch を baseline へ復元した。generated file は `scratch\r010_baseline_runner_generated\ps2_recompiled_functions.cpp` から復元し、caseB constants と `[r004:dispatch-entry]` / `[r004:dispatch-tick]` 診断を削除し、baseline executable を `scratch\r010_baseline_ps2EntryRunner.exe` から `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` へ戻した。vendor diff 記録: `scratch\r004_gen_diag9_vendor.diff`。
- run52 準備中の静的確認: `sub_002A45D0` の state0/state1/state2/state3/state4/state5 直接 callee 候補は `register_functions.cpp` に登録済み。確認した address は `0x264b80`, `0x1cb7a0`, `0x264c60`, `0x195190`, `0x264ec0`, `0x1201c0`, `0x1b4d70`, `0x26da60`, `0x26da80`, `0x265ce0`, `0x25c660`, `0x25c570`, `0x27edc0`, `0x195180`, `0x195160`, `0x281a40`, `0x1444d0`, `0x146c70`, `0x146ce0`, `0x146d10`, `0x146d90`, `0x2a3870`, `0x1cd000`, `0x120ae0`。したがって run52 で `0x2a46b0` 登録後は、state 遷移の直接 call が missing target で止まる可能性は低い。
- run52 実験差分: vendor diff `scratch\r004_gen_diag10_vendor.diff`、generated diff `scratch\r004_gen_diag10_generated.diff`。runner 監視宣言: `scratch\r004_gen_diag10_run52.watch.json`。
- runner 実更新間隔: `ps2_runtime.cpp` の UI loop は `(tick % 120) == 0` で `[run:tick]` を出力する。`[r004:dispatch-tick]` も同じ block 内にあるため、dispatch 対象 pc の間は 120 tick 間隔で最大 64 件まで記録される。run51 の dispatch-tick は tick 240 から 7800 まで 120 刻みで 64 件だった。
- run52 中間 probe（tick 18600 時点）: `dispatch_entries=4`, `scheduler_missing_targets=1`, `dispatch_tick_counts=0`。dynamic entry は `0x2a46b0` で state `0 -> 1 -> 3 -> 4` へ遷移した。run51 のような `pc=0x2a46b0` 停滞は解消した。ただし `sub_00144710` 内の `0x144764` JALR 候補で missing target が発生し、scheduler log は `branch_pc=0x14473c`, `ra=0x14476c` を示す。次はこの JALR の jump target 特定。
- run52 最終集計: `scratch\r004_gen_diag10_run52_summary.txt`。`max_tick=32520`, `dispatch_entries=4`, `scheduler_missing_targets=1`, `dispatch_tick_counts=0`, R010 heap 成功。`0x2a46b0` の function table 登録により object dispatch は state `0 -> 1 -> 3 -> 4` まで進んだ。
- run52 の missing target は `sub_00144710` の `0x144764` JALR で、jump table base `0x2C8DB0` の index 1 値 `0x145750` を呼ぼうとして失敗した。`0x145750` は generated `sub_001456A0_0x1456a0` の address range 内にあるが、`register_functions.cpp` に登録されておらず、generated switch にも `case 0x145750u` / `label_145750` がない。run51 の `0x2a46b0` と同じ mid-function dynamic entry 問題。
- 次の実験予定: `register_functions.cpp` に `g_ps2RecompiledFunctionTable[71122] = sub_001456A0_0x1456a0; // 0x145750` を追加し、generated `sub_001456A0_0x1456a0` に `case 0x145750u: goto label_145750;` と `label_145750:` を追加する。`0x2C8DB0` table の他の target (`0x145550`, `0x1451B0`, `0x1450B0`, `0x144F50`, `0x144E40`, `0x144D30`, `0x144C20`, `0x144B10`, `0x144A00`, `0x144930`, `0x144840`) も未登録候補なので、必要に応じて同じ方式で登録する。
- run52 実験後、scratch を baseline へ復元した。generated file を baseline へ戻し、`0x2a46b0` 登録と case/label、caseB constants、`[r004:dispatch-entry]` / `[r004:dispatch-tick]` 診断を削除し、baseline executable を復元した。run52 vendor diff: `scratch\r004_gen_diag10_vendor.diff`、generated diff: `scratch\r004_gen_diag10_generated.diff`。
- runner 実更新間隔の wall-clock 推定: run52 は `progress-target-reached` まで elapsed 9分0秒、progress `31680`。`[run:tick]` は 120 tick ごとなので、約 `31680 / 9 = 3520 tick/分`、1 tick log あたり約 `120 / 3520 = 0.034分 = 2.0秒`。
- `0x2C8DB0` handler table target の generated function 内包関係を `docs\ai\tmp\r004_map_144710_targets.py` で抽出した。未登録 mid-function target と slot:
  - `0x145750` -> `sub_001456A0_0x1456a0`, slot `71122` (run53 で追加済み)
  - `0x145550` -> `sub_001454E0_0x1454e0`, slot `70994`
  - `0x1451B0` -> `sub_00145170_0x145170`, slot `70762`
  - `0x1450B0` -> `sub_00145060_0x145060`, slot `70698`
  - `0x144F50` -> `sub_00144F00_0x144f00`, slot `70610`
  - `0x144E40` -> `sub_00144DF0_0x144df0`, slot `70542`
  - `0x144D30` -> `sub_00144CE0_0x144ce0`, slot `70474`
  - `0x144C20` -> `sub_00144BD0_0x144bd0`, slot `70406`
  - `0x144B10` -> `sub_00144AC0_0x144ac0`, slot `70338`
  - `0x144A00` -> `sub_001449C0_0x1449c0`, slot `70270`
  - `0x144930` -> `sub_001448E0_0x1448e0`, slot `70218`
  - `0x144840` -> `sub_001447F0_0x1447f0`, slot `70158`
  - `0x145CB0` -> `sub_001459D0_0x1459d0`, slot `71466` (登録済み)
- 合間作業候補の素早い一覧化: `python tools\analysis\gap_work_probe.py` または `/gap-work` を使う。進行中 task、実行中 build/run、open known-issues、task file の未解決候補を一覧する。
- `0x2C8DB0` handler table の次実験準備 plan を生成: `python docs\ai\tmp\r004_prepare_handler_table_plan.py`。run53 時点の scratch 実験状態では `0x145CB0` と `0x145750` のみ ready、残りは `register_functions.cpp` 登録と generated `case` / `label` 追加が必要。
- run53 集計: `scratch\r004_gen_diag11_run53_summary.txt`。`max_tick=31080`, `dispatch_entries=1`, `scheduler_missing_targets=1`, `[r004:dispatch-tick]` 64 件すべてで `gpObj=0x30892c`, `obj=0x30893c`, `+8=0x0`, `+C=0x0`, `+14=0xffffffff` 不変。
- run53 失敗原因: run52 後に scratch を revert した際 `0x2a46b0` 登録も消えたが、run53 では `0x145750` だけを追加した。log line 1599 で `[r004:dispatch-entry] target=0x2a46b0` 直後に `[EeScheduler:missing-target] thread=1 entry=0x100008 branch_pc=0x197474 ra=0x28182c` が出ており、前提の `0x2a46b0` が未登録だった。
- run54 準備: scratch に `0x2a46b0` 登録 `g_ps2RecompiledFunctionTable[430506] = sub_002A45D0_0x2a45d0; // 0x2a46b0`、generated `case 0x2a46b0u: goto label_2a46b0;`、`label_2a46b0:` を追加済み。`0x145750` 登録と case/label も維持済み。差分は `scratch\r004_gen_diag12_vendor.diff` と `scratch\r004_gen_diag12_generated.diff`。
- 次の handler table target 登録用 snippet を生成: `python docs\ai\tmp\r004_prepare_next_registration_snippets.py > scratch\r004_next_registration_snippets.txt`。残る `0x145550`, `0x1451B0`, `0x1450B0`, `0x144F50`, `0x144E40`, `0x144D30`, `0x144C20`, `0x144B10`, `0x144A00`, `0x144930`, `0x144840` について、register line、generated case、label、挿入前後 case を出力した。
- run54 監視宣言 `scratch\r004_gen_diag12_run54.watch.json` に state1/state3/state4 dispatch-entry pattern を追加し、`validate_kilo_jsonc` で JSON parse OK を確認。
- run54 監視宣言に `return-target-zero` pattern を追加し、`validate_kilo_jsonc` で JSON parse OK を再確認。
- 集計 script `docs\ai\tmp\r004_gen_diag8_summary.py` に `dispatch_entry_states` を追加し、run53 再集計で `target=0x2a46b0 +8=0x0 count=1` を確認。
- `sub_00144710` disasm を `scratch\r004_sub_144710_disasm.txt` に保存。`0x144718` で `object+0x14` record を読み、`record+0x4` を `object+0x1C`、`record+0x8` を `object+0x20` へ写し、`record+0` が `0xD` なら `func_1447F0`、それ以外なら `0x2C8DB0 + (record+0)*4` から handler を load して `0x144764` で `jalr` する。
- `func_1447F0` disasm を `scratch\r004_func_1447F0_disasm.txt` に保存。`0x1447F0` 入口は `func_281710` 経由で object を取得し、`func_146C30` を呼ぶ短い block と、`0x144840` から始まる別 block が同一 generated range 内にある。`0x144840` は `0x2C8DB0` table target でもあり、mid-function dynamic entry 候補。
- `func_146C30` disasm を `scratch\r004_func_146C30_disasm.txt` に保存。`a0*7` から slot index を求め、`0x30B951 + index*4` の byte flag を読み、0 なら `1` を書く。slot flag set 候補。
- slot allocator disasm を `scratch\r004_slot_allocator_disasm.txt` に保存。`func_146C70` は index 0..7 を検査し、`0x30B951 + index*28` の flag を読む候補。`func_146CE0` / `func_146D10` は `0x30B94C + index*28`, `0x30B94D + index*28`, `0x30B94E + index*28`, `0x30B964 + index*28` を clear し、global counter `0x30BA2C` を decrement する候補。`func_146D90` は 8 slot を scan して空き flag を set し、global counter `0x30BA2C` を increment する候補。
- slot data disasm を `scratch\r004_slot_data_disasm.txt` に保存。`func_146BA0` は slot flag が 0 のとき `0x30B7C0 + index*28` 基準で `+0x194`, `+0x198`, `+0x19C`, `+0x19A`, `+0x1A0` に引数を書き、slot data を設定する候補。`func_146BF0` は `0x30B94E + index*28` を set する候補。`func_146A30` は global `0x30B7C0` を読み、0 かどうかを見る候補。
- `func_1473D0` disasm を `scratch\r004_func_1473D0_disasm.txt` に保存。`func_1444D0` から呼ばれ、global `0x30BA5C` 関連の queue/table 経由で entry を確保し、entry `+0` に `$s1`, `+8` に `$s0`, `+A` に counter, `+C` / `+D` に helper 結果, `+E` に 0 を書く。task queue enqueue 候補。
- queue helper disasm を `scratch\r004_queue_helpers_disasm.txt` に保存。`func_123B80` は queue struct の `+8` count, `+C` head, `+10` data base を使い、`data[head] = value` して count を increment する enqueue 候補。`func_123C10` は queue 状態を見て enqueue 可否を返す候補。`func_147D20` は `func_11EB30` で 0x40 byte entry を確保し、`+0=0xFFFF`, `+C=-1`, `+D=0` を初期化する entry allocator 候補。
- `func_11EB30` disasm を `scratch\r004_func_11EB30_disasm.txt` に保存。size が小さい場合 `$a1=0` で `func_11A700` を呼ぶ memset wrapper 候補。`func_147D20` の entry 確保が本当に heap allocation なのか、memset wrapper 経由の静的 buffer 初期化なのかは未確定。
- queue internals disasm を `scratch\r004_queue_internals_disasm.txt` に保存。queue struct は `+0` capacity, `+10` data base, `+14` tail を持つ候補。`func_123D00` は `value % capacity` で index を求め、`func_123CD0` は tail を capacity で wrap して increment する。`func_123C40` は queue 内を検索して enqueue 可否を判定する候補。
- entry helper disasm を `scratch\r004_entry_helpers_disasm.txt` に保存。`func_147660` は global `0x30BA5C` の queue から key を検索し、entry base `0x30BA48 + index*64` を返す候補。`func_147970` は global `0x30BA4C` を返す helper 候補。`func_147B50` は global `0x30BA58` の entry list から entry `+C` data base を辿り、空き slot に value を書き、entry `+A` counter を increment する候補。
- `func_1445A0` disasm を `scratch\r004_func_1445A0_disasm.txt` に保存。`func_1444D0` の fallback 候補。entry lookup 後に `0x2C92B0 + type*4` table を参照し、`func_146920` 経由で handler `0x144710` を使う分岐がある。`type-0xD` を `0x2C92E4`, `0x2C92F4`, `0x2C9304` へ書く分岐もあり、record type と handler table の関係を調べる手がかり。
- fallback helper disasm を `scratch\r004_fallback_helpers_disasm.txt` に保存。`func_146920` は object/request 風の buffer に `+0`, `+4`, `+10`, `+A`, `+C`, `+14` などを書き、`func_146880` 経由で handler `0x146A50` を使う候補。`func_2815C0` は `0x2E4AFC + a0*4` から target を load して `jalr` する dynamic dispatch 候補で、`a1` に stack buffer への pointer を渡す。
- request helper disasm を `scratch\r004_request_helpers_disasm.txt` に保存。`func_146880` は request object に `+8=9`, `+A=0`, `+18`, `+24`, `+28`, `+2C` を書き、global `0x30B7C0` が 1 のとき `func_146AC0` / `func_146A90` を呼ぶ候補。`func_146A50` は `gp-0x7C60` を load して `jalr` する dynamic entry 候補。
- request queue helper disasm を `scratch\r004_request_queue_helpers_disasm.txt` に保存。`func_146A90` は request pointer を global `0x30B7C8` に保存し、request `+8` に bit 4 を立てて `func_1CB050` へ tail call する候補。`func_146AC0` は `func_1CB040` と global `0x30B7C8` を見て submit 可否を返す候補。`func_146B10` は request slot を scan して空き slot index を返し、global `0x30B7C0` を increment する候補。
- DMA submit helper disasm を `scratch\r004_dma_submit_helpers_disasm.txt` に保存。`func_1CB040` は `gp-0x7E80` を `$a0` にして `func_1CAC70` へ tail call する wrapper 候補。`func_1CB050` は size/alignment を調整し、`gp-0x7E80` を使って `func_1CAC90` / `func_1CAC10` を呼ぶ submit 候補。
- DMA core helper disasm を `scratch\r004_dma_core_helpers_disasm.txt` に保存。`func_1CAC10` は `func_149770` へ tail call する wrapper 候補。`func_1CAC90` は `gp-0x7BC0` の table から entry を選び、`func_149B40` を呼ぶ submit 候補。`func_1CAC70` はこの ELF 名では単独 dump できなかった。
- DMA lower helper disasm を `scratch\r004_dma_lower_helpers_disasm.txt` に保存。`func_149770` は `gp-0x7C10` / `gp-0x7C14` の DMA context を進め、`func_29ADE0`, `func_29AB80`, `func_29B0C0`, `func_29B090` を呼ぶ DMA pump 候補。`gp-0x7C14` の `+0x220` flags, `+0xD` channel/state byte, `+0x10` / `+0x14` / `+0x1C` transfer fields を参照する。
- `func_149B40` は `func_14A030`, `func_149F30`, `func_149C60` / `func_149CC0` を組み合わせて submit 成否を or する DMA submit helper 候補。DMA 解析は `gp-0x7BC0`, `gp-0x7C10`, `gp-0x7C14`, `gp-0x7C20` 周辺を優先して追うべき。
- DMA submit internals disasm を `scratch\r004_dma_submit_internals_disasm.txt` に保存。`func_149C60` / `func_149CC0` は `gp-0x7C20` の DMA channel table から entry を選び、flags bit 2 を検査し、`func_29B0C0`, `func_29ADE0`, `func_29ACB0` などを呼ぶ submit 候補。DMA channel entry は `gp-0x7C20 + index*156` 風の layout で、`+0x220` flags, `+0xD` state, `+0x10` / `+0x14` / `+0x1C` transfer fields を持つ候補。
- `func_149F30` は DMA channel entry の state byte を increment し、`-0x210`, `-0x20C`, `-0x204` へ args を書く submit 候補。`func_14A030` は `func_149A40` を呼んで flags を clear し、state byte と transfer fields を 0 に戻す reset/cancel 候補。
- DMA lower primitives disasm を `scratch\r004_dma_lower_primitives_disasm.txt` に保存。`func_149A40` は DMA channel flags bit 2/4 を見て `func_29B0A0`, `func_29B090`, `func_29B0C0`, `func_149460` を呼ぶ status/reset helper 候補。`func_29ACB0` は size を 0x800 単位に丸め、`func_10FF60`, `func_1037D8`, `func_110180`, `func_10F748`, `func_110430` を呼ぶ DMA transfer primitive 候補。
- run54 集計: `scratch\r004_gen_diag12_run54_summary.txt`。`max_tick=36120`, `dispatch_entries=6`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets: `0x2a46b0` 5 件, `0x145750` 1 件。state 遷移は `0x2a46b0` 側で `+8=0x0`, `0x1`, `0x3`, `0x4`, `0x4` を確認。`0x145750` entry は `a0=0x30b7cc`, `+8=0xf`, `+14=0x2c9050`。
- run54 の次の missing target は `0x145550` 候補。log line 1793 の `[EeScheduler:missing-target]` は `branch_pc=0x1447b4`, `ra=0x1447e4` を示し、last tick pc は `0x145550`。`sub_00144780` は `0x1447dc` で `0x2C8DB0 + (record+0x10)*4` table から handler を load して `jalr` するため、`0x145550` 未登録が原因候補。
- run55 準備: scratch に `0x145550` 登録 `g_ps2RecompiledFunctionTable[70994] = sub_001454E0_0x1454e0; // 0x145550`、generated `case 0x145550u: goto label_145550;`、`label_145550:` を追加済み。`0x2a46b0` と `0x145750` 登録も維持。差分は `scratch\r004_gen_diag13_vendor.diff` と `scratch\r004_gen_diag13_generated.diff`。監視宣言は `scratch\r004_gen_diag13_run55.watch.json`。
- `sub_001454E0` disasm を `scratch\r004_sub_1454E0_disasm.txt` に保存。`0x145550` block は request object の `+6`, `+C`, `+20`, `+1C`, `+A` を読み、`func_147660`, `func_145E60`, `func_145E90`, `func_1CB270`, `func_1CAC20`, `func_1B2550`, `func_144780`, `func_147D00`, `func_1467B0`, `func_145E10`, `func_1B2430` を呼ぶ request handler 候補。`0x145550` 登録後は DMA/request 経路へ進む可能性が高い。
- run55 集計: `scratch\r004_gen_diag13_run55_summary.txt`。`max_tick=33240`, `dispatch_entries=7`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は `0x2a46b0` 6 件, `0x145750` 1 件。`0x145550` 登録後は last tick pc が `0x144f50` へ進み、missing target は `branch_pc=0x1447b4`, `ra=0x1447e4`。次の missing target は `0x144f50` 候補。
- run56 準備: scratch に `0x144f50` 登録 `g_ps2RecompiledFunctionTable[70610] = sub_00144F00_0x144f00; // 0x144f50`、generated `case 0x144f50u: goto label_144f50;`、`label_144f50:` を追加済み。`0x2a46b0`, `0x145750`, `0x145550` 登録も維持。diagnostic 対象に `0x145550` と `0x144f50` を追加。差分は `scratch\r004_gen_diag14_vendor.diff` と `scratch\r004_gen_diag14_generated.diff`。監視宣言は `scratch\r004_gen_diag14_run56.watch.json`。
- `sub_00144F00` disasm を `scratch\r004_sub_144F00_disasm.txt` に保存。`0x144f50` block は request object の `+6`, `+C`, `+20`, `+1C`, `+4C` を読み、`func_147660`, `func_145E60`, `func_145E90`, `func_1CB270`, `func_1CAC20`, `func_1B2550`, `func_144780`, `func_147D00`, `func_1467B0`, `func_145E10` を呼ぶ request handler 候補。`0x145550` block とほぼ同じ request/DMA 経路で、handler `0x145060` を使う点が異なる。
- `func_1254D0` disasm を `scratch\r004_func_1254D0_disasm.txt` に保存。object `+A` flag bit `0x8000` を検査し、`+E` count だけ `+10` list を walk して link を更新し、flag bit `0x8000` を set する list flush helper 候補。
- `func_145060` disasm を `scratch\r004_func_145060_disasm.txt` に保存。`0x1450b0` block は request object の `+6`, `+C`, `+20`, `+1C`, `+4C` を読み、`func_147660`, `func_1B2550`, `func_144780`, `func_147D00`, `func_1467B0`, `func_145E10` を呼ぶ request handler 候補。`0x144f50` block より短く、`func_145E60` / `func_145E90` / `func_1CB270` / `func_1CAC20` を呼ばない。
- `func_1253C0` disasm を `scratch\r004_func_1253C0_disasm.txt` に保存。object `+8 == 1` かつ `+A` flag bit `0x8000` が 0 のとき、`+C` count だけ `+10` list を stride 0x14 で walk して link を更新し、flag bit `0x8000` を set する list flush helper 候補。
- `sub_00145170` disasm を `scratch\r004_sub_145170_disasm.txt` に保存。`0x1451b0` block は request object の `+6`, `+C`, `+A`, `+10`, `+14`, `+20` を読み、`func_147660`, `func_25EDD0`, `func_147D00`, `func_11EB20`, `func_25F230`, `func_120190`, `func_1201A0`, `func_145FC0`, `func_263270` を呼ぶ complex request handler 候補。次 target `0x1451b0` の中身として重要。
- run56 集計: `scratch\r004_gen_diag14_run56_summary.txt`。`max_tick=56520`, `dispatch_entries=10`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は `0x2a46b0` 7 件, `0x145750` 1 件, `0x145550` 1 件, `0x144f50` 1 件。`0x144f50` entry は `a0=0x30b82c`, `+8=0xf`, `+14=0x2c9070`。missing target は log line 1877 で `branch_pc=0x1447b4`, `ra=0x1447e4`。`0x1447b4` は `sub_00144780` として登録済みなので、missing target の実体は scheduler が検査した `context.pc` 側であり、watch 到達 pc `0x1451b0` が次候補。次 run では `[EeScheduler:missing-target]` に `pc=0x...` を追記して確認する。
- run57 準備: scratch に `0x1451b0` 登録 `g_ps2RecompiledFunctionTable[70762] = sub_00145170_0x145170; // 0x1451b0`、generated `case 0x1451b0u: goto label_1451b0;`、`label_1451b0:` を追加。diagnostic 対象に `0x1451b0` を追加し、`EeScheduler.cpp` の missing-target log に `pc=0x...` を追記。差分は `scratch\r004_gen_diag15_vendor.diff` と `scratch\r004_gen_diag15_generated.diff`。監視宣言は `scratch\r004_gen_diag15_run57.watch.json`。ビルドは `r004_gen_diag15_build` pid `11424` で起動し、log `scratch\r004_gen_diag15_build.log`, status `scratch\r004_gen_diag15_build.status`。ビルド前 exe は size `56307712`, LastWriteTime `2026/11/27 21:44:24`。
- `0x1451b0` block の直接 callee `0x147660`, `0x25EDD0`, `0x147D00`, `0x11EB20`, `0x25F230`, `0x120190`, `0x1201A0`, `0x145FC0`, `0x263270`, `0x25EF60`, `0x25EE70` は `register_functions.cpp` に登録済み。run57 で `0x1451b0` 実行後の missing target は deeper indirect/table 側になる可能性が高い。
- request block `0x314AE4` の静的観測: `func_263270` は busy bit `0x8000` を検査し、未 busy なら status に `t1 | 0x8000` を書き、`+4`, `+8`, `+C`, `+1C`, `+18`, `+28`, `+2C`, `+14` に args を保存する submit helper 候補。`func_263250` は `0x314AE4` を 0、`+14` を `-1`、`+18` を 0 にする clear helper 候補。`sub_00262E70` は `0x314AE4` status busy bit と `+18` を読む pump/consumer 候補。
- `docs\ai\tmp\r004_extract_function_targets.py` で `sub_00145170` と `sub_00262E70` の `dispatchGuestBranch` 直接 target を抽出。結果は `scratch\r004_sub_145170_targets.txt`, `scratch\r004_sub_262E70_targets.txt`。両関数の直接 target はすべて `register_functions.cpp` に登録済み。run57 の次の missing target は indirect table 側または deeper helper 側になる可能性が高い。
- `sub_001447F0` の直接 target も抽出。結果は `scratch\r004_sub_1447F0_targets.txt`。`0x281710`, `0x146C30`, `0x147660`, `0x1B2550`, `0x144780`, `0x1201A0`, `0x1467B0`, `0x145E10` はすべて登録済み。`sub_00144780` の `record+0x10 == 0xD` 特殊分岐で呼ばれる `0x1447F0` 入口は、`0x144840` request handler block を含む。
- 登録済み request handler `sub_00144F00`, `sub_001454E0`, `sub_00145060` の直接 target も抽出。結果は `scratch\r004_sub_144F00_targets.txt`, `scratch\r004_sub_1454E0_targets.txt`, `scratch\r004_sub_145060_targets.txt`。`0x1254D0`, `0x1253C0`, `0x1475D0`, `0x25EFA0`, `0x1B2430` を含む直接 target はすべて登録済み。
- 残 handler 候補 `sub_00144CE0`, `sub_00144DF0`, `sub_00144BD0` の直接 target も抽出。結果は `scratch\r004_sub_144CE0_targets.txt`, `scratch\r004_sub_144DF0_targets.txt`, `scratch\r004_sub_144BD0_targets.txt`。`0x138AC0`, `0x280CE0`, `0x147E10` を含む直接 target はすべて登録済み。
- 残 handler 候補 `sub_00144AC0`, `sub_001449C0`, `sub_001448E0` の直接 target も抽出。結果は `scratch\r004_sub_144AC0_targets.txt`, `scratch\r004_sub_1449C0_targets.txt`, `scratch\r004_sub_1448E0_targets.txt`。`0x11F210`, `0x25FF60`, `0x27F8E0` を含む直接 target はすべて登録済み。
- `sub_001467B0` request submit helper の直接 target を抽出。結果は `scratch\r004_sub_1467B0_targets.txt`。`0x146B10`, `0x1B22A0`, `0x1B2290`, `0x146AC0`, `0x146A90` はすべて登録済み。生成コードでは request slot 確保後、`slot+8=9`, `slot+18`, `slot+24`, `slot+28`, `slot+2C` を書き、global `0x30B7C0` が 1 のとき `func_146AC0` / `func_146A90` を呼ぶ。
- run57 ビルド完了確認: `r004_gen_diag15_build` status `exit:0`, elapsed `19分31秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56310272`, LastWriteTime `2026/11/27 22:29:00`。run57 runner は未起動。
- run57 集計: `scratch\r004_gen_diag15_run57_summary.txt`。`max_tick=8520`, `dispatch_entries=14`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は `0x2a46b0` 10 件, `0x145750` 1 件, `0x145550` 1 件, `0x144f50` 1 件, `0x1451b0` 1 件。`0x1451b0` entry は `a0=0x30b85c`, `+8=0xf`, `+14=0x2c9080`。missing target は `pc=0x2a4670`, `branch_pc=0x28187c`, `ra=0x281884`。`0x2a4670` は `sub_002A45D0` 内の別 block で、`func_2A3930` を呼ぶ入口候補。次 run では `0x2a4670` を登録する。
- run58 準備: scratch に `0x2a4670` 登録 `g_ps2RecompiledFunctionTable[430490] = sub_002A45D0_0x2a45d0; // 0x2a4670`、generated `case 0x2a4670u: goto label_2a4670;`、`label_2a4670:` を追加。diagnostic 対象に `0x2a4670` を追加。差分は `scratch\r004_gen_diag16_vendor.diff` と `scratch\r004_gen_diag16_generated.diff`。監視宣言は `scratch\r004_gen_diag16_run58.watch.json`。`sub_002A3930` の直接 target 抽出結果は `scratch\r004_sub_2A3930_targets.txt` で、すべて登録済み。
- run57 の動的証拠: `[r010:pump-body]` が `produce=1 consume=1` まで進み、`[r010:mgr-create]` と `[r010:rec-init]` 4 件、`[r010:walk]` pool `0xac88e0` の 3 entry walk を確認。`[sceDmaSend]` ch=`0x1000a000` が複数回発生し、`[gs:prim]` は `type=4`, `tme=1`, `tex0.tbp0=9936/9972/10008/10044`, `psm=0x14`, `tw=7`, `th=7`, `fbp=160`, `scissor=(0,0)-(639,479)` の textured sprite 群を出す。これは単なる missing target 削減ではなく、request pump / DMA / GS textured draw 経路が実際に動いている証拠。タイトル画面相当の初期 draw 候補として run58 以降で追跡する。
- `sub_002A45D0` の直接 target を抽出。結果は `scratch\r004_sub_2A45D0_targets.txt`。46 unique target はすべて登録済み。`0x2a4670` 入口登録後は、この関数内の deeper indirect/table ではなく、call 先側の状態遷移を確認する必要がある。
- `sub_002A3930` 系の `sub_002A4260`, `sub_002A4250`, `sub_0027EFA0` も直接 target を抽出。結果は `scratch\r004_sub_2A4260_targets.txt`, `scratch\r004_sub_2A4250_targets.txt`, `scratch\r004_sub_27EFA0_targets.txt`。`sub_002A4260` の 38 unique target を含む直接 target はすべて登録済み。
- run57 の GS 側証拠: `[gs:gif]` が `idx=0 size=480 nloop=29`, `idx=1 size=256 nloop=4`, `idx=2..9 size=192 nloop=4`, `idx=10 size=35072 nloop=4` で発生。`[gs:texa]` も `ta0=0x80 ta1=0x80` を確認。tick 行の `gif` は 1 から 11 へ増加し、GS transfer が実際に進行している。`gsw=0 vif=0` のままなので、GS packet 送信はあるが GS writeback / VIF 完了はまだ観測されていない。
- `sub_002A4260` 系の `sub_002A96A0`, `sub_002A9560`, `sub_002A9720` も直接 target を抽出。結果は `scratch\r004_sub_2A96A0_targets.txt`, `scratch\r004_sub_2A9560_targets.txt`, `scratch\r004_sub_2A9720_targets.txt`。`0x2A8CB0`, `0x2A8C60`, `0x2A8BE0`, `0x2A8A90`, `0x2A8930`, `0x2A87E0`, `0x2A8380`, `0x2A7E60`, `0x2A71F0`, `0x2A71B0`, `0x2A7160`, `0x2A70F0`, `0x2A6140`, `0x2A61C0` を含む直接 target はすべて登録済み。
- run57 の asset/RPC 完了経路証拠: log line 2051 の trace に `0x29A6B0` 多数、`0x2988D0`, `0x29A570`, `0x29A3C8`, `0x29A4A0` が現れる。これは R006 で解析した完了 poll / RPC wrapper 候補が実際に実行されている証拠。GS textured draw と組み合わせて、タイトル画面素材読み込みが進行している可能性が高い。
- `sub_002988D0` の直接 target を抽出。結果は `scratch\r004_sub_2988D0_targets.txt`。`0x29A570`, `0x29A3C8`, `0x29A4A0`, `0x29A6B0`, `0x11A548` はすべて登録済み。`sub_0029A6B0` は dispatch target 0 件の byte copy helper 候補。
- `sub_0029A808` の生成コード観測: `func_299570` を呼び、返り値 `$a3` が負でなければ request table base `0x360A48 + $s0 * $a0` に対して `+C` に `$a3`、`+4` に `1` を書く。これは asset/RPC request table 更新 helper 候補。現行 scratch generated の `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` が pad stub である場合、この helper と completion poll の整合が崩れる可能性がある。
- `sub_0029A860` の生成コード観測: request table entry `+0x10` から buffer pointer を読み、`func_103058` で `buffer+0x80` size の alloc を試み、alloc 後 `buffer+0x7C` と `new+0x7C` を比較して小さい方を選ぶ。これは request buffer 確保 / 比較 helper 候補。
- `sub_00103058` の直接 target を抽出。結果は `scratch\r004_sub_103058_targets.txt`。`0x10C9A0`, `0x102FB0` は登録済み。生成コードでは Status bit 0x1 を見て `func_10C9A0` で interrupt disable し、`func_102FB0` を alloc 候補として呼び、復帰時に `func_10C9F0` へ抜ける malloc wrapper 候補。
- `docs\ai\tmp\r004_dump_gp_scene_globals.py` で scene state 関連 gp 変数の ELF 初期値を確認。結果は `scratch\r004_gp_scene_globals.txt`。`gp-0x7D78` は `0x2FC2F8` で初期値 `0x14`。`gp-0x78A0`, `gp-0x78A4`, `gp-0x789C`, `gp-0x78AC`, `gp-0x788C` は ELF file 側に初期値が無く BSS 候補。
- `0x29fea0` block の静的観測: `gp-0x78A0` の 16-bit counter が 0 より大きければ 1 減らして `gp-0x78A0` に戻し、`gp-0x7D78` の 32-bit timer が 0 以上なら 1 減らして `gp-0x7D78` に戻す。timer が負なら `gp-0x7D78` を `0x14` に戻し `$v0=3` を返す timeout/state helper 候補。run59 の missing target はこの入口。
- `docs\ai\tmp\r004_replace_cache_stub.py` で `sub_00102FB0` を `ps2recomp_out_skip` 版へ置換する dry-run を確認。置換後は backup `scratch\r004_generated_before_cache_stub.cpp` を作る。asset wrapper 置換とは別 diff として扱い、run60 以降の dynamic entry 結果を見てから適用候補にする。
- `sub_0029E850` の直接 target を抽出。結果は `scratch\r004_sub_29E850_targets.txt`。`0x29E9D0` は登録済み。生成コードでは `gp-0x78BC` が `0xFF` のとき `func_29E9D0` を呼び、返り値が 0 なら `gp-0x78BC` を `0xFF` に戻す state flag helper 候補。
- `sub_0029E9D0` の直接 target を抽出。結果は `scratch\r004_sub_29E9D0_targets.txt`。`0x29E940`, `0x29E990` は登録済み。生成コードでは `func_29E940` が non-zero のとき `func_29E990` を呼んで `0` を返し、そうでなければ `4` を返す state check helper 候補。
- `sub_0029E940` / `sub_0029E990` の直接 target を抽出。結果は `scratch\r004_sub_29E940_targets.txt`, `scratch\r004_sub_29E990_targets.txt`。`0x1105C0`, `0x11A700` は登録済み。`sub_001105C0` は現行 scratch generated で `ps2_stubs::sceMcInit` へ置換されており、stub は memory card root を作って `0` を返す。`func_29E940` はこの返り値 `0` を `1` に変換する memory card state check 候補。
- `sub_0029E990` は `func_11A700` を 2 回呼び、`0x39B400` size `0x3C0` と `0x39B3F0` size `0xC` を memset する初期化 helper 候補。`sub_0011A700` は現行 scratch generated で `ps2_stubs::memset` へ置換されている。
- `sub_002A0700` の直接 target を抽出。結果は `scratch\r004_sub_2A0700_targets.txt`。`0x29E8D0`, `0x2A1040`, `0x29EA60`, `0x29E7E0`, `0x29EA40`, `0x2A2C80`, `0x2A4250` はすべて登録済み。scene handler table の `0x2A0700` 入口は state check / scene state setter を呼ぶ。
- `sub_002A1040` の直接 target を抽出。結果は `scratch\r004_sub_2A1040_targets.txt`。`0x29E2F0`, `0x29EA10`, `0x29EA60`, `0x2A2C80` はすべて登録済み。scene handler table の `0x2A1040` 入口は table copy / state setter を呼ぶ。
- `sub_0029D7D0` pump 候補の直接 target を抽出。結果は `scratch\r004_sub_29D7D0_targets.txt`。`0x1027A0`, `0x105688`, `0x102780`, `0x102B00`, `0x11A548`, `0x106830` はすべて登録済み。run57/58/59 の `[r010:pump-body]` 経路と Ghidra pump 候補を突き合わせる際の静的基線になる。
- `sub_0029D7D0` 生成コード観測: entry `+0x24`, `+0x28`, `+0x2C`, `+0x74` を読み、`func_1027A0` / `func_105688` / `func_102780` / `func_102B00` を呼ぶ。`func_105688` は `$v0` が 0 の間 label_29d850 へ戻る poll loop に使われ、sema/DMA 完了待ち候補。
- run60 ビルド完了確認: `r004_gen_diag18_build` status `exit:0`, elapsed `21分1秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56313344`, LastWriteTime `2026/11/28 2:22:41`。run60 runner は `r004_gen_diag18_run60` pid `12292` で起動した。
- pump syscall 対応: R003 確定表で `func_102780 = SignalSema 0x42`, `func_1027A0 = WaitSema 0x44`, `func_102B00 = sceSifDmaStat 0x76`。`sub_00105688` は現行 scratch generated で `ps2_stubs::sceSifSetDma` へ置換されている。したがって `sub_0029D7D0` pump は WaitSema / SignalSema / SifSetDma / SifDmaStat を使う DMA/sema pump 候補として整合する。
- run60 集計: `scratch\r004_gen_diag18_run60_summary.txt`。`max_tick=6240`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は run59 と同じ。missing target は `pc=0x2a45f0`, `branch_pc=0x2818bc`, `ra=0x28190c`。`0x2a45f0` は `sub_002A45D0` 内の別 block で、`func_27EDC0`, `func_281A40`, `func_2A37F0`, `func_147000`, `func_25C630` を呼ぶ入口候補。次 run では `0x2a45f0` を登録する。
- run61 準備: scratch に `0x2a45f0` 登録 `g_ps2RecompiledFunctionTable[430458] = sub_002A45D0_0x2a45d0; // 0x2a45f0`、generated `case 0x2a45f0u: goto label_2a45f0;`、`label_2a45f0:` を追加。diagnostic 対象に `0x2a45f0` を追加。差分は `scratch\r004_gen_diag19_vendor.diff` と `scratch\r004_gen_diag19_generated.diff`。監視宣言は `scratch\r004_gen_diag19_run61.watch.json`。
- `0x2a45f0` block の静的観測: `func_27EDC0`, `func_281A40`, `func_2A37F0`, `func_147000`, `func_25C630`, `func_265CD0`, `func_265D00`, `func_264EF0`, `func_11ECD0`, `func_264C60`, `func_27F5E0`, `func_11FF00` を順に呼び、最後に `$v0=1` を返す initialization block 候補。`sub_002A45D0` の直接 target 抽出結果ではこれらの callee は登録済み。
- `0x2a45f0` block の callee 一部を抽出。結果は `scratch\r004_sub_265CD0_targets.txt`, `scratch\r004_sub_265D00_targets.txt`, `scratch\r004_sub_264EF0_targets.txt`。`sub_00265CD0` は `func_265630` へ tail jump、`sub_00265D00` は `func_1CE6D0`、`sub_00264EF0` は `func_11EE00` を呼ぶ。すべて登録済み。
- `sub_00265630` の直接 target を抽出。結果は `scratch\r004_sub_265630_targets.txt`。`0x264530`, `0x11F950`, `0x11EE00` は登録済み。生成コードでは global `0x315818`, `0x315828`, `0x314B20` を読み、`func_264530` などで manager/table を初期化する候補。
- `sub_00264530` の直接 target を抽出。結果は `scratch\r004_sub_264530_targets.txt`。`0x1CB970`, `0x264710` は登録済み。生成コードでは object pointer が `0x10` 未満なら早期 return、`0x80000001` 未満なら header word の bit 0x40 を見て `func_1CB970` へ type-specific 処理を分ける object header validator 候補。
- `sub_001CB970` の直接 target を抽出。結果は `scratch\r004_sub_1CB970_targets.txt`。`0x1CBA00`, `0x1CBF80`, `0x11C330` は登録済み。生成コードでは `$a0 < 0xBB8` の asset ID を `id*7*16` として `gp-0x79C4` table base から entry を選び、`func_1CBA00` / `func_1CBF80` / `func_11C330` を呼ぶ asset ID lookup helper 候補。
- `sub_001CBA00` の直接 target を抽出。結果は `scratch\r004_sub_1CBA00_targets.txt`。`0x290190`, `0x290230`, `0x1CBC10` は登録済み。生成コードでは object entry `+0x10` の status bit 0x1 / 0x2 を見て `func_290190`, `func_290230`, `func_1CBC10` へ分岐する asset entry state handler 候補。
- `sub_00290190` は dispatch target 0 件の no-op helper 候補。生成コードでは `$v0=0` として return するだけ。asset entry state handler の一方の分岐が現状 no-op である可能性を示す。
- `sub_00290230` は dispatch target 0 件の no-op helper 候補。生成コードでは return するだけ。asset entry state handler のもう一方の分岐も現状 no-op である可能性を示す。
- `sub_001CBC10` は dispatch target 0 件の object initializer 候補。生成コードでは object `+0`, `+4` に `-1`、`+8`, `+C`, `+18`, `+20`, `+24`, `+28`, `+2C`, `+30`, `+34`, `+38`, `+3C`, `+10` に 0 を書き、`+68` に 16-bit 0 を書く。asset entry state handler の初期化分岐として妥当。
- `sub_0011C330` は dispatch target 0 件の `ps2_stubs::sprintf` 置換。asset ID lookup helper がファイル名生成に sprintf を使う可能性を示す。
- `sub_001CBF80` は dispatch target 0 件の float table selector 候補。生成コードでは `0x2D8700` 以降の float 群を stack に書き、global `0x316FB8 * 4` で index を選び `$v0` として返す。asset entry state handler の分岐で使われる graphics/camera/config selector 候補。
- `sub_00264710` の直接 target を抽出。結果は `scratch\r004_sub_264710_targets.txt`。`0x264B70` は登録済み。生成コードでは object `+0x12` の 16-bit ID が `0xFFFF` でなければ `func_264B70` を呼び、object `+0x10` / `+0x12` を `0xFFFF` に戻す object cleanup helper 候補。
- `sub_00264710` の直接 target を抽出。結果は `scratch\r004_sub_264710_targets.txt`。`0x264B70` は登録済み。生成コードでは object `+0x12` の 16-bit ID が `0xFFFF` でなければ `func_264B70` を呼び、object `+0x10` / `+0x12` を `0xFFFF` に戻す object cleanup helper 候補。
- `sub_00264710` の直接 target を抽出。結果は `scratch\r004_sub_264710_targets.txt`。`0x264B70` は登録済み。生成コードでは object `+0x12` の 16-bit ID が `0xFFFF` でなければ `func_264B70` を呼び、object `+0x10` / `+0x12` を `0xFFFF` に戻す object cleanup helper 候補。
- `sub_00264B70` は dispatch target 0 件の tail jump helper 候補。生成コードでは `$a1 = 元の $a0`, `$a0 = 0x31CEAC` として `func_123ED0` へ jump する。object cleanup から list/table 削除系 helper へ抜ける可能性が高い。
- `sub_00123ED0` は dispatch target 0 件の list remove helper 候補。生成コードでは list header `+0x10` count, `+0x28` base, `+0x30` tail, `+0x2C` head を使い、index * 16 で entry を辿って link を外す。`0x31CEAC` は object cleanup 経路で使われる list/table base 候補。
- `sub_00123ED0` は dispatch target 0 件の list remove helper 候補。生成コードでは list header `+0x10` count, `+0x28` base, `+0x30` tail, `+0x2C` head を使い、index * 16 で entry を辿って link を外す。`0x31CEAC` は object cleanup 経路で使われる list/table base 候補。
- `sub_00123ED0` は dispatch target 0 件の list remove helper 候補。生成コードでは list header `+0x10` count, `+0x28` base, `+0x30` tail, `+0x2C` head を使い、index * 16 で entry を辿って link を外す。`0x31CEAC` は object cleanup 経路で使われる list/table base 候補。
- `sub_0011F950` の直接 target を抽出。結果は `scratch\r004_sub_11F950_targets.txt`。`0x11FC40`, `0x11EB30` は登録済み。生成コードでは object が non-zero のとき `object+0x10` と `object+0x3C` を `func_11FC40` で free し、`func_11EB30(object, 0x68)` で object 自体を free する object destructor 候補。
- `sub_0011FC40` の直接 target を抽出。結果は `scratch\r004_sub_11FC40_targets.txt`。`0x11EE00` は登録済み。生成コードでは `object+0x10` と `object+0x18` が non-zero なら `func_11EE00` で free し、field pointer を 0 にする field free helper 候補。
- `sub_0011FC40` の直接 target を抽出。結果は `scratch\r004_sub_11FC40_targets.txt`。`0x11EE00` は登録済み。生成コードでは `object+0x10` と `object+0x18` が non-zero なら `func_11EE00` で free し、field pointer を 0 にする field free helper 候補。
- `sub_0011FC40` の直接 target を抽出。結果は `scratch\r004_sub_11FC40_targets.txt`。`0x11EE00` は登録済み。生成コードでは `object+0x10` と `object+0x18` が non-zero なら `func_11EE00` で free し、field pointer を 0 にする field free helper 候補。
- `sub_0011EE00` の直接 target を抽出。結果は `scratch\r004_sub_11EE00_targets.txt`。`0x11EE50`, `0x11ECD0` は登録済み。生成コードでは valid pointer に対して `func_11EE50` で free list から block を外し、`func_11ECD0` で coalescing する guest free wrapper 候補。
- `sub_0011ECD0` の直接 target を抽出。結果は `scratch\r004_sub_11ECD0_targets.txt`。`0x11F630` は登録済み。生成コードでは `gp-0x7714` free list を walk し、隣接 free block を結合して `func_11F630` で list から外す heap coalescing helper 候補。
- `sub_0011F630` は dispatch target 0 件の doubly-linked list remove helper 候補。生成コードでは list header `+0`, `+4`, `+8` と entry `+0`, `+4` を操作して entry を list から外す。guest allocator/free list 管理の一部として重要。
- `sub_0011EB30` の直接 target を抽出。結果は `scratch\r004_sub_11EB30_targets.txt`。`0x11A700` は登録済み。生成コードでは valid pointer に対して `func_11A700` を呼び、object destructor から object memory を clear/free する helper 候補。
- `sub_0011EB30` の直接 target を抽出。結果は `scratch\r004_sub_11EB30_targets.txt`。`0x11A700` は登録済み。生成コードでは valid pointer に対して `func_11A700` を呼び、object destructor から object memory を clear/free する helper 候補。
- run61 ビルド完了確認: `r004_gen_diag19_build` status `exit:0`, elapsed `21分1秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56313856`, LastWriteTime `2026/11/28 2:48:48`。run61 runner は `r004_gen_diag19_run61` pid `13556` で起動した。
- run61 集計: `scratch\r004_gen_diag19_run61_summary.txt`。`max_tick=3840`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は run60 と同じ。missing target は `pc=0x283950`, `branch_pc=0x197474`, `ra=0x28182c`。`0x283950` は `sub_002835E0` 内の別 block 候補。次 run では `0x283950` を登録する。
- run62 準備: scratch に `0x283950` 登録 `g_ps2RecompiledFunctionTable[396882] = sub_002835E0_0x2835e0; // 0x283950`、generated `case 0x283950u: goto label_283950;`、`label_283950:` を追加。diagnostic 対象に `0x283950` を追加。差分は `scratch\r004_gen_diag20_vendor.diff` と `scratch\r004_gen_diag20_generated.diff`。監視宣言は `scratch\r004_gen_diag20_run62.watch.json`。
- `sub_002835E0` の直接 target を抽出。結果は `scratch\r004_sub_2835E0_targets.txt`。38 unique target はすべて登録済み。`0x283950` block は `func_264EC0`, `func_142840`, `func_142A00`, `func_11F210`, `func_11EB30`, `func_26DA60`, `func_26DA80` を呼ぶ request/object cleanup 候補。
- `sub_00264EC0` の直接 target を抽出。結果は `scratch\r004_sub_264EC0_targets.txt`。`0x264EF0`, `0x11ECD0`, `0x264F50` は登録済み。生成コードでは `func_264EF0` 後に `func_11ECD0`、`func_264F50(4)` を呼ぶ cleanup wrapper 候補。
- `sub_00142840` は dispatch target 0 件の request status check 候補。生成コードでは index を `0x30B710 + index*7*4` 相当の table entry `+4` から読み、bit 0 を反転して boolean 化する。`0x283950` block の loop で request slot の完了状態を確認している可能性が高い。
- `sub_00142A00` の直接 target を抽出。結果は `scratch\r004_sub_142A00_targets.txt`。`0x20D340`, `0x1408F0` は登録済み。生成コードでは request slot base `0x30B710 + index*7*4` 相当の entry を選び、`+0x10`, `+0x12`, `+0x50` の状態を見て `+4` と `+C` を 0 にし、`func_1408F0(entry+0, 0)` を呼ぶ request slot clear helper 候補。
- `sub_001408F0` の直接 target を抽出。結果は `scratch\r004_sub_1408F0_targets.txt`。`0x290150`, `0x290130` は登録済み。生成コードでは `func_290150` の返り値 lower byte と `gp-0x7C70` state を見て object cleanup / request cleanup を分岐する complex cleanup helper 候補。
- `sub_00290150` は dispatch target 0 件の no-op helper 候補。生成コードでは return するだけ。complex cleanup helper の status query 分岐が現状 no-op である可能性を示す。
- `sub_00290130` は dispatch target 0 件の no-op helper 候補。生成コードでは return するだけ。complex cleanup helper のもう一方の status query 分岐も現状 no-op である可能性を示す。
- `sub_0020D340` は dispatch target 0 件の table accessor 候補。生成コードでは `gp-0x7B68 + index*4` から pointer を読む。request slot clear helper が request table base を解決するために使う可能性が高い。
- `sub_0026DA60` は dispatch target 0 件の global accessor 候補。生成コードでは `gp-0x7AE8` を返す。`sub_0026DA80` は object `+0x128` に `$a1` を書き、`func_2941C0` へ tail jump する object state setter 候補。
- `sub_002941C0` の直接 target を抽出。結果は `scratch\r004_sub_2941C0_targets.txt`。`0x292240`, `0x298390` は登録済み。生成コードでは `$a2` の byte を RGB-like に並べ替えて `func_292240` を呼び、続いて `func_298390(0, 0, 640, 480, 1000, ...)` を呼ぶ draw/display helper 候補。タイトル画面描画に直結する可能性が高い。
- `sub_00298390` の直接 target を抽出。結果は `scratch\r004_sub_298390_targets.txt`。`0x297820` は登録済み。生成コードでは整数引数を float に変換し stack 上に float matrix/param block を作って `func_297820` を呼ぶ display geometry helper 候補。`0x2941C0` 経由で 640x480 相当の描画設定へ到達している。
- `sub_00297820` の直接 target を抽出。結果は `scratch\r004_sub_297820_targets.txt`。`0x260DD0` は登録済み。生成コードでは `gp-0x7964`, `gp-0x795C`, `gp-0x7970` を読み、display packet-like block に tag/size/pointer を書いて `func_260DD0` を呼ぶ GS/display packet builder 候補。タイトル画面表示に直結する可能性が高い。
- `sub_00260DD0` は dispatch target 0 件の global accessor 候補。生成コードでは `gp-0x7B34` を返す。display packet builder の返り値として display state / packet queue pointer を参照している可能性が高い。
- `sub_00292240` は dispatch target 0 件の global setter 候補。生成コードでは `$a0` を `gp-0x7980` に保存する。draw/display helper が色または display state を保存している可能性が高い。
- `sub_00292250` は dispatch target 0 件の display state check helper 候補。生成コードでは `gp-0x7984` と `gp-0x7918` が 1 であることを条件に、stack 上の byte flag を操作する。run58/run59 trace で `0x292250` が繰り返し観測されており、display state 確認が実際に走っている。
- `sub_00264F50` の直接 target を抽出。結果は `scratch\r004_sub_264F50_targets.txt`。`0x11F210` は登録済み。生成コードでは `func_11F210` の返り値を base に、request block `0x314A68`, `0x314A74`, `0x314A78`, `0x314A7C`, `0x314A80`, `0x314A84`, `0x314A88` へ size/offset を書く request block initializer 候補。
- `sub_0011F210` の直接 target を抽出。結果は `scratch\r004_sub_11F210_targets.txt`。`0x11F630`, `0x11F6E0`, `0x11F6A0`, `0x11EB00`, `0x105448`, `0x27EE10`, `0x11EA70` は登録済み。生成コードでは `gp-0x7CE8` alloc counter と `gp-0x7CF0` heap state を使い、`0x3088EC` pool を参照する guest malloc/allocator 候補。
- `sub_0011F630` は dispatch target 0 件の doubly-linked list remove helper 候補。生成コードでは list header `+0`, `+4`, `+8` と entry `+0`, `+4` を操作して entry を list から外す。guest allocator/free list 管理の一部として重要。
- run62 ビルド完了確認: `r004_gen_diag20_build` status `exit:0`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56314368`, LastWriteTime `2026/11/28 3:18:16`。run62 runner は `r004_gen_diag20_run62` pid `15116` で起動した。
- run62 集計: `scratch\r004_gen_diag20_run62_summary.txt`。`max_tick=3720`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は run61 と同じ。missing target は `pc=0x143c60`, `branch_pc=0x143208`, `ra=0x143210`。trace に `0x11c330`, `0x143e10`, `0x1440d0`, `0x1442e0`, `0x14409c`, `0x143210` が現れ、asset/file/request 経路が進行している。`0x143c60` は `sub_00143C40` 内の別 block 候補。次 run では `0x143c60` を登録する。
- run63 準備: scratch に `0x143c60` 登録 `g_ps2RecompiledFunctionTable[69398] = sub_00143C40_0x143c40; // 0x143c60`、generated `case 0x143c60u: goto label_143c60;`、`label_143c60:` を追加。diagnostic 対象に `0x143c60` を追加。差分は `scratch\r004_gen_diag21_vendor.diff` と `scratch\r004_gen_diag21_generated.diff`。監視宣言は `scratch\r004_gen_diag21_run63.watch.json`。
- `sub_00143C40` の直接 target を抽出。結果は `scratch\r004_sub_143C40_targets.txt`。10 unique target はすべて登録済み。`0x143c60` block は `func_147660`, `func_145E60`, `func_145E90`, `func_1CB270`, `func_1CAC20`, `func_1B2550` を呼ぶ request/object lookup 候補。
- `sub_001B2550` の直接 target を抽出。結果は `scratch\r004_sub_1B2550_targets.txt`。`0x1B2640` は登録済み。生成コードでは `func_1B2640` で object/table entry を探し、`$a1` lower 16-bit と entry count を比較して output pointer へ結果を書く object lookup helper 候補。
- `sub_001B2640` は dispatch target 0 件の table search helper 候補。生成コードでは global `0x30CD6C` / `0x30CD70` から table header と base を読み、entry size 16 で `$a0` を linear search する。object lookup helper の下層として重要。
- `sub_001CAC20` の直接 target を抽出。結果は `scratch\r004_sub_1CAC20_targets.txt`。`0x149FC0` は登録済み。生成コードでは `gp-0x7BC0` table base から `$a0*4` 相当の entry を選び、entry `+0` を `$a0` として `func_149FC0` へ tail jump する table dispatch helper 候補。
- `sub_00149F30` の `0x149fc0` block は dispatch target 0 件の table state setter 候補。生成コードでは `gp-0x7C20` base から complex index で entry を選び、flag bit 0x10 を set/clear する。DMA/request table state 操作の可能性が高い。
- `sub_00147660` の直接 target を抽出。結果は `scratch\r004_sub_147660_targets.txt`。`0x123C40` は登録済み。生成コードでは `$a0` と `$a1` bit 0 を組み合わせた key で `func_123C40` を呼び、返り値 index から `0x30BA48 + index*64` 相当の object/request entry を返す lookup helper 候補。
- `sub_00123C40` の直接 target を抽出。結果は `scratch\r004_sub_123C40_targets.txt`。`0x123D00`, `0x123CD0` は登録済み。生成コードでは list header `+0x10` base から entry key を linear search し、見つからなければ `func_123CD0` で追加位置を探す list search helper 候補。
- `sub_00123D00` は dispatch target 0 件の modulo helper 候補。生成コードでは `$a1 % list_header[0]` を返し、list search の index wrap に使われる。
- `sub_00123CD0` は dispatch target 0 件の next index helper 候補。生成コードでは list header `+0x14` base から current index entry を読み、`+1 % list_header[0]` を返す。list search の wrap-around 探索に使う。
- `sub_00145E60` / `sub_00145E90` は dispatch target 0 件の global accessor。`func_145E60` は `gp-0x7C4C` を返し、`func_145E90` は `$a0` を `gp-0x7C50` へ保存する。request/object state の getter/setter 候補。
- `sub_001CB270` は dispatch target 0 件の global accessor 候補。生成コードでは `gp-0x7E80` を返す。request handler が DMA/table manager pointer を取得する経路として重要。
- `sub_001B1C50` の直接 target を抽出。結果は `scratch\r004_sub_1B1C50_targets.txt`。`0x105448` は登録済み。生成コードでは `gp-0x7BE8` cursor と `0x31BC60` table を使い、16-bit key/type を比較して object entry を探す object lookup helper 候補。
- `sub_00105448` の直接 target を抽出。結果は `scratch\r004_sub_105448_targets.txt`。`0x10C9A0`, `0x104548`, `0x10C9F0` は登録済み。生成コードでは `func_10C9A0` で interrupt disable し、stack に syscall args を並べて `func_104548` を呼び、復帰時に `func_10C9F0` へ抜ける syscall wrapper 候補。
- `sub_00104548` の直接 target を抽出。結果は `scratch\r004_sub_104548_targets.txt`。`0x115038`, `0x114848`, `0x115F10`, `0x115830`, `0x117238`, `0x116738`, `0x104370` は登録済み。生成コードでは大量の `case 0x1045xxu` jump table を持つ syscall dispatch 候補。object lookup helper が syscall wrapper 経由で OS service を呼んでいる可能性が高い。
- `sub_00104548` の直接 target を抽出。結果は `scratch\r004_sub_104548_targets.txt`。`0x115038`, `0x114848`, `0x115F10`, `0x115830`, `0x117238`, `0x116738`, `0x104370` は登録済み。生成コードでは大量の `case 0x1045xxu` jump table を持つ syscall dispatch 候補。object lookup helper が syscall wrapper 経由で OS service を呼んでいる可能性が高い。
- run63 ビルド完了確認: `r004_gen_diag21_build` status `exit:0`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56315392`, LastWriteTime `2026/11/28 3:48:20`。run63 runner は `r004_gen_diag21_run63` pid `10564` で起動した。
- run63 集計: `scratch\r004_gen_diag21_run63_summary.txt`。`max_tick=3960`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は run62 と同じ。missing target は `pc=0x143a00`, `branch_pc=0x143208`, `ra=0x143210`。trace に `0x143c60`, `0x143d70`, `0x143860`, `0x143930`, `0x1253c0` が現れ、request/object lookup が進行している。`0x143a00` は `sub_00143930` 内の別 block 候補。次 run では `0x143a00` を登録する。
- run64 準備: scratch に `0x143a00` 登録 `g_ps2RecompiledFunctionTable[69246] = sub_00143930_0x143930; // 0x143a00`、generated `case 0x143a00u: goto label_143a00;`、`label_143a00:` を追加。diagnostic 対象に `0x143a00` を追加。差分は `scratch\r004_gen_diag22_vendor.diff` と `scratch\r004_gen_diag22_generated.diff`。監視宣言は `scratch\r004_gen_diag22_run64.watch.json`。
- `sub_00143930` の直接 target を抽出。結果は `scratch\r004_sub_143930_targets.txt`。10 unique target はすべて登録済み。`0x143a00` block は `func_147660`, `func_25F230`, `func_25EF60` を呼ぶ request/object retry 候補。
- `sub_0025F230` は dispatch target 0 件の object validator 候補。生成コードでは pointer が `0x10000000` 以上で `0x80000001` 未満であることを確認し、header magic `0x48584554`, type `4`, busy bit `0x8000` を検査する。request/object retry の valid check として重要。
- `sub_0025EF60` は dispatch target 0 件の object field accessor 候補。生成コードでは object `+0xA` busy bit を見て、busy なら `object+0x20 + index*4` の offset を読み、busy でなければ offset を 0 として `object+offset` を返す。retry/request 処理で object payload field を参照する可能性が高い。
- `sub_001253C0` は dispatch target 0 件の list flush helper 候補。生成コードでは object type `1` かつ busy bit 0 を確認し、`object+0xC` count 分だけ `object+0x10 + i*0x14` の offset を object base 基準へ変換して、最後に busy bit `0x8000` を set する。request/object list commit 候補。
- `sub_00143830` の直接 target を抽出。結果は `scratch\r004_sub_143830_targets.txt`。9 unique target はすべて登録済み。`0x143860` block は `func_147660`, `func_1254D0`, `func_145E60`, `func_145E90`, `func_1CB270`, `func_1CAC20`, `func_1B2550`, `func_1B1C50`, `func_143930` を呼ぶ request handler 候補。
- `sub_001254D0` は dispatch target 0 件の list flush helper 候補。生成コードでは object busy bit 0 を確認し、`object+0xE` count 分だけ `object+0x10 + i*4` の offset を object base 基準へ変換して、最後に busy bit `0x8000` を set する。request/object list commit 候補。
- `sub_00143D70` の直接 target を抽出。結果は `scratch\r004_sub_143D70_targets.txt`。15 unique target はすべて登録済み。`0x143d70` は `func_147660`, `func_25F230`, `func_1B1AD0`, `func_25F0D0`, `func_1B25E0`, `func_105448`, `func_147D00`, `func_145E60`, `func_145E90`, `func_1CB270`, `func_1CAC20`, `func_1B2550`, `func_1B1C50`, `func_11A548`, `func_1440D0` を呼ぶ complex request handler 候補。
- `sub_001B1AD0` は dispatch target 0 件の object lookup cursor helper 候補。生成コードでは `gp-0x7BE8` cursor と `0x31BC60` table を使い、16-bit key/type を比較して object entry を返し、cursor を 256 まで進める。`sub_001B1C50` と似た table search 経路。
- `sub_0025F0D0` の直接 target を抽出。結果は `scratch\r004_sub_25F0D0_targets.txt`。`0x25EF60`, `0x25EF20` は登録済み。生成コードでは object `+0xA` bit 0x4000 を見て分岐し、`func_25EF60` で payload field を参照しながら object entry を処理する retry/loop helper 候補。
- `sub_0025EF20` は dispatch target 0 件の object field accessor 候補。生成コードでは `object+0x18` を返す。retry/loop helper の payload pointer 取得として重要。
- `sub_001B25E0` の直接 target を抽出。結果は `scratch\r004_sub_1B25E0_targets.txt`。`0x1B2640` は登録済み。生成コードでは `func_1B2640` の返り値から entry `+4` / `+C` を読み、output pointer へ結果を書く object lookup result helper 候補。
- `sub_00147D00` は dispatch target 0 件の object alloc tail jump helper 候補。生成コードでは object `+4` に `$a1` を加算し、`func_11F210(object+4, $a2)` へ tail jump する。request/object allocation 経路として重要。
- `sub_001440D0` の直接 target を抽出。結果は `scratch\r004_sub_1440D0_targets.txt`。14 unique target はすべて登録済み。`0x1440d0` は `func_147580`, `func_1474C0`, `func_25FED0`, `func_25FA60`, `func_20B9C0`, `func_1B6570`, `func_147660`, `func_145E60`, `func_145E90`, `func_1CB270`, `func_1CAC20`, `func_1B2550`, `func_1B1C50`, `func_144480` を呼ぶ complex request handler 候補。
- `sub_0025FED0` の直接 target を抽出。結果は `scratch\r004_sub_25FED0_targets.txt`。`0x25FBE0` は登録済み。生成コードでは object busy bit 0 を確認し、`object+0xC` count 分だけ `object+0x10 + i*4` の offset を `func_25FBE0` で処理する list flush helper 候補。
- `sub_0025FBE0` は dispatch target 0 件の object list processor 候補。生成コードでは entry `+8` offset を object base 基準へ変換し、entry `+0` / `+1` の flag/type に応じて object payload を処理する。request/object list commit の下層として重要。
- run64 ビルド完了確認: `r004_gen_diag22_build` status `exit:0`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56316928`, LastWriteTime `2026/11/28 4:28:04`。run64 runner は `r004_gen_diag22_run64` pid `12336` で起動した。
- run64 集計: `scratch\r004_gen_diag22_run64_summary.txt`。`max_tick=3360`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は run63 と同じ。missing target は `pc=0x2835f0`, `branch_pc=0x2818bc`, `ra=0x28190c`。trace に asset RPC wrapper 相当 `0x29A6B0`, `0x2988D0`, `0x29A570`, `0x29A3C8`, `0x29A4A0` が多数現れ、DMA/GIF は 508 まで増加。`0x2835f0` は `sub_002835E0` 内の別 block 候補。次 run では `0x2835f0` を登録する。
- run65 準備: scratch に `0x2835f0` 登録 `g_ps2RecompiledFunctionTable[396666] = sub_002835E0_0x2835e0; // 0x2835f0`、generated `case 0x2835f0u: goto label_2835f0;`、`label_2835f0:` を追加。diagnostic 対象に `0x2835f0` を追加。差分は `scratch\r004_gen_diag23_vendor.diff` と `scratch\r004_gen_diag23_generated.diff`。監視宣言は `scratch\r004_gen_diag23_run65.watch.json`。
- `0x2835f0` block の静的観測: `func_143030`, `func_146CE0`, `func_145F40`, `func_263250`, `func_145EF0`, `func_11EE00`, `func_12DA50`, `func_27EDC0` を順に呼ぶ cleanup/request completion block 候補。`gp-0x7A58` が non-zero なら `func_11EE00` で free して 0 にする。`sub_002835E0` の直接 target 抽出結果では callee は登録済み。
- `sub_00143030` は dispatch target 0 件の global setter 候補。生成コードでは `gp-0x7C74` に 1 を保存する。request completion / cleanup 経路の state flag 候補。
- `sub_00146CE0` の直接 target を抽出。結果は `scratch\r004_sub_146CE0_targets.txt`。`0x146D10` は登録済み。生成コードでは `$a0` が -1 でなければ `func_146D10($a0, 1)` を呼ぶ request clear wrapper 候補。
- `sub_00146D10` は dispatch target 0 件の request table clear helper 候補。生成コードでは request index から `0x30B94C`, `0x30B94D`, `0x30B94E`, `0x30B964` 相当の entry を 0 にし、`0x30BA2C` の request count を decrement する。request completion / cleanup 経路として重要。
- `sub_00145F40` の直接 target を抽出。結果は `scratch\r004_sub_145F40_targets.txt`。`0x146D10` は登録済み。生成コードでは `0x30B7C0`, `0x30B7C8` を 0 にし、8 件の request entry を `func_146D10` で clear して `0x30BA2C` を 0 にする request table reset helper 候補。
- `sub_00145EF0` は dispatch target 0 件の request table flag setter 候補。生成コードでは `0x30B951`, `0x30B96D`, `0x30B989`, `0x30B9A5`, `0x30B9C1`, `0x30B9DD`, `0x30B9F9`, `0x30BA15` に 1 を書く。request table ready/active flag 候補。
- `sub_0012DA50` の直接 target を抽出。結果は `scratch\r004_sub_12DA50_targets.txt`。`0x1B17D0` は登録済み。生成コードでは `gp-0x7F54` / `gp-0x7F50` の controller/display state を `func_1B17D0` で処理し、最後に -1 へリセットする state cleanup helper 候補。
- `sub_001B17D0` の直接 target を抽出。結果は `scratch\r004_sub_1B17D0_targets.txt`。`0x11A548` は登録済み。生成コードでは controller index 0..0x17 を検査し、`gp-0x7BE4` count と `0x31CC60` table を使って controller state を clear する helper 候補。
- `sub_0027EDC0` の直接 target を抽出。結果は `scratch\r004_sub_27EDC0_targets.txt`。`0x29BE20` は登録済み。生成コードでは `gp-0x7ACC` flag と `gp-0x7ABC` controller index を見て、`gp-0x7ABC != 0xFF` なら `func_29BE20` を呼び `gp-0x7AC0` を 0 にする controller/display state helper 候補。
- `sub_0029BE20` の直接 target を抽出。結果は `scratch\r004_sub_29BE20_targets.txt`。`0x1027D0`, `0x102780` は登録済み。生成コードでは `0x3652B0` table entry を書き、`gp-0x7DA0` controller/display state を `func_1027D0` で取得し、`gp-0x78EC` state を更新する controller/display state helper 候補。
- `sub_001027D0` は dispatch target 0 件の syscall wrapper group 候補。生成コードでは `$v1=0x47`, `$v1=-0x48`, `$v1=0x49` で `syscall 0` を呼ぶ。controller/display state 取得に使う OS service wrapper 候補。
- R003 確定表では `func_1027D0` の `0x47` は `ReferSemaStatus`, `-0x48` は `iReferSemaStatus`。`0x49` は ps2sdk では RFU073 候補。したがって `sub_0029BE20` は sema status 参照を含む controller/display state helper として妥当性が高い。
- runtime 実装確認: `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\Kernel\Syscalls\Sync.cpp` の `ReferSemaStatus` は `$a0` semID から `EeScheduler::semaphore` を引き、`$a1` の `ee_sema_t` へ count/max/init/wait_threads/attr/option を書き、`KE_OK` を返す。sema status 参照が runtime 側で実際に実装されている。
- runtime 実装確認: `SignalSema` / `iSignalSema` は `signalSemaphoreImpl` を経由し、`WaitSema` は `EeScheduler::waitSemaphore` を呼ぶ。`sub_0029D7D0` pump の sema 待ちが runtime 側で成立している。
- run65 ビルド完了確認: `r004_gen_diag23_build` status `exit:0`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56317952`, LastWriteTime `2026/11/28 5:03:03`。run65 runner は `r004_gen_diag23_run65` pid `7564` で起動した。
- run65 集計: `scratch\r004_gen_diag23_run65_summary.txt`。`max_tick=2280`, `dispatch_entries=64`, `scheduler_missing_targets=0`, R010 heap 成功。missing target は出なかったが runner は `exit:-1073741571` (`STATUS_STACK_OVERFLOW`) で終了。last tick は `pc=0x1027a8 ra=0x297d98`, log 末尾は `0x297FE0 -> 0x1201B0 -> 0x297FE0 -> 0x1201B0` を含む `target=0x292250` watch-call 反復。次は display/controller loop の call depth 診断を優先する。参照: `docs/ai/known-issues/KI-20261127-16-r004-run65-stack-overflow.md`。
- run66 準備: `ps2_runtime.cpp` の `dispatchGuestBranch` に thread_local call depth 診断 `[r004:dispatch-depth]` を追加。dynamic entry 追加は行わず、まず display/controller loop の nested call depth を計測する。差分は `scratch\r004_gen_diag24_vendor.diff` と `scratch\r004_gen_diag24_generated.diff`。監視宣言は `scratch\r004_gen_diag24_run66.watch.json`。
- run66 ビルド完了確認: `r004_gen_diag24_build` status `exit:0`, elapsed `30秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56318464`, LastWriteTime `2026/11/28 5:46:51`。run66 runner は `r004_gen_diag24_run66` pid `11196` で起動した。
- run66 ビルド完了確認: `r004_gen_diag24_build` status `exit:0`, elapsed `30秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56318464`, LastWriteTime `2026/11/28 5:46:51`。run66 runner は `r004_gen_diag24_run66` pid `10708` で起動した。
- run66 集計: `scratch\r004_gen_diag24_run66_summary.txt`。`max_tick=2280`, `dispatch_entries=64`, `scheduler_missing_targets=0`, R010 heap 成功。runner status は `exit:-10773741571` (`STATUS_STACK_OVERFLOW`)。`[r004:dispatch-depth]` は 1 件も出ず、`[r004:scheduler-exec]` も出なかった。last tick は `pc=0x27e7f8 ra=0x27e7f8 sp=0x1feff90 dma=1269 gif=1269`。ログ末尾は `target=0x292250 source=0x298034 sp=0x1fdbfd0 savedRaAddr=0x1fdbf80 a0=0x5 s0=0x6` の watch-call 反復。次 run67 は dynamic entry 追加をやめ、scratch の `ps2EntryRunner` に MSVC `/STACK:16777216` を追加して C++ スタックサイズだけ上げる実験にする。参照: `docs/ai/known-issues/KI-20261127-16-r004-run65-stack-overflow.md`。
- run67 準備: `scratch\vendor\PS2Recomp\ps2xRuntime\CMakeLists.txt` の MSVC link options に `target_link_options(ps2EntryRunner PRIVATE "/STACK:16777216")` を追加。dynamic entry 追加と diagnostic 追加は行わない。差分は `scratch\r004_gen_diag25_vendor.diff` と `scratch\r004_gen_diag25_generated.diff`。監視宣言は `scratch\r004_gen_diag25_run67.watch.json`。ビルドは `r004_gen_diag25_build` で開始した。
- run67 ビルド完了確認: `r004_gen_diag25_build` status `exit:0`, elapsed `1分30秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56318464`, LastWriteTime `2026/11/28 6:51:51`。`docs\ai\tmp\r004_pe_stack_reserve.py` で PE header を確認し、`SizeOfStackReserve=0x1000000` (`16777216`) を確認。run67 runner は `r004_gen_diag25_run67` pid `9520` で起動した。
- run67 集計: `scratch\r004_gen_diag25_run67_summary.txt`。`max_tick=32640`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。`STATUS_STACK_OVERFLOW` は再現せず、progress target 30000 を超えた。last tick は `pc=0x15db30 ra=0x283ea4 sp=0x1feff00 dma=3772 gif=3772 activeThreads=4`。missing target は `pc=0x15db30`, `branch_pc=0x283e38`, `ra=0x283ea4`。`0x15db30` は `sub_0015DB10` 内の別 block 入口で、`func_283BF0` を呼ぶ。次 run68 は `0x15db30` を dynamic entry 登録する。参照: `docs/ai/known-issues/KI-20261127-16-r004-run65-stack-overflow.md`。
- run68 準備: scratch に `0x15db30` 登録 `g_ps2RecompiledFunctionTable[95946] = sub_0015DB10_0x15db10; // 0x15db30`、generated `case 0x15db30u: goto label_15db30;`、`label_15db30:` を追加。diagnostic 対象に `0x15db30` を追加し、`EeScheduler.cpp` の scheduler-exec 診断にも `0x15db30` を追加。差分は `scratch\r004_gen_diag26_vendor.diff` と `scratch\r004_gen_diag26_generated.diff`。監視宣言は `scratch\r004_gen_diag26_run68.watch.json`。ビルドは `r004_gen_diag26_build` で開始した。
- run68 ビルド完了確認: `r004_gen_diag26_build` status `exit:0`, elapsed `14分31秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56318464`, LastWriteTime `2026/11/28 7:23:49`。run68 runner は `r004_gen_diag26_run68` pid `15388` で起動した。
- run68 集計: `scratch\r004_gen_diag26_run68_summary.txt`。`max_tick=32640`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。`STATUS_STACK_OVERFLOW` は再現せず、progress target 30000 を超えた。missing target は run67 の `pc=0x15db30` から `pc=0x286420`, `branch_pc=0x28187c`, `ra=0x281884` へ進んだ。last tick は `pc=0x286420 ra=0x281884 sp=0x1feff90 dma=3958 gif=3958 activeThreads=4`。missing target 前後の trace に `0x260dd0`, `0x290c80`, `0x148460`, `0x148440`, `0x2629e0`, `0x261490`, `0x26da60`, `0x260fe0`, `0x260f00`, `0x295650`, `0x290f30`, `0x297c60`, `0x293bf0`, `0x290be0`, `0x25bc20`, `0x291dd0`, `0x291980`, `0x291960`, `0x293d10` などの display packet / asset / request helper 相当が現れた。`0x286420` は `sub_00286290` 内の別 block 入口。次 run69 は `0x286420` を dynamic entry 登録する。
- run69 準備: scratch に `0x286420` 登録 `g_ps2RecompiledFunctionTable[399622] = sub_00286290_0x286290; // 0x286420`、generated `case 0x286420u: goto label_286420;`、`label_286420:` を追加。diagnostic 対象に `0x286420` を追加し、`EeScheduler.cpp` の scheduler-exec 診断にも `0x286420` を追加。差分は `scratch\r004_gen_diag27_vendor.diff` と `scratch\r004_gen_diag27_generated.diff`。監視宣言は `scratch\r004_gen_diag27_run69.watch.json`。ビルドは `r004_gen_diag27_build` で開始した。`sub_00286290` の dispatch target 63 件はすべて登録済み。
- run69 ビルド完了確認: `r004_gen_diag27_build` status `exit:0`, elapsed `12分30秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56320000`, LastWriteTime `2026/11/28 7:51:53`。run69 runner は `r004_gen_diag27_run69` pid `10756` で起動した。
- run69 集計: `scratch\r004_gen_diag27_run69_summary.txt`。`max_tick=32400`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。`STATUS_STACK_OVERFLOW` は再現せず、progress target 30000 を超えた。missing target は run68 の `pc=0x286420` から `pc=0x2862a0`, `branch_pc=0x2818bc`, `ra=0x28190c` へ進んだ。last tick は `pc=0x2862a0 ra=0x28190c sp=0x1feff90 dma=5881 gif=5881 activeThreads=4`。`0x2862a0` は `sub_00286290` 内の別 block 入口で、`func_146CE0` を呼ぶ。次 run70 は `0x2862a0` を dynamic entry 登録する。
- run70 準備: scratch に `0x2862a0` 登録 `g_ps2RecompiledFunctionTable[399526] = sub_00286290_0x286290; // 0x2862a0`、generated `case 0x2862a0u: goto label_2862a0;`、`label_2862a0:` を追加。diagnostic 対象に `0x2862a0` を追加し、`EeScheduler.cpp` の scheduler-exec 診断にも `0x2862a0` を追加。差分は `scratch\r004_gen_diag28_vendor.diff` と `scratch\r004_gen_diag28_generated.diff`。監視宣言は `scratch\r004_gen_diag28_run70.watch.json`。ビルドは `r004_gen_diag28_build` で開始した。`sub_00146CE0` の dispatch target は `0x146D10` 1 件で登録済み。
- run70 ビルド完了確認: `r004_gen_diag28_build` status `exit:0`, elapsed `12分30秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56321024`, LastWriteTime `2026/11/28 8:23:53`。run70 runner は `r004_gen_diag28_run70` pid `18152` で起動した。
- run70 集計: `scratch\r004_gen_diag28_run70_summary.txt`。`max_tick=63120`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。`STATUS_STACK_OVERFLOW` は再現せず、progress target 30000 を大きく超えた。missing target は `pc=0x287010`, `branch_pc=0x197474`, `ra=0x28182c`。last tick は `pc=0x287010 ra=0x28182c sp=0x1feff90 dma=5882 gif=5882 activeThreads=4`。`0x287010` は `sub_00286A80` 内の別 block 入口。ユーザー目視でタイトル画面までは動いていたが FPS が非常に低いと報告。入力受領はログから未確認。参照: `docs/ai/known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md`。
- run71 準備: scratch に `0x287010` 登録 `g_ps2RecompiledFunctionTable[400386] = sub_00286A80_0x286a80; // 0x287010`、generated `case 0x287010u: goto label_287010;`、`label_287010:` を追加。diagnostic 対象に `0x287010` を追加し、`EeScheduler.cpp` の scheduler-exec 診断にも `0x287010` を追加。差分は `scratch\r004_gen_diag29_vendor.diff` と `scratch\r004_gen_diag29_generated.diff`。監視宣言は `scratch\r004_gen_diag29_run71.watch.json` で validate OK。ビルドは `r004_gen_diag29_build` pid `12684` で開始した。`0x1b74f0` は既に登録済み。run71 runner は `PS2X_CALLBACK_STACK_DIAG=1` に加えて `PS2X_PERF_LOG=1` を設定し、低FPSの `[perf] guest_vps/host_fps` を初めて定量計測する予定。
- run71 集計: `scratch\r004_gen_diag29_run71_summary.txt`。`max_tick=9600`, `scheduler_missing_targets=0`, `alloc_fails=0`, `heap_guards=0`。ユーザー目視でタイトル画面へ入ったことを確認。low FPS を定量: 初期 `guest_vps=53.0 host_fps=53.3` から `17.0`, `6.8-8.7` まで低下し、audio rate も `42k -> 13k -> 5k` 前後。実行は `scratch\r004_gen_diag29_run71.log` で progress stalled 通知後に停止した。
- run71 GS stats 診断: 同一 exe で `PS2X_GS_STATS=1` を追加し `scratch\r004_gen_diag29_run71_gsstats.log` を取得。後の title 安定区間で `guest_vps=60.0 host_fps=59.8 black_frames=0 audio_rate≈48k audio_underruns=+0` まで回復。`scratch\r004_gen_diag29_run71_gsstats_summary.txt` で `max_tick=72000`, missing target は `pc=0x286a90`, `branch_pc=0x2818bc`, `ra=0x28190c`。`0x286a90` は `sub_00286A80` 内 block 入口で dynamic entry slot `400034` 候補。低 FPS は初期化/loading 区間の症状として記録し、永続 60fps 欠如とは断定しない。
- 性能基線調査記録: `docs/ai/reference/ps2-performance-baseline.md`。GS/GIF/DMA/EE/VU/IOP の PS2 本来動作、現行 scratch 実装、run71 GS stats、改善候補優先順位を整理した。次の性能診断提案は (1) `0x286a90` dynamic entry 実験、(2) aggressive logging OFF control run、(3) GS hazard reason counters、(4) pad/request wrapper 単一原因置換、(5) `GSRasterBackend` GPU 置換設計。
- baseline 保全: run71 executable `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` size `56323072`, LastWriteTime `2026/11/28 9:38:19` を `scratch\r004_gen_diag29_run71_baseline.ps2EntryRunner.exe` へ複写した。
- run72 正当性確認: `sub_00281720` の object handler dispatch は `gp-0x7A78` 経由 object base `0x30892C`, `+0x30` table entry, `table entry +8` handler pointer を参照する既存 runtime 観測がある。ELF handler table `0x2E4B50` index8 は `+0=0x287010`, `+4=0x286d00`, `+8=0x286a90`。`0x286a90` は `sub_00286A80` 内の prologue block (`addiu $sp,$sp,-0x40` / callee-saved save / object `+0x14` 検査) で、無条件アドレスではなく handler table 由来の正当な dynamic entry 候補。直接 dispatch target 抽出 `scratch\r004_sub_286A80_targets.txt`: `unique_targets=78`, `unregistered=0`。
- run72 準備: scratch に `g_ps2RecompiledFunctionTable[400034] = sub_00286A80_0x286a80; // 0x286a90`、generated `case 0x286a90u: goto label_286a90;`、`label_286a90:` を追加。diagnostics target/dbgPc/scheduler-exec へ `0x286a90` を追加。差分は `scratch\r004_gen_diag30_vendor.diff` と `scratch\r004_gen_diag30_generated.diff`、監視宣言 `scratch\r004_gen_diag30_run72.watch.json`。ビルドは `r004_gen_diag30_build` pid `8832` で開始し `exit:0`。成果物 size `56325120`, LastWriteTime `2026/11/28 11:07:19`。runner は `r004_gen_diag30_run72` pid `4912` で `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` で起動した。
- run72 初期観測: dynamic entry chain は `0x2a46b0` の `+8` state が `0 -> 1 -> 3 -> 4 -> 2 -> 5` と遷移し、`0x145750`, `0x145550`, `0x144f50`, `0x1451b0`, `0x2a4670` の dispatch entry を観測。初期 GS stats では `tracked/s=0`, `untracked/s≈24`, `prims/batch=1`, `Mpx/s≈11`, `alone≈25-90%` となり batching はほぼ効いていない。`0x286a90` の scheduler-exec / dispatch-entry は初期ログでは未観測。
- run72 集計: `scratch\r004_gen_diag30_run72_summary.txt`。`max_tick=30120`, `scheduler_missing_targets=0`, `dispatch_entries=64`, R010 heap 成功。`0x286a90` dynamic entry 追加により run71_gsstats で見えた missing target は消えた。ただし diagnostic cap 64 により `0x286a90` 実行そのものは明示ログで確認できていない。object dispatch state 診断では `0x2a4670` の `+8=0` 反復が支配的で、request check `func_2A3930` が `0` を返し続けて state 遷移していない可能性が高い。`gp-0x788C` byte が初期化済みでないと `func_2A3930` は `0` 側へ抜ける static path がある。low FPS は title request polling loop 区間で `guest_vps=6-8` 相当のまま。run72 long 監視を `scratch\r004_gen_diag30_run72_long.log` で progress target `100000` へ拡張して継続した。
- run72 long 集計: `scratch\r004_gen_diag30_run72_long_summary.txt`。`max_tick=14160`, `scheduler_missing_targets=0`, `alloc_fails=0`。最新区間 `guest_vps=6.5-9.8`, `host_fps=6.8-10.6`, `audio_rate=5.2k-7.8k`, `audio_underruns=+8-+13`。`[dispatch:watch-call]` は 7223 行。GS stats は `tracked/s=0`, `prims/batch=781`, `alone/s=2167`, `idle=0%` で request polling / title idle loop 相当が続く。`0x286a90` / `0x286d00` 実行明示ログや new missing target は未観測。
- run73 logging control 準備: `ps2_runtime.cpp` の `[dispatch:watch-call]` を env gate default OFF + 最大256件へ変更した scratch source を使用して build `r004_gen_diag31_build` を起動。dynamic entry `0x286a90` はそのまま。runner 起動時 `PS2X_WATCH_CALL_DIAG` は設定しない。比較対象は run72 long の `max_tick=14160`, `[dispatch:watch-call]=7223`, guest/host FPS。run73 で watch-call logs が激減し、FPS/tick進行が変われば logging overhead 候補、変わらず request polling/GS hazard 候補。差分: `scratch\r004_gen_diag31_vendor.diff` と `scratch\r004_gen_diag31_generated.diff`。監視宣言: `scratch\r004_gen_diag31_run73_watchcall_off.watch.json`。
- request wrapper cluster 置換準備: dry-run helper `docs\ai\tmp\r004_apply_request_stub_cluster.py` を作成。`sub_0029A1C0` から `sub_0029A6B0` 直前 current 58 行を skip 版 1644 行へ置換し、register `419966` を `scePad2End_0x29a200` から `sub_0029A1C0_0x29a1c0; // 0x29a200` へ修正する。dry-run 境界: `generated block lines 2075477-2075534`。run73 baseline 確定後に単独原因実験として適用する。
- run73 初期 logging control 観測: `r004_gen_diag31_build` 完了 (`exit:0`, 18分0秒, exe LastWriteTime `2026/11/28 12:30:13`, size `56325120`)。runner `r004_gen_diag31_run73_watchcall_off` 起動後、1分時点で `[dispatch:watch-call]` count=`0`, `max_tick=1440`, `scheduler_missing=0`, first perf `53.1/52.7`, latest `vsync=3060 guest_vps=23.1 host_fps=23.1`。同 vsync 付近の run72 long は `3032:32.1`, `3138:20.8`, `3295:31.4`, `3440:28.5`, `3479:7.2`, `3512:6.4` であり、watch-call 排除だけで初期 request loop の FPS が劇的に改善したとはまだ言えない。比較集計: `scratch\r004_run72_73_logging_comparison.txt`。
- run73 logging control 最終: `scratch\r004_gen_diag31_run73_watchcall_off_summary.txt`, `scratch\r004_run72_73_logging_final.txt`。run73 は `max_tick=14880`, `scheduler_missing_targets=0`, `[dispatch:watch-call]=0`, first perf `53.1/52.7`, last perf `8.0/8.2`, `audio_rate last=6312`。run72 long は `max_tick=14160`, `[dispatch:watch-call]=7310`, last perf `7.1/7.5`, `audio_rate last=5679`。同 tick 付近で watch-call OFF は tick進行がわずかに速いが、低 FPS を解消するほどではなく、logging overhead 単独原因ではない判定。run73 baseline executable は `scratch\r004_gen_diag31_run73_watchcall_off_baseline.ps2EntryRunner.exe` に保全した。
- run74 wrapper 置換適用: `docs\ai\tmp\r004_apply_request_stub_cluster.py --apply` を実行。`sub_0029A1C0` から `sub_0029A6B0` 直前 58 行の libpad2 stub cluster を skip 版 1644 行へ置換。register `419966` は `sub_0029A1C0_0x29a1c0; // 0x29a200` へ変更。backup: `scratch\r004_generated_before_request_cluster.cpp`, `scratch\r004_register_before_request_cluster.cpp`。置換後 cluster dispatch target 抽出 `scratch\r004_request_cluster_replacement_targets.txt`: unique targets すべて登録済み、unregistered=0。run74 では dynamic entry 構成を変えず wrapper 置換効果のみを測定する。
- run74 集計: `scratch\r004_gen_diag32_run74_request_cluster_summary.txt`, `scratch\r004_run73_74_wrapper_comparison.txt`。`max_tick=7800`, `scheduler_missing_targets=1`, new missing target `thread=2 entry=0x2984a0 pc=0x29a5b0 branch_pc=0x29a854 ra=0x29a5b0`。run73 baseline と比較し FPS は有意改善なし (`last 7.5/7.7` vs run73 `8.0/8.2`)。wrapper 置換自体は request polling FPS をすぐ改善しなかったが、本来の request helper path を通した結果 `sub_0029A570` 内の正当な internal label `0x29a5b0` へ scheduler が到達し、thread2 が dormant になった。`0x29a5b0` は `sub_0029A570` の case/label を既に持つ return continuation 入口であり、dynamic entry slot `420202` として登録可能。
- run75 準備: `g_ps2RecompiledFunctionTable[420202] = sub_0029A570_0x29a570; // 0x29a5b0` を追加。diagnostics target/dbgPc/scheduler-exec に `0x29a5b0` を追加。差分は `scratch\r004_gen_diag33_vendor.diff` と `scratch\r004_gen_diag33_generated.diff`、監視宣言 `scratch\r004_gen_diag33_run75_29a5b0.watch.json`。run74 wrapper baseline exe は `scratch\r004_gen_diag32_run74_request_cluster_baseline.ps2EntryRunner.exe` に保全した。
- run75 初期観測: `0x29a5b0` dynamic entry 登録後、`[r004:scheduler-exec] pc=0x29a5b0 entry=0x2984a0 ra=0x29a5b0` を観測。run74 で dormant になっていた thread2 request helper path が再開したことを確認。初期 perf は `vsync=1160 guest_vps=28.5 host_fps=28.1`, GS stats `alone=87.5%`, `idle=0%`。FPSはまだ初期低〜中程度。
- run75 集計: `scratch\r004_gen_diag33_run75_29a5b0_summary.txt`, `scratch\r004_run74_75_comparison.txt`。run74 と同じ `max_tick=7800` で停止したが、`scheduler_missing_targets` は `1 -> 0`、`[r004:dispatch-entry] target=0x29a5b0` は 40 件観測。FPS は run74 `last 7.5/7.7` から `7.9/8.3` へ微増、`vsync=10081`, audio underruns `1359 -> 1510`。したがって `0x29a5b0` dynamic entry は thread2 request helper path を再開させ停止点は除去したが、request polling 低速の主要因を解消してはいない。
- build time reduction 調査: `scratch\r004_build_time_reduction_plan.txt`。安全な主案は巨大 generated TU を chunk 分割し dynamic entry 編集時の再コンパイル対象を局所化。次に unity skip + chunk, 実行停止中限定の `/MP4/6`, logging variant build cache分離。現状 1 CPU / 12 logical, runner 稼働中は高並列 build は計測ノイズになるため推奨しない。sccache は PATH になし。
- 次工程計画（run75 以降・build time 改善を含む):
  1. run75 完了判定: progress target `30000` 到達または new missing target / scheduler stalled 地点まで観測し、`0x29a5b0` 以降の request helper 進行、title idle から menu/request completion への遷移、new dynamic entry 候補の正当性を記録する。
  2. 実行経路の次停止点: 新 missing target が出た場合のみ次の dynamic entry を追加する。追加前に handler table、call/return 文脈、generated label/case、callee targets の登録有無を確認し、無条件登録はしない。
  3. 入力実証: 実行経路が menu/request completion へ進むことを確認したうえで、`scePad2CreateSocket`, `scePad2Read`, `scePad2GetState` の low-volume log、または debug panel の Pad tab で readLogCount / lastButtons / lastData が増加するか確認する。キー送信だけでは成功とみなさない。
  4. 現行状態保全: 現在の launchable scratch は `scratch\r004_gen_diag33_run75_29a5b0_baseline.ps2EntryRunner.exe`, `scratch\r004_gen_diag33_vendor.diff`, `scratch\r004_gen_diag33_generated.diff`, `scratch\r004_run75_source_snapshot\runner\` に保存済み。build time 実験で壊した場合、snapshot copy → baseline CMake cache rebuild で復旧する。
  5. Build time 短縮実施順:
     a. 巨大 generated TU を機能境界で chunk 分割する helper を作成。dry-run で各 chunk の行数・function 数・dispatch target 数を集計し、compile 可能性を静的確認する。
     b. 分割実験は既存 scratch baseline を直接壊さないため、`scratch\vendor\PS2Recomp_split` または同等の隔離 source copy + `scratch\build\PS2Recomp_split` cache で行う。
     c. 分割 build cache での初期 configure/build 時間を計測し、同一 dynamic entry を1つ追加した incremental rebuild 時間を run75 baseline の13分30秒と比較する。
     d. chunk 分割が有効なら generated chunk だけ unity から除外し、runner 停止中に限り `/MP4` で並列ビルドを試す。runner 稼働中は FPS 計測が汚染されるため `/MP` を有効化しない。
     e. split build が現行実行と同等であることを build success、title boot、missing target、perf logs 数値で確認してから scratch 実験 build 方式へ採用する。mainline 統合はしない。
  6. Build time 改善後、logging/GS hazard/request wrapper の各独立実験を split incremental build で高速化し、必要なら GS hazard reason counters を導入する。ZMSK 最適化は reason counter 実測前に適用しない。
- build time 短縮実施開始: 現行 scratch baseline 保全後に `docs\ai\tmp\r004_split_generated_functions.py` を実行。generated 97MB 相当の `ps2_recompiled_functions.cpp` を 17 chunk へ分割し、`src\runner\generated\ps2_recompiled_functions_part_*.cpp` を CMake glob へ追加、generated chunk だけ `SKIP_UNITY_BUILD_INCLUSION TRUE` を設定。元の巨大ファイルは79 byte のコメント placeholder へ縮退。isolated split copy にも同じ分割を適用済み。split incremental build `r004_gen_diag34_split_build` を開始した。結果: initial split build `exit:0`, elapsed `17分30秒` (全chunk新規)。chunk001 のみに無害コメントを追加した incremental build `r004_gen_diag34_split_incremental001` は `exit:0`, elapsed `1分30秒`, ログで再コンパイルされた generated source は `ps2_recompiled_functions_part_001.cpp` だけ。従来 dynamic entry build 12-18分に対し、chunk 分割 incremental は約1/10 に短縮。挙動検証 run `r004_gen_diag34_run76_split_verify` を起動した。baseline restore helper: `docs\ai\tmp\r004_restore_run75_baseline.ps1`。
- split verify 成功: `r004_gen_diag34_run76_split_verify` は `exit:0` build の scratch split executable で title を表示し、ユーザー目視でも分割前との差異なし。集計 `scratch\r004_gen_diag34_run76_split_verify_summary.txt`: `max_tick=68400`, `scheduler_missing_targets=1`, stable `guest_vps≈59.9-60.2`, `host_fps≈57.4-59.6`, `audio_rate≈47.9k-48.2k`, underruns `0`。`0x29a5b0` dispatch 40件を確認しつつ、thread1 の次の new missing target は `pc=0x286d00`, `branch_pc=0x28187c`, `ra=0x281884`。これは handler table index8 `+4` と `sub_00286A80` 内 prologue helper の双方で正当性を確認済み。run76 split baseline exe は `scratch\r004_gen_diag34_run76_split_baseline.ps2EntryRunner.exe` に保全。
- run77 準備: scratch split generated chunk013 に `case 0x286d00u: goto label_286d00;`, `label_286d00:` を追加。register slot `400190` 登録。diagnostics に `0x286d00` を追加。差分: `scratch\r004_gen_diag35_vendor.diff` と combined generated diff `scratch\r004_gen_diag35_generated.diff`。build `r004_gen_diag35_build` 起動。split incremental のため chunk013 再コンパイルのみになる想定。
- run77 結果: `r004_gen_diag35_build` 完了 `exit:0`, elapsed `2分30秒`, ログで generated 再コンパイルは `ps2_recompiled_functions_part_013.cpp` だけ。split incremental が `2分30秒` で dynamic entry 再ビルドに有効と確認。run77 runner `scratch\r004_gen_diag35_run77_286d00.log` は `max_tick=21600`, missing target `thread=1 entry=0x100008 pc=0x288f00 branch_pc=0x197474 ra=0x28182c`。`0x286d00` dispatch / scheduler-exec は明示ログにまだ出なかった。
- run78 正当性確認: `0x288f00` は `sub_00288B70_0x288b70` range (`0x288b70 - 0x289050`) 内の別 prologue block (`addiu $sp,$sp,-0x50`, callee-saved save, global table write, loop) である。同一関数内の多くの continuation label は既に register 済みで、`402358=0x288ee0`, `402376=0x288f28` の間の `402366=0x288f00` が欠けている。関数 dispatch targets 抽出 `scratch\r004_sub_288B70_targets.txt`: `unique_targets=91`, `unregistered=0`。次候補 dynamic entry slot `402366`。
- run78 準備: `g_ps2RecompiledFunctionTable[402366] = sub_00288B70_0x288b70; // 0x288f00`、generated chunk014 `case 0x288f00u: goto label_288f00;`, `label_288f00:`、diagnostics `0x288f00` を追加。split helper `docs\ai\tmp\r004_extract_generated_chunk_targets.py` を作成。diffs: `scratch\r004_gen_diag36_vendor.diff`, `scratch\r004_gen_diag36_generated.diff`。build `r004_gen_diag36_build` 起動し `exit:0`, elapsed `2分0秒`。ログで generated 再コンパイルは `ps2_recompiled_functions_part_014.cpp` だけ。成果物 `56355328 bytes`, `2026/11/28 14:58:09`。run78 runner `r004_gen_diag36_run78_288f00` 起動、baseline exe は `scratch\r004_gen_diag36_run78_288f00_baseline.ps2EntryRunner.exe` に保全。
- run78 結果と黒画面報告: ユーザー報告で game window が真っ暗。ログでは latest `vsync≈79133`, `guest_vps≈60.0`, `host_fps≈59.4`, `audio_rate≈48k`, underruns0, `black_frames≈291/79133` で全 frame 黒ではなく一部黒。missing target は `0x288f00` ではなく `thread=1 pc=0x1443b0 branch_pc=0x143208 ra=0x143210` へ移動。`sub_001440D0` 内の continuation prologue で、dispatch target 14 unique すべて登録済み。これは title から別 scene/object phase へ遷移したまたは遷移途中で thread1 だけが停止した状態の可能性がある。次 run79 で `0x1443b0` dynamic entry を登録し、黒画面が scene transition なのか regression なのかを切り分ける。
- request state diagnostic 実装準備: `ps2_runtime.cpp` の aggressive tick diagnostic 後に `[r004:request-state]` を追加。対象 pc は `0x2a4670`, `0x29a5b0`, `0x1443b0`, `0x288f00`。ログ内容は `gp-0x788C` scene init byte、`gp-0x7888` request status byte、`gp-0x78A0` 16-bit timer, `gp-0x78A4` mode byte、absolute `0x39249C`, `0x398E70/74/78`。dynamic entry behavior は変更せず diagnostics のみ。run79 実行中のため次 build 以降で検証する。
- new missing target 残数 estimate: `scratch\r004_missing_target_estimate.txt`。Object handler table は non-zero pointer72件中44件未登録。Scene handler snippets は29件中28件未登録。Known table-derived candidates 約72件。Broad static prologue candidates は831件未登録だが大半は到達しない見込み。現在の active object dispatch path は `0x1435c0` で停止しており、保守的には次に1-5件、現実的には10-30件、静的 upper bound としては72件(table candidates)+831件(all prologues)の範囲で考える。
- ユーザー目視更新: タイトル画面を放置すると対戦デモが始まるタイミングでブラックアウト。run79 stable60 後に missing `0x1435c0` へ移動していた点と整合する。これは title idle から demo transition へ進む境界で thread1 停止、または scene/display transition が不完全な可能性。run80 で `0x1435c0` 登録後、black_frames 推移、request-state、new missing target を観測する。
- run73 logging control 実装準備: run72 実行中は再ビルドせず、future build のための scratch source gate を追加した。`ps2_log.h` に `PS2X_WATCH_CALL_DIAG` env gate を追加し、`ps2_runtime.cpp` の high-volume `[dispatch:watch-call]` を default OFF・enabled 時最大 256 件へ変更。dynamic entry 自体は変更しない。run72 の vendor/generated diff と baseline executable は既に保存済み。run72 停止後、logging OFF variant build/run を単独原因実験として実行する。ZBUF reg log 追加 (`GS_REG_ZBUF_1/2` を `[gs:reg]` interesting list へ入れる) は有効だと判断したが、run73 の watch-call gate 実験と混ぜないため一旦 revert し、run74 の別 diagnostic run として適用する予定。
- runtime 実装確認: `SignalSema` / `iSignalSema` は `signalSemaphoreImpl` を経由し、`WaitSema` は `EeScheduler::waitSemaphore` を呼ぶ。`sub_0029D7D0` pump の sema 待ちが runtime 側で成立している。
- run58 ビルド完了確認: `r004_gen_diag16_build` status `exit:0`, elapsed `21分31秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56310784`, LastWriteTime `2026/11/28 1:22:37`。run58 runner は `r004_gen_diag16_run58` pid `16896` で起動した。
- asset wrapper 差し替え実験の事前確認: `sub_0029A808`, `sub_0029A860`, `sub_0029A8C8`, `sub_00299570` の直接 target を抽出。結果は `scratch\r004_sub_29A808_targets.txt`, `scratch\r004_sub_29A860_targets.txt`, `scratch\r004_sub_29A8C8_targets.txt`, `scratch\r004_sub_299570_targets.txt`。`0x299570`, `0x103058`, `0x10C9A0`, `0x10C9F0`, `0x1027A0`, `0x106830`, `0x29A198`, `0x102780`, `0x106A30` はすべて登録済み。`docs\ai\tmp\r004_replace_asset_wrapper_stubs.py` の dry-run で `sub_0029A3C8` / `sub_0029A4A0` / `sub_0029A570` を skip 版へ置換可能と確認。run58 結果後に隔離実験として適用候補。
- run58 集計: `scratch\r004_gen_diag16_run58_summary.txt`。`max_tick=8520`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は `0x2a4670` 50 件, `0x2a46b0` 10 件, `0x145750` 1 件, `0x145550` 1 件, `0x144f50` 1 件, `0x1451b0` 1 件。`0x2a4670` は `a0=0x30893c`, `+8=0x0`, `+14=0xffffffff` で繰り返し実行。missing target は `pc=0x29fe20`, `branch_pc=0x29eb38`, `ra=0x29eb40`。`0x29fe20` は `sub_0029F7C0` 内の別 block で、`func_29E2F0` を呼ぶ入口候補。次 run では `0x29fe20` を登録する。
- run59 準備: scratch に `0x29fe20` 登録 `g_ps2RecompiledFunctionTable[425862] = sub_0029F7C0_0x29f7c0; // 0x29fe20`、generated `case 0x29fe20u: goto label_29fe20;`、`label_29fe20:` を追加。diagnostic 対象に `0x29fe20` を追加。差分は `scratch\r004_gen_diag17_vendor.diff` と `scratch\r004_gen_diag17_generated.diff`。監視宣言は `scratch\r004_gen_diag17_run59.watch.json`。
- `sub_0029F7C0` と `sub_0029E2F0` の直接 target を抽出。結果は `scratch\r004_sub_29F7C0_targets.txt`, `scratch\r004_sub_29E2F0_targets.txt`。`sub_0029F7C0` の 29 unique target はすべて登録済み。`sub_0029E2F0` は dispatch target 0 件で、`0x39B400` から 30 件 × 32 byte を copy する table copy helper 候補。
- run58 の動的証拠: log line 4737 で `[MC] GetInfo port=0 type=2 free=8192 format=1 result=0`, `[MC] Sync cmd=1 result=0`, `[MC] GetDir port=0 '/BISLPM-66660' maxent=10 -> result=0`, `[MC] Sync cmd=13 result=0` を確認。タイトル画面前に memory card 検索/同期相当が走っている。DMA/GIF は `dma=68 gif=68` まで増加。
- run58 の GS 証拠: `[gs:gif]` が `idx=10..19 size=35072 nloop=4` を繰り返し、`[gs:prim]` は `type=4`, `tme=1`, `tex0.tbp0=9936/9972/10008/10044`, `psm=0x14`, `tw=7`, `th=7`, `fbp=160`, `scissor=(0,0)-(639,479)` の textured sprite を繰り返し送出。0x2a4670 登録後も draw loop が継続している。
- `sub_002A2C80` の直接 target を抽出。結果は `scratch\r004_sub_2A2C80_targets.txt`。`0x29EA60`, `0x29EA50` は登録済み。生成コードでは `func_29EA60` の返り値を global `0x39249C` に保存し、`0x3924A0`, `0x3924A4`, `0x3924A8` を 0 にし、`gp-0x789C` / `gp-0x78AC` を更新する scene state setter 候補。
- `sub_0029EA50` / `sub_0029EA60` は dispatch target 0 件の global accessor。`func_29EA50` は `$a0` を `0x3924B0` へ保存、`func_29EA60` は `0x39249C` を読む。run58 の trace で `0x2A4670 -> 0x2A3930 -> 0x122CB0 -> 0x29EAF0 -> 0x29EA60` が観測され、scene state 参照が実際に走っている。
- `sub_0029EAF0` の直接 target を抽出。結果は `scratch\r004_sub_29EAF0_targets.txt`。`0x29EA60` は登録済み。生成コードでは `gp-0x78A0` の scene counter を減らし、`gp-0x78A4` を更新する state transition helper 候補。
- `sub_0029EAF0` の `0x29eb38` 付近は `func_29EA60()` の返り値を index にして `0x2F9140 + index*4` から handler pointer を load し `jalr` する scene handler table dispatch。run58 で target `0x29fe20` がここから選ばれた。次候補はこの table の他の handler 入口になる可能性がある。
- `docs\ai\tmp\r004_dump_scene_handler_table.py` で `0x2F9140` table 64 entry を dump。結果は `scratch\r004_scene_handler_table_2f9140.txt`。`docs\ai\tmp\r004_check_scene_handler_registration.py` で登録状況を確認。結果は `scratch\r004_scene_handler_table_registration.txt`。run59 で登録済みの `0x29FE20` 以外に、未登録候補として `0x29FDF0`, `0x2A0110`, `0x2A00A0`, `0x29FFB0`, `0x29FF90`, `0x29FF30`, `0x29FEA0`, `0x29FE00`, `0x29EC30`, `0x29FD90`, `0x29FBF0`, `0x29FBB0`, `0x29FAD0`, `0x29FAB0`, `0x29F5E0`, `0x29F5C0`, `0x29F580`, `0x29F280`, `0x29F250`, `0x29F230`, `0x29F210`, `0x29F1E0`, `0x29F160`, `0x29EDB0`, `0x29ED40`, `0x29ED10`, `0x29ECD0`, `0x29ECB0`, `0x29EC40` がある。
- `docs\ai\tmp\r004_prepare_scene_handler_snippets.py` で未登録 scene handler 候補の register slot、generated case、label 挿入位置を生成。結果は `scratch\r004_scene_handler_snippets.txt`。run59 以降の次入口登録候補として使う。
- `sub_0029EBD0` の直接 target を抽出。結果は `scratch\r004_sub_29EBD0_targets.txt`。21 unique target はすべて登録済み。この関数は scene handler table の一部入口を含む親関数で、`0x2A2D20`, `0x2A0BE0`, `0x2A2FD0`, `0x2A3020`, `0x2A2220`, `0x2A21D0`, `0x2A23C0`, `0x2A0CD0` などを呼ぶ。
- `sub_002A2D20`, `sub_002A0BE0`, `sub_002A2FD0` の直接 target を抽出。結果は `scratch\r004_sub_2A2D20_targets.txt`, `scratch\r004_sub_2A0BE0_targets.txt`, `scratch\r004_sub_2A2FD0_targets.txt`。`0x29E1E0`, `0x29E2F0`, `0x2A2C80` は登録済み。`sub_002A2FD0` は dispatch target 0 件の small helper 候補。
- `sub_002A05D0` の直接 target を抽出。結果は `scratch\r004_sub_2A05D0_targets.txt`。`0x29E2F0`, `0x2A2C80`, `0x29E850` は登録済み。scene handler table の `0x2A06A0` はこの関数内の alias 入口。
- run59 ビルド完了確認: `r004_gen_diag17_build` status `exit:0`, elapsed `21分1秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56311808`, LastWriteTime `2026/11/28 1:53:02`。run59 runner は `r004_gen_diag17_run59` pid `12752` で起動した。
- `sub_00122CB0` は dispatch target 0 件の object pointer calculator 候補。生成コードでは `$a0 * 0xB98 + 0x3199E0 + 0x14` を返し、run58 trace の `0x2A3930 -> 0x122CB0 -> 0x29EAF0` 経路で scene/request object base を計算している可能性が高い。
- run59 集計: `scratch\r004_gen_diag17_run59_summary.txt`。`max_tick=5880`, `dispatch_entries=64`, `scheduler_missing_targets=1`, R010 heap 成功。dispatch entry targets は run58 と同じで `0x2a4670` 50 件など。`0x29fe20` は `[r004:dispatch-entry]` として観測されなかったが、missing target が run58 の `pc=0x29fe20` から run59 の `pc=0x29fea0` へ進んだ。これは scheduler が registered `context.pc` を `dispatchGuestBranch` 経由でなく直接実行した可能性を示す。次 run では scheduler direct execution 診断 `[r004:scheduler-exec]` を追加する。
- run60 準備: scratch に `0x29fea0` 登録 `g_ps2RecompiledFunctionTable[425894] = sub_0029F7C0_0x29f7c0; // 0x29fea0`、generated `case 0x29fea0u: goto label_29fea0;`、`label_29fea0:` を追加。diagnostic 対象に `0x29fea0` を追加し、`EeScheduler.cpp` に `0x29fe20` / `0x29fea0` の scheduler direct execution 診断を追加。差分は `scratch\r004_gen_diag18_vendor.diff` と `scratch\r004_gen_diag18_generated.diff`。監視宣言は `scratch\r004_gen_diag18_run60.watch.json`。
- request handler callee disasm を `scratch\r004_request_handler_callees_disasm.txt` に保存。`func_120190` / `func_1201A0` / `func_145FC0` は global `0x30896C`, `0x308968`, `0x30BA34` を返す getter 候補。`func_25EDD0` は `func_25EE10` 経由で size 差分を算出する helper 候補。`func_25F230` は object magic `0x48584554`, flags, list を walk して link を更新する object graph helper 候補。
- request handler callee2 disasm を `scratch\r004_request_handler_callees2_disasm.txt` に保存。`func_11EB20` は `func_11A548` memcpy wrapper 候補。`func_25EE10` は `func_25EE70` 経由で object size/offset を算出する helper 候補。`func_263270` は global `0x314AE4` の DMA/request block に args を書き、busy bit `0x8000` を検査して submit する helper 候補。
- memcpy size helper disasm を `scratch\r004_memcpy_size_helpers_disasm.txt` に保存。`func_11A548` は 16 byte / 8 byte / byte 単位でコピーする memcpy 候補。`func_25EE70` は `func_25EF30` 経由で object size/offset を算出し、flag bit `0x8000` に応じて object `+4` offset を加える helper 候補。
- object size helper disasm を `scratch\r004_object_size_helper_disasm.txt` に保存。`func_25EF30` は `func_25EF60` の返り値に `0x18 + index*32` を加える object record size helper 候補。
- object record helper disasm を `scratch\r004_object_record_helper_disasm.txt` に保存。`func_25EF60` は object `+A` flag bit `0x8000` に応じて `+20` list から entry を選び、object base + entry offset で record pointer を返す helper 候補。
- dynamic entry 登録チェーンの方針を `docs/ai/decisions/2026-11-27-r004-dynamic-entry-registration-chain.md` に記録。
- `sub_00144CE0` / `sub_00144DF0` disasm を `scratch\r004_handler_targets_144DF0_144CE0_disasm.txt` に保存。`0x144d30` と `0x144e40` は request object の `+6`, `+C`, `+20`, `+1C`, `+4C` を読み、`func_147660`, `func_1B2550`, `func_144780`, `func_147D00`, `func_1467B0`, `func_145E10` を呼ぶ request handler 候補。entry 書き込み先がそれぞれ `+2C`, `+28` で異なる。
- handler first block callee disasm を `scratch\r004_handler_first_block_callees_disasm.txt` に保存。`func_138AC0` は object `+A` flag bit `0x8000` を検査し、`+C` count だけ `+10` list を walk して link を更新し、flag bit `0x8000` を set する list flush helper 候補。`func_280CE0` は object `+A` flag bit `0x4000` を set する helper 候補。
- remaining handler target disasm を `scratch\r004_handler_targets_remaining_disasm.txt` に保存。`0x144840`, `0x144930`, `0x144a00`, `0x144b10`, `0x144c20` は request object の `+6`, `+C`, `+20`, `+1C`, `+3C` / `+4C` を読み、`func_147660`, `func_1B2550`, `func_144780`, `func_1201A0`, `func_1467B0`, `func_145E10` を呼ぶ request handler 候補。`0x144840` 入口は `func_281710` 経由で object を取得し `func_146C30` を呼ぶ別 block も含む。
- handler first block callee2 disasm を `scratch\r004_handler_first_block_callees2_disasm.txt` に保存。`func_281710` は `gp-0x7A78 + 0x10` を返す object base getter 候補。`func_27F8E0` は `func_29D000`, `func_27F5B0`, `func_27F5A0`, `func_27F960`, `func_28FAA0` を呼ぶ request retry helper 候補。`func_25FF60` は `gp-0x7B3C` の 8 slot table から object buffer を確保/解放し、`func_11F210` と `func_11EB20` で copy する object buffer helper 候補。
- request retry helper disasm を `scratch\r004_request_retry_helpers_disasm.txt` に保存。`func_11EE00` は size に応じて `func_11EE50` / `func_11ECD0` を呼ぶ free helper 候補。`func_25FED0` は object `+A` flag bit `0x8000` を検査し、`+C` count だけ `+10` list を walk して `func_25FBE0` を呼ぶ list helper 候補。`func_27F960` は `func_27F580` wrapper 候補。`func_29D000` は `0x3645D0` の 36 entry descriptor table から id/status/handle を検索する helper 候補。
- request retry helper2 disasm を `scratch\r004_request_retry_helpers2_disasm.txt` に保存。`func_11ECD0` は `gp-0x7714` free list を walk して隣接 free block を結合する heap coalescing helper 候補。`func_11EE50` は `gp-0x7CF0` を decrement し、size に応じて `func_11F630` で free list から block を外す free helper 候補。`func_25FBE0` は object list entry を処理する helper 候補。
- object list helper disasm を `scratch\r004_object_list_helper_disasm.txt` に保存。`func_25FBE0` は list header `+8` を advance し、entry type に応じて `0x8000`, `0xF000`, `0xFFF` などの flag を set/clear する object list state helper 候補。request/DMA list の状態遷移に関わる可能性が高い。
- completion callback helper disasm を `scratch\r004_completion_callback_helpers_disasm.txt` に保存。`func_27F5A0` は `gp-0x7AA8 > 0` を返す flag getter 候補。`func_27F5B0` は `gp-0x7AA8` を 0 にし、`$a3 = 0x27F5D0` として `func_29C340` へ tail call する completion callback 登録候補。`func_27F5D0` は `gp-0x7AA8 = 1` を書く completion callback 候補。
- run57 用監視宣言 `scratch\r004_gen_diag15_run57.watch.json` を準備し、`0x1451b0` dispatch-entry pattern を追加済み。JSON parse OK。
- pump callback helper disasm を `scratch\r004_pump_callback_helpers_disasm.txt` に保存。`func_29C340` は request id `1..0x24` を `0x3645BC` descriptor table で検査し、`0x364A70 + gp-0x78D4*124` entry へ callback/args を登録し、`SignalSema` 相当 `func_102780` を呼ぶ completion callback 登録候補。KI-13 の pump 経路と一致。
- 次候補 `0x1451b0` の登録 snippet: `g_ps2RecompiledFunctionTable[70762] = sub_00145170_0x145170; // 0x1451b0`, `case 0x1451b0u: goto label_1451b0;`, `label_1451b0:`。挿入前後 case は `0x145198u` / `0x1451ecu`。
- 次候補 `0x1450b0` の登録 snippet: `g_ps2RecompiledFunctionTable[70698] = sub_00145060_0x145060; // 0x1450b0`, `case 0x1450b0u: goto label_1450b0;`, `label_1450b0:`。挿入前後 case は `0x145090u` / `0x1450d8u`。
- `func_29C4C0` は `0x364A70` 要求 entry を初期化し、`entry+0x30` に callback、`entry+0x34` に args を保存する helper 候補。`func_29D7B0` / `func_29D7D0` は pump thread loop と `WaitSema` / `SignalSema` / `sceSifDmaStat` 経由の callback 起動本体候補。
- wait vsync helper disasm を `scratch\r004_wait_vsync_helpers_disasm.txt` に保存。`func_28FAA0` は `$a0=0` で `func_100C10` へ tail jump する wrapper 候補。`func_100C10` は `func_100400`, `func_102BF0`, `func_102C80` を使い VSync bit を待つ wait helper 候補。
- 残 handler table target snippet 一覧: `0x144e40` slot `70542` / `sub_00144DF0_0x144df0`, `0x144d30` slot `70474` / `sub_00144CE0_0x144ce0`, `0x144c20` slot `70406` / `sub_00144BD0_0x144bd0`, `0x144b10` slot `70338` / `sub_00144AC0_0x144ac0`, `0x144a00` slot `70270` / `sub_001449C0_0x1449c0`, `0x144930` slot `70218` / `sub_001448E0_0x1448e0`, `0x144840` slot `70158` / `sub_001447F0_0x1447f0`。詳細 snippet は `scratch\r004_next_registration_snippets.txt`。
- request handler helper disasm を `scratch\r004_request_handler_helpers_disasm.txt` に保存。`func_145E60` は `gp-0x7C4C` getter、`func_145E90` は `gp-0x7C50` setter、`func_1CB270` は `gp-0x7E80` getter、`func_1CAC20` は `gp-0x7BC0` table から entry を選び `func_149FC0` へ tail call する helper 候補。
- request handler helper2 disasm を `scratch\r004_request_handler_helpers2_disasm.txt` に保存。`func_145E10` は request object の `+4`, `+6`, `+A`, `+C`, `+10`, `+14`, `+1C`, `+20` をコピーする helper 候補。`func_1467B0` は request slot を確保し `+8=9`, `+18`, `+24`, `+28`, `+2C` を書いて submit する候補。`func_147D00` は object `+4` に加算して `func_11F210` へ tail call する helper 候補。`func_1B2430` は object を alloc して `+14` を decrement する helper 候補。
- object alloc helper disasm を `scratch\r004_object_alloc_helpers_disasm.txt` に保存。`func_11F210` は `gp-0x7CE8`, `gp-0x7CF0`, `gp-0x7714`, `gp-0x7724` などの allocator state を使い、0x20 byte block を分割/連結する allocator 候補。`func_1B2550`, `func_1B22A0`, `func_1B2290` も object/request 確保系の helper 候補。
- allocator helper disasm を `scratch\r004_allocator_helpers_disasm.txt` に保存。`func_11F630` は doubly-linked list から node を unlink する helper 候補。`func_11F6A0` は node を list へ insert する helper 候補。`func_11F6E0` は size 0x20 で `func_11EB30` へ tail call する memset wrapper 候補。
- `func_1B2290` は global `0x30CCDC` を返す helper 候補、`func_1B22A0` は global `0x30CD4C` を返す helper 候補。`func_1B2550` は `func_1B2640` 経由で object table を検索し、id が範囲内なら entry `+0` / `+4` から object pointer を返す lookup 候補。
- object table lookup disasm を `scratch\r004_object_table_lookup_disasm.txt` に保存。`func_1B2640` は global `0x30CD6C` の table header から entry list を scan し、entry `+0` id 一致で entry `+4` object pointer を返す lookup 候補。entry stride は 16 byte。
- request object helper disasm を `scratch\r004_request_object_helpers_disasm.txt` に保存。`func_1B2490` / `func_1B24F0` は request object の `+20`, `+10`, `+8`, `+0`, `+4` から path/id を組み立て、`func_1B2730` / `func_1B27D0` を呼ぶ helper 候補。`func_1B2730` / `func_1B27D0` は address bytes から path を作って `func_11C330`, `func_1B2870` / `func_1B2900` を呼ぶ file/object lookup 候補。
- file lookup helper disasm を `scratch\r004_file_lookup_helpers_disasm.txt` に保存。`func_11C330` は `gp-0x7E38` を使い stack 上に file request 風の block を作って `func_11D000` を呼ぶ file open helper 候補。`func_1B2870` / `func_1B2900` は path を `func_11C330` で開き、entry `+C` を stride 8 で index する lookup 候補。`func_1B2AA0` / `func_1B2B10` は global `0x30CC60` / `0x30CCD0` の table から id lookup する helper 候補。
- file open helper disasm を `scratch\r004_file_open_helpers_disasm.txt` に保存。`func_11D000` は request block `+54` に `gp-0x7E38` を設定し、`func_118C38` 経由で `func_11D078` へ tail call する file open helper 候補。`func_1B2990` / `func_1B2A10` は global `0x30CCD8` / `0x30CD44` table から id を検索し、miss 時に path `0x2F2810` で `func_11C330` を呼ぶ lookup/open helper 候補。
- file open lower disasm を `scratch\r004_file_open_lower_disasm.txt` に保存。`func_118C38` は request block に mode/size/offset fields を書き、`func_118A50` を複数回呼ぶ file request setup 候補。`func_11D078` は large file open/read implementation 候補で、`func_119668`, `func_11E958`, `func_11CF50` などを使う。
- file request lower disasm を `scratch\r004_file_request_lower_disasm.txt` に保存。`func_118A50` は request block の mode/size/callback fields を初期化する setup 候補。`func_119668` は `gp-0x7E38` を `func_119630` へ渡す wrapper 候補。`func_11CF50` は stack 上に 0x400 byte request を作って `func_11D000` を呼ぶ read helper 候補。`func_11E958` は request flags を見て `func_118C38`, `func_118CB8`, `func_1196E0` を呼ぶ retry/submit helper 候補。
- file request lower2 disasm を `scratch\r004_file_request_lower2_disasm.txt` に保存。`func_118940` は request flags を見て `func_118C38` を呼び、request `+24` callback を `jalr` して read size を進める file read callback helper 候補。`func_119630`, `func_118CB8`, `func_1196E0` も file request retry/submit 系 helper 候補。
- file request lower3 disasm を `scratch\r004_file_request_lower3_disasm.txt` に保存。`func_118CB8` は `gp-0x7E28`, `gp-0x7A20`, `gp-0x7A18` などの allocator/list state を操作し、`func_11A7C0`, `func_118F98`, `func_11A818` を呼ぶ memory/list helper 候補。file request 経路の memory management 解析に有用。
- memory list helper disasm を `scratch\r004_memory_list_helpers_disasm.txt` に保存。`func_118F98` は `gp-0x7E28` list と `func_11C270` を使い 0x1000 単位で memory を拡張/解放する helper 候補。`func_11A7C0` / `func_11A818` は `gp-0x79D0`, `gp-0x79CC` を使い `func_103230`, `func_10C9A0`, `func_10C9F0` を呼ぶ lock/heap helper 候補。
- heap lock helper disasm を `scratch\r004_heap_lock_helpers_disasm.txt` に保存。`func_103230` は Status の interrupt bit を見る helper 候補。`func_10C9A0` は `di` で interrupt disable し、`func_10C9F0` は `ei` で interrupt enable する helper 候補。`func_11C270` は `0x39B09C` を経由して `func_102E60` を呼ぶ heap/file request helper 候補。
- heap syscall disasm を `scratch\r004_heap_syscall_disasm.txt` に保存。`func_102E60` は interrupt disable 中に global `0x2C4B0C` を読み、`func_102740` で heap top を進め、必要なら `func_1188A8` で error block を作り、`0x2C4B0C` を更新する sbrk/heap expand 候補。
- heap expand helper disasm を `scratch\r004_heap_expand_helpers_disasm.txt` に保存。`func_102740` は syscall `$v1=0x3E` / `$v1=0x3F` を呼ぶ heap syscall wrapper 候補。`func_1188A8` は `gp-0x7E38` の file system state から callback list を walk し、`gp-0x7E38+0x3C` callback を呼ぶ error/callback helper 候補。
- error callback disasm を `scratch\r004_error_callback_disasm.txt` に保存。`func_100218` は `func_10D058` へ tail call する wrapper 候補。
- error handler disasm を `scratch\r004_error_handler_disasm.txt` に保存。`func_10D058` は `func_10CF98` 経由で `func_102380` へ tail call する error handler 候補。別 block は path `0x2F15B0` で `func_10CE80` を呼び、global `0x2C4F58` を進めて `func_102B80` へ tail call する error/report helper 候補。
- error syscall helper disasm を `scratch\r004_error_syscall_helpers_disasm.txt` に保存。`func_10CE80` は global `0x2C4F58` の buffer に args を encode し、`func_10CE70`, `func_10CE30`, `func_11C768` を呼ぶ syscall arg pack helper 候補。`func_10CF98` は `func_10C400` wrapper と `func_10CE80` 経由で `func_1023B0` / `func_1023A0` を呼ぶ syscall dispatch helper 候補。
- syscall dispatch helper disasm を `scratch\r004_syscall_dispatch_helpers_disasm.txt` に保存。`func_1023B0` は syscall `$v1=0x7`〜`0xC` を呼ぶ wrapper group 候補。`func_102380`, `func_1023A0`, `func_102B80` はこの ELF 名では単独 dump できなかった。
- syscall arg helper disasm を `scratch\r004_syscall_arg_helpers_disasm.txt` に保存。`func_10CE30` は syscall `$v1=0x5A` Copy wrapper と byte copy helper の複合候補。`func_10CE70` は syscall `$v1=0x74` SetSyscall wrapper 候補。`func_11C768` は SIMD で NUL byte を探す strlen helper 候補。
- `func_10C400` は `sub_0010C400` 名では dump できなかった。`func_10CF98` の tail call 先として追跡対象。

### sub_002C5250 の osdsrc payload 対応（2026-11-26）

- public `osdsrc.c` の `_start(int syscall)` は `InitSystemConfig(&SystemConfiguration, 0x26)` を呼んだ後、`SyscallPatchData[]` 5 entries を scan する。syscall が `0xFFFFC402` なら `(function >> 2 & 0x03FFFFFF) | 0x0C000000` を返し、それ以外の一致では function pointer を返し、不一致では 0 を返す。
- 生成コード `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の `sub_002C5250` 入口 `0x2c5250` はこれと一致する。`0x2c5264` の `lui $a0, 0x8007` / delay slot `addiu $a0, 0x4700` で `$a0 = 0x80074700` を作り、`0x2c5268` の `jal func_0741E8` で `$a1 = 0x26` とともに呼ぶ。
- `func_0741E8` は生成コード内に呼び出しと `dispatchGuestBranch(... DirectCall, "JAL")` だけがあり、`sub_000741E8` / `func_0741e8` / `0x741e8u` の関数定義はない。public `_start` の `InitSystemConfig` 相当 candidate だが、exact address `0x741E8` の生成関数不在であり dynamic entry / external helper / patch loader target のいずれか未確定。
- 入口直後の table loop は `lui $v0, 0x8007` / `addiu $v1, 0x4780` で `0x80074780` を作り、`lw $v0, 0x0($v1)` で syscall field、`lw $v0, 0x4($v1)` で function field を読む。`sltiu $v0, $a0, 0x5` と `addiu $v1, $v1, 0x8` で 5 entries を stride 8 で scan する。
- `0xFFFFC402` sentinel は `lui $a1, 0xFFFF` / `ori $a1, 0xC402` で作られ、一致時は `srl $v0, 2`, `and $v0, $a2`, `or $v0, $a3` で `(function >> 2 & 0x03FFFFFF) | 0x0C000000` を生成する。これは JAL instruction encoding 候補。
- public `osdsrc.c` の table は `{__NR_SetOsdConfigParam, &SetOsdConfigParam}`, `{__NR_GetOsdConfigParam, &GetOsdConfigParam}`, `{__NR_SetOsdConfigParam2, &SetOsdConfigParam2}`, `{__NR_GetOsdConfigParam2, &GetOsdConfigParam2}`, `{0xFFFFC402, &ExecPS2Patch}` である。
- `sub_002C5250` switch label と public `osd.c` の対応候補:
  - `0x2c5250`: `_start` / syscall patch entry。
  - `0x2c52d4`: `GetOsdConfigParam`; `0x800747A8` の OSDConfig word から `$a0` の user buffer へ bitfield を書く。
  - `0x2c5388`: `SetOsdConfigParam`; `$a0` の user buffer から `0x800747A8` の OSDConfig word へ bitfield を書く。
  - `0x2c5438` / `0x2c5440`: `InitSystemConfig`; `*(vu32 *)0xbc0003c0` が非ゼロなら `0xbc000000 + addr + 0xF` から 0x26 bytes を `0x80074700` へ copy し、`EEGS >> 6 & 7 == 0` のとき `EEGS &= 0xFFFF02FFFFFFFFFF` する public 実装と一致候補。
  - `0x2c54f8`: `GetOsdConfigParam2`; `0x800747B0` 先頭 OSDConfig2 から user buffer へ byte copy し、`0x80074700` の EEGS を検査して return 値を作る候補。
  - `0x2c55ac` / `0x2c55b0`: `SetOsdConfigParam2`; user buffer から `0x800747B0` 先頭 OSDConfig2 へ byte copy する候補。
  - `0x2c5618`: `SoftPeripheralEEReset` candidate; `0x1000f000` へ `4` を書き、bit 4 を poll し、再度 `4` を書いた後 `0x80074760` などの function pointer を呼ぶ。
  - `0x2c56e8`: `ExecPS2Patch` candidate; frame `-0xB0` で callee-saved を保存し、`0x80074728` などの patch area pointer を経由して thread cancel / priority / terminate / delete / semaphore / pgif / SoftPeripheralEEReset 相当の function pointer を呼ぶ。
- public `ExecPS2.c` の `SoftPeripheralEEReset()` は `*(volatile unsigned int *)0x1000f000 = 4; while ((*... & 4) == 0); *(...)=4;` を行い、`p_InitializeGS`, `p_SetGSCrt`, `p_InitializeINTC`, `p_InitializeTIMER`, `p_ResetEE`, `p_InitializeFPU`, `p_InitializeScratchPad` を呼ぶ。`sub_002C5250` の `0x2c5618` 以降はこの INTC_STAT pattern と high-memory function pointer calls を共有するため `ExecPS2Patch` 候補として強い。
- public `libosd.c` / `libosd_full.c` は `Copy((unsigned int *)0x80074000, (unsigned int *)osdsrc, size_osdsrc)` して `setup(0x5B, 0x80074000)` 等を行い、`GetEntryAddress(syscall)` で syscall patch entry を解決する。したがって `sub_002C5250` が game ELF 内直接 caller を持たないことは、copied osdsrc payload の dynamic entry として自然。
- 現在の解釈更新: `sub_002C5250` は単なる patch-state helper ではなく、`_start`, OSD config helpers, `InitSystemConfig`, `ExecPS2Patch` candidate を同一 region に含む copied `osdsrc` payload candidate。初期化順序候補は `InitSystemConfig` -> `SyscallPatchData` table lookup -> OSDConfig/OSDConfig2 read/write -> ExecPS2Patch INTC_STAT reset/kernel init calls。
- 未確定: `func_0741E8` の exact identity、runtime `0x80074780` table の初期値、`0x80074760` / `0x80074764` / `0x8007474C` などの function pointer 初期値、`sub_002C5250` を呼ぶ loader/dynamic entry。runtime syscall override 反映は実装開始指示まで保留。

### ELF 内 osdsrc data table と func_0741E8 候補（2026-11-26）

- `docs\ai\tmp\hk_elf_2c5268.py` で `0x2c5268` の raw JAL を再計算した。raw `0x0c01d07a`, target index `0x01d07a`, absolute target `0x000741e8`。ELF の PT_LOAD は `vaddr=0x00100000` 以降であり、`0x741E8` は game ELF 内に存在しない。
- `docs\ai\tmp\hk_elf_741e8.py` でも `0x741E8` は PT_LOAD / allocated sections 外、raw little-endian match 0件。したがって `func_0741E8` は game ELF 内関数ではなく、実行時に別 base へ copy された payload 内関数候補。
- `sub_002C5250` 内の `InitSystemConfig` 候補 `0x2c5438` は `0x2c5250` からの offset `0x1e8`。`0x741E8 = 0x74000 + 0x1e8` であるため、`func_0741E8` は runtime copy base `0x74000` 上の `InitSystemConfig` 候補として整合する。
- `docs\ai\tmp\hk_elf_2c5970_data.py` で `0x2c5970`〜`0x2c5a0c` の word を dump した。`0x2c5978` 以降に public `ExecPS2.c` の static function pointer 群が現れる: `0x800125EC`, `0x800125F4`, `0x80004970`, `0x80004288`, `0x800021B0`, `0x80004E68`, `0x80003F00`, `0x80003E00`, `0x80017400`, `0x8000B8D0`, `0x8000B900`, `0x8000B7A8`, `0x8000B840`, `0x8000AD68`, `0x8000AA60`, `0x8000A060`, `0x80002A80`, `0x80002AC0`, `0x80005560`, `0x80012600`, `0x80012608`。
- `0x2c59d0` 以降に syscall/function pair table がある: `0x4a -> 0x80074138`, `0x4b -> 0x80074088`, `0x6e -> 0x80074350`, `0x6f -> 0x800742a8`, `0xFFFFC402 -> 0x80074498`。これは public `osdsrc.c` の `SyscallPatchData[]` が `0x80074000` copy 後の function address を持つ形と一致する。
- 同じ table の直後に `0x5a -> 0x10ccd0`, `0x5b -> 0x80074000`, `0xFFFFC402 -> 0x00000000` が続く。これは public `libosd.c` / `libosd_full.c` の `SyscallPatchEntries[]` 相当であり、`kCopy` 相当 `0x10ccd0`、patch copy destination `0x80074000`、setup syscall `0x5B` を含む。
- local label offset と table function address の対応候補:
  - `SetOsdConfigParam`: `0x2c5388` offset `0x138` -> `0x80074138`。
  - `GetOsdConfigParam`: `0x2c52d8` offset `0x88` -> `0x80074088`。
  - `SetOsdConfigParam2`: `0x2c55a0` offset `0x350` -> `0x80074350`。
  - `GetOsdConfigParam2`: `0x2c54f8` offset `0x2a8` -> `0x800742a8`。
  - `ExecPS2Patch`: `0x2c56e8` offset `0x498` -> `0x80074498`。
- 現在の解釈更新: `sub_002C5250` は単なる helper ではなく、game ELF 内に埋め込まれた `osdsrc` payload copy とその data table を含む。`func_0741E8` は game ELF 内ではなく、実行時 `0x74000` copy 上の `InitSystemConfig` 候補。runtime syscall override 反映は実装開始指示まで保留。

### libosd patch loader の静的確認（2026-11-26）

- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で startup chain を確認した。`0x1001e8` の `jal func_10CC58` が `sub_0010CC58` を呼び、`sub_0010CC58` は `sub_0010CA08`, `sub_0010CB48`, `sub_0010D138`, `sub_0010D2B0`, `sub_0010D4F0`, `sub_00103538` 経由で `sub_0010CD80` を呼ぶ。`sub_0010CD80` が libosd patch loader 候補。
- `sub_0010CD80` は `sub_0010CD18` を呼び、返り値が 0 なら patch をスキップする。返り値が非 0 の場合、`lui $v0, 0x2C` / `addiu $s0, $v0, 0x59F8` で `$s0 = 0x2C59F8` を作り、`0x2c59f8` 以降の libosd patch table を読む。
- `0x2c59f8` table は `0x5a`, `0x10ccd0`, `0x5b`, `0x80074000`, `0xffffc402`, `0x00000000` である。`sub_0010CD80` は `$a0 = [0x2c59f8] = 0x5a`, `$a1 = [0x2c59fc] = 0x10ccd0` として `sub_0010CCB0` を呼ぶ。`sub_0010CCB0` は `$v1 = 0x74` で syscall するため `setup(0x5a, 0x10ccd0)` 候補。
- 続いて `lui $a1, 0x2C` / `addiu $a1, 0x5250` で `$a1 = 0x2C5250`、`lui $a0, 0x8007` / delay slot `ori $a0, 0x4000` で `$a0 = 0x80074000`、`addiu $a2, 0x7A8` で `$a2 = 0x7A8` とし、`sub_0010CCC0` を呼ぶ。`sub_0010CCC0` は `$v1 = 0x5a` で syscall するため `Copy(0x80074000, 0x2C5250, 0x7A8)` 候補。
- `Copy` 相当 `sub_0010CCD0` は `$a2 >> 2` 語数で `lw $v1, 0($a1)` / `sw $v1, 0($a0)` / `$a1 += 4` / `$a0 += 4` を繰り返す word copy loop である。`0x2c5250 + 0x7a8 = 0x2c59f8` であり、copy 対象は `sub_002C5250` payload 本体そのもの。
- `sub_0010CD80` は copy 後に `sub_001029E0` を `$a0 = 0` と `$a0 = 2` で呼び、public info の `FlushCache(0)` / `FlushCache(2)` 相当 cache flush を行う。
- その後 `$a0 = [0x2c5a00] = 0x5b`, `$a1 = [0x2c5a04] = 0x80074000` として `sub_0010CCB0` を呼び、`setup(0x5b, 0x80074000)` 候補。さらに `$a0 = [0x2c5a08] = 0xffffc402` として `sub_0010CD08` を呼ぶ。`sub_0010CD08` は `$v1 = 0x5b` で syscall するため `GetEntryAddress(0xffffc402)` 候補。返り値 `$v0` を `$a1` に写し、`sub_0010CCB0` で `setup(0xffffc402, entry)` する。
- 現在の解釈更新: `sub_002C5250` は ELF 内 `0x2c5250` に埋め込まれた `osdsrc` payload であり、startup 側 `sub_0010CD80` が `setup(0x5a, kCopy)` -> `Copy(0x80074000, 0x2c5250, 0x7a8)` -> `FlushCache` -> `setup(0x5b, 0x80074000)` -> `GetEntryAddress(0xffffc402)` -> `setup(0xffffc402, entry)` を行う libosd patch loader として静的確認できた。
- `func_0741E8` の解釈は更新: payload 内 `InitSystemConfig` 候補 `0x2c5438` は copy 後 `0x800741e8` になるべきだが、PS2Recomp は original ELF address `0x2c5268` から J target を計算するため `0x000741e8` を生成する。`0x741E8` 実体不在は、embedded payload copy base を考慮していない静的解析の副作用として説明できる。runtime syscall override 反映は実装開始指示まで保留。
- `docs\ai\tmp\hk_elf_osdsrc_j_targets.py` で payload `0x2c5250`〜`0x2c59f8` の direct J/JAL を scan した。合格: `scratch\hk_elf_osdsrc_j_targets.txt` に direct J/JAL 2 件を保存。`0x2c5268` は original target `0x000741e8` / runtime target `0x800741e8` / local `0x2c5438`。`0x2c57f4` は original target `0x000743c8` / runtime target `0x800743c8` / local `0x2c5618`。失敗点: payload 内 indirect JALR target はこの scan では対象外。
- 現在の解釈更新: payload 内の direct J target は 2 件だけであり、`0x2c5438` (`InitSystemConfig` 候補) と `0x2c5618` (`SoftPeripheralEEReset` 候補) を指す copy-base 依存 target として確認できた。`func_0741E8` / `func_0743C8` の未定義は、embedded payload copy base `0x80074000` を PS2Recomp が静的解析で考慮しないために生じる候補として整理した。
- 方針記録: `docs\ai\decisions\2026-11-26-osdsrc-payload-copy-base-static-policy.md` に、payload copy base を考慮した docs/static 解析方針を決定として記録した。実装反映は保留。

### 0x80074780 syscall patch table 初期値の静的確認（2026-11-26）

- `docs\ai\tmp\hk_elf_osdsrc_patch_area_initial_values.py` で copy base `0x80074000` を用いて high-memory offset を original ELF address へ逆写像した。合格: `scratch\hk_elf_osdsrc_patch_area_initial_values.txt` に `0x80074700`〜`0x800747a8` の初期 word と syscall patch table 5 entries を保存。
- `0x80074780` table 初期値は `0x2c59d0` の static table から copy 後へ写像できる。entry0: syscall `0x4a` -> function `0x80074138`; entry1: `0x4b` -> `0x80074088`; entry2: `0x6e` -> `0x80074350`; entry3: `0x6f` -> `0x800742a8`; entry4: `0xffffc402` -> `0x80074498`。
- `sub_002C5250` の JALR 直前 high-memory load に対応する初期 function pointer 候補: `0x80074734` -> `0x80004288`, `0x8007473C` -> `0x80004E68`, `0x80074740` -> `0x80003F00`, `0x8007474C` -> `0x8000B8D0`, `0x80074750` -> `0x8000B900`, `0x80074754` -> `0x8000B7A8`, `0x80074758` -> `0x8000B840`, `0x8007475C` -> `0x8000AD68`, `0x80074760` -> `0x8000AA60`, `0x80074764` -> `0x8000A060`。
- 現在の解釈更新: `sub_002C5250` 内の indirect JALR は、runtime patch area 内の未初期化 pointer を参照するだけでなく、copy 後の payload data table 初期値を参照している可能性が高い。`0x80074780` table 初期値は静的に確定し、`0x80074734`〜`0x80074764` の function pointer 初期値候補も静的に列挙できた。runtime syscall override 反映は実装開始指示まで保留。

### sub_002C5250 indirect JALR dispatch の静的分類（2026-11-26）

- `scratch\hk_high_count_jalr_context.txt` と `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の surrounding code を確認し、`sub_002C5250` の warning 対象 JALR 17 件の直前 load を分類した。
- `SoftPeripheralEEReset` candidate 付近:
  - `0x2c566c`: `lw $v0, 0x4760($v1)` -> runtime `0x80074760` -> initial candidate `0x8000AA60`。
  - `0x2c5684`: `lw $v1, 0x4764($v0)` -> runtime `0x80074764` -> initial candidate `0x8000A060`。
  - `0x2c5694`: `lw $v1, 0x474C($v0)` -> runtime `0x8007474C` -> initial candidate `0x8000B8D0`。
  - `0x2c56a4`: `lw $v1, 0x4750($v0)` -> runtime `0x80074750` -> initial candidate `0x8000B900`。
  - `0x2c56b4`: `lw $v1, 0x475C($v0)` -> runtime `0x8007475C` -> initial candidate `0x8000AD68`。
  - `0x2c56c4`: `lw $v1, 0x4754($v0)` -> runtime `0x80074754` -> initial candidate `0x8000B7A8`。
  - `0x2c56d4`: `lw $v1, 0x4758($v0)` -> runtime `0x80074758` -> initial candidate `0x8000B840`。
- `ExecPS2Patch` candidate 付近:
  - `0x2c5750`: `lw $v0, 0x4730($v1)` -> runtime `0x80074730` -> initial candidate `0x80004970`。
  - `0x2c5764`: `lw $v0, 0x4734($v1)` -> runtime `0x80074734` -> initial candidate `0x80004288`。
  - `0x2c5798`: `lw $v0, 0x4740($s2)` -> runtime `0x80074740` -> initial candidate `0x80003F00`。
  - `0x2c57a8`: `lw $v0, 0x4744($s7)` -> runtime `0x80074744` -> initial candidate `0x80003E00`。
  - `0x2c57b4`: `lw $v0, 0x4740($s2)` -> runtime `0x80074740` -> initial candidate `0x80003F00`。
  - `0x2c57d4`: `lw $v0, 0x473C($v1)` -> runtime `0x8007473C` -> initial candidate `0x80004E68`。
  - `0x2c57e4`: `lw $v0, 0x4738($v1)` -> runtime `0x80074738` -> initial candidate `0x800021B0`。
  - `0x2c5820`: `lw $v0, 0x4770($s1)` -> runtime `0x80074770` -> initial candidate `0x80005560`。
  - `0x2c5880`: `lw $a2, 0x476C($v1)` -> runtime `0x8007476C` -> initial candidate `0x80002AC0`。
  - `0x2c5890`: `lw $v1, 0x4768($v0)` -> runtime `0x80074768` -> initial candidate `0x80002A80`。
- 現在の解釈更新: `sub_002C5250` の indirect JALR は、local jump table ではなく、copy 後 patch area 内の kernel function pointer table を参照する dispatch として分類できる。特に `SoftPeripheralEEReset` / `ExecPS2Patch` candidate 付近の JALR は、public `ExecPS2.c` の kernel init / reset function pointer 呼び出し列と構造が一致する。runtime syscall override 反映は実装開始指示まで保留。

### public ExecPS2.c kernel function pointer 名対応（2026-11-26）

- public `ExecPS2.c` の static pointer 定義と、copy 後 patch area 初期値を照合した。対応候補:
  - `0x80074728` -> `0x800125EC` = `p_ThreadID`
  - `0x8007472C` -> `0x800125F4` = `p_ThreadStatus`
  - `0x80074730` -> `0x80004970` = `p_CancelWakeupThread`
  - `0x80074734` -> `0x80004288` = `p_ChangeThreadPriority`
  - `0x80074738` -> `0x800021B0` = `p_InitPgifHandler2`
  - `0x8007473C` -> `0x80004E68` = `p_InitSemaphores`
  - `0x80074740` -> `0x80003F00` = `p_DeleteThread`
  - `0x80074744` -> `0x80003E00` = `p_TerminateThread`
  - `0x80074748` -> `0x80017400` = `p_TCBs`
  - `0x8007474C` -> `0x8000B8D0` = `p_InitializeINTC`
  - `0x80074750` -> `0x8000B900` = `p_InitializeTIMER`
  - `0x80074754` -> `0x8000B7A8` = `p_InitializeFPU`
  - `0x80074758` -> `0x8000B840` = `p_InitializeScratchPad`
  - `0x8007475C` -> `0x8000AD68` = `p_ResetEE`
  - `0x80074760` -> `0x8000AA60` = `p_InitializeGS`
  - `0x80074764` -> `0x8000A060` = `p_SetGSCrt`
  - `0x80074768` -> `0x80002A80` = `p_FlushDCache`
  - `0x8007476C` -> `0x80002AC0` = `p_FlushICache`
  - `0x80074770` -> `0x80005560` = `p_eestrcpy`
  - `0x80074778` -> `0x80012608` = `p_ArgsBuffer`
- `SoftPeripheralEEReset` candidate の JALR 列は public 呼び出し順と一致する: `p_InitializeGS` (`0x80074760`), `p_SetGSCrt` (`0x80074764`), `p_InitializeINTC` (`0x8007474C`), `p_InitializeTIMER` (`0x80074750`), `p_ResetEE` (`0x8007475C`), `p_InitializeFPU` (`0x80074754`), `p_InitializeScratchPad` (`0x80074758`)。
- `ExecPS2Patch` candidate の JALR 列も public 呼び出し順と一致する: `p_CancelWakeupThread` (`0x80074730`), `p_ChangeThreadPriority` (`0x80074734`), thread terminate/delete loop (`0x80074744`, `0x80074740`), `p_InitSemaphores` (`0x8007473C`), `p_InitPgifHandler2` (`0x80074738`), `SoftPeripheralEEReset` (`0x800741E8` local `0x2c5438`), `p_eestrcpy` (`0x80074770`), `p_FlushICache` (`0x8007476C`), `p_FlushDCache` (`0x80074768`)。
- 現在の解釈更新: `sub_002C5250` の high-count JALR は、単なる dynamic entry 未解決ではなく、public `ExecPS2.c` の kernel function pointer table を copy 後 patch area 経由で呼ぶ静的に説明可能な dispatch として分類できた。runtime syscall override 反映は実装開始指示まで保留。

### R004 docs/static blocker 整理（2026-11-26）

- 解消済み候補: `sub_002C5250` の `func_0741E8` 未解決、high-count JALR 未分類、`0x80074780` table 初期値不明は、embedded osdsrc payload copy base `0x80074000` と public `ExecPS2.c` / `osdsrc.c` 対応で docs/static 上では説明可能になった。
- 残る docs/static blocker: `sub_0011B860` の外部 indirect caller、`sub_00104548` の `0x1052B8` 以外の `$a0` 供給経路、syscall unresolved 5 値、`sub_0010CD18` の patch 必要判定条件、copy 後 patch area pointer の runtime 上書き有無。
- 残る L3 blocker: PCSX2 とのフレーム比較、CD invalid path の本来の意味、対戦 1 試合完走。これらは runtime 実測または実装開始指示が必要。
- 次優先: R004 の docs/static 側は主要 dynamic entry 候補を説明済みとして保留し、次は R006 asset dynamic entry / CD invalid path blocker 評価へ進む。runtime syscall override 反映は実装開始指示まで行わない。

### 本タイトル特有の不確実性（未実測）

- ArcSys 2D 格闘はスプライト大量描画・alpha 合成・演出多用 → GS 命令依存が高く、GS 性能が「very bad」とされる現状の runtime では L3 が最難関と予測（**未実測**）
- VU0/VU1 の使用量（キャラ描画・エフェクト）未知 → R003 の命令集計で確定

## Verification

- `docs\ai\tmp\elf_disasm.py` で Capstone による暫定命令集計を実施し、`scratch\elf_disasm_report.txt` に保存。合格: COP0/COP1/COP2/MMI 内訳を再集計済み。
- `cmake -S scratch/vendor/PS2Recomp -B scratch/build/PS2Recomp` 成功。合格: MSVC/Windows SDK 検出、raylib/imgui/SDL2/libdwarf 等の FetchContent 完了。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2_recomp` 成功。合格: `scratch\build\PS2Recomp\ps2xRecomp\Release\ps2_recomp.exe` 生成。
- `ps2_recomp.exe scratch/ps2recomp_hokuto.toml` 実行成功。合格: stdout を `scratch\ps2recomp_stdout.txt` に保存、report で decode failures `0`、Unhandled instructions `8015`。
- `docs\ai\tmp\ps2recomp_report_parse.py scratch/ps2recomp_stdout.txt scratch/ps2recomp_report_summary.txt` 実行成功。合格: unhandled 8219 行のイベントを opcode/category/function 別に集計。
- `ps2_recomp.exe scratch/ps2recomp_hokuto_skip.toml` 実行成功。合格: stdout を `scratch\ps2recomp_stdout_skip.txt` に保存、decode failures `0`、Unhandled instructions `1`、warnings `192`。
- `ps2_recomp.exe scratch/ps2recomp_hokuto_skip2.toml` 実行成功。合格: stdout を `scratch\ps2recomp_stdout_skip2.txt` に保存、decode failures `0`、Unhandled instructions `0`、warnings `192`、errors `0`。
- `output_worker_threads = 4` 版では combined output completion queue 内部エラー。詳細は `docs\ai\known-issues\KI-20261126-06-ps2recomp-output-worker-queue-error.md`。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2x_tests` は MSVC 互換パッチ適用後に成功。合格: `scratch\build\PS2Recomp\ps2xTest\Release\ps2x_tests.exe` 生成。詳細は `docs\ai\known-issues\KI-20261126-05-ps2recomp-tests-msvc-build-failure.md`。
- `docs\ai\tmp\ps2recomp_control_flow_parse.py` で `scratch\ps2recomp_stdout_skip2.txt` の control-flow warning を集計し、`scratch\ps2recomp_control_flow_summary.txt` に保存。合格: warnings `192`、unique functions `96`、promoted `42192`。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2_analyzer` 成功。合格: `scratch\build\PS2Recomp\ps2xAnalyzer\Release\ps2_analyzer.exe` 生成。
- `ps2_analyzer.exe scratch/extracted/SLPM_666.60 scratch/ps2recomp_analyzer.toml` 成功。合格: `scratch\ps2recomp_analyzer.toml` と `scratch\ps2recomp_analyzer_stdout.txt` を生成。SCE symbol match 423 件を `scratch\ps2_analyzer_stdout_summary.txt` に保存。
- `ps2_recomp.exe scratch/ps2recomp_analyzer_skip.toml` 成功。合格: `scratch\ps2recomp_stdout_analyzer_skip.txt` に decode failures `0`、Unhandled instructions `0`、Warnings `186`、Errors `0` を保存。
- `docs\ai\tmp\ps2recomp_control_flow_parse.py scratch/ps2recomp_stdout_analyzer_skip.txt scratch/ps2recomp_control_flow_summary_analyzer_skip.txt` 成功。合格: warnings `186`、promoted `41632`。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2_runtime` は MSVC 互換パッチ適用後に成功。合格: `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2_runtime.lib` 生成。詳細は `docs\ai\known-issues\KI-20261126-05-ps2recomp-tests-msvc-build-failure.md`。
- `ps2x_tests.exe` を cwd `scratch/vendor/PS2Recomp` で実行。合格: `scratch\ps2x_tests_vendor_cwd.txt` に Total Tests `523`、Passed `523`、Failed `0`。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner` は `/bigobj` 追加後に成功。合格: `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` 生成。
- `ps2EntryRunner.exe scratch/extracted/SLPM_666.60` を CD 風配置で実行。合格: `scratch\ps2EntryRunner_run2.txt` に ELF load、entry `0x100008` 実行、IOP module.pak 読み込み、GS 初期化、`\DATA\HK_I.IDX;1` 検索成功を保存。失敗点: `\DATA\....;1` で Unicode マッピングエラー。
- `ps2EntryRunner.exe` の CD パス hex log で失敗パスが `\DATA\` + `ff ff ff ff` + `;1` であることを確認。実験的に invalid 0xFF path を `\DATA\HK_B.BIN;1` へ置換したところ HK_B.BIN 検索に成功。
- IOP `cdvdman:84` は PS2SDK の `sceCdLayerSearchFile` として特定し、`scratch/vendor/PS2Recomp/ps2xIOP/src/emulator/imports/iop_cdvd.cpp` に host file search 用の case 84 を追加。再実行で unhandled import が解消。
- 追加パッチ後の `ps2EntryRunner.exe` 実行は tick 130 まで frame upload を継続。scheduler 診断追加後は main thread が `sub_0027F8E0` 末尾の `jr $ra` で保存 `$ra=0x182327c` へ分岐し、code region 外・guest memory 上は 0 の missing target を観測。詳細は `docs\ai\known-issues\KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`。
- `ps2EntryRunner.exe scratch/extracted/SLPM_666.60` を strict return diagnostics ON で実行。合格: `scratch\ps2EntryRunner_run22.txt` に callback set、saved-ra write、missing target を保存。失敗点: `branch_pc=0x28e514`、`ra=0x6`、`sp=0x1feffb0`。
- `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner` を callback stack 隔離実験版で再実行。合格: `scratch\build_ps2EntryRunner_callback_isolation.log` に `ps2EntryRunner.exe` 生成、成果物更新日時 `2026/11/26 13:21:08`、サイズ `56294912` bytes。`warning LNK4088` は継続。
- `ps2EntryRunner.exe scratch/extracted/SLPM_666.60` を `PS2X_CALLBACK_STACK_DIAG=1` で実行。合格: `scratch\ps2EntryRunner_run24_callback_isolation_diag.txt` に `EeScheduler:missing-target` 0 件、`run:tick` 182 件、最終確認 tick `10680` を保存。失敗点: `guest-branch:missing-target` 16 件が `Return target=0x0` で残る。
- `docs\ai\tmp\hk_make_jump_table_toml.py` で `scratch\ps2recomp_analyzer_jump_tables.toml` を生成。合格: `0x2F5200` の 52 entries を追加。
- `ps2_recomp.exe scratch/ps2recomp_analyzer_jump_tables.toml` 実行成功。合格: `scratch\ps2recomp_stdout_analyzer_jump_tables.txt` に decode failures `0`、Unhandled instructions `0`、Warnings `186`、Errors `0` を保存。失敗点: analyzer skip 版から warning/promoted 数が変化せず、`0x2F5200` 明示指定だけでは control-flow fallback を削減できなかった。
- `docs\ai\tmp\hk_parse_jump_warnings.py` で warning を集計。合格: `scratch\hk_jump_warnings_summary.txt` に 186 warning rows、93 unique functions、174 unique addresses を保存。
- `docs\ai\tmp\hk_classify_jump_warnings.py` で stdout warning を命令アドレスとして再解析し、生成コード comment と照合。合格: `scratch\hk_jump_warning_classification.txt` に `UNIQUE_FUNCTIONS=93`, `UNIQUE_INDIRECT_JUMP_ADDRESSES=174`, `MATCHED_GENERATED_COMMENTS=174`, `jalr=173`, `jr=1` を保存。失敗点: warning 後続アドレス列は target 候補ではなく warning 対象命令アドレスであるため、旧 summary の `targets=` 表記は誤解を招く。
- `docs\ai\tmp\hk_jump_table_2ee510.py` で `sub_00104548` の `JR` table base `0x2EE510` を ELF から dump。合格: `scratch\hk_jump_table_2ee510.txt` に 89 entries と全 target が `sub_00104548` 内であることを保存。
- `docs\ai\tmp\hk_make_jump_table_toml2.py` で `0x2EE510` を追加した `scratch\ps2recomp_analyzer_jump_tables2.toml` を生成し、`ps2_recomp.exe` を再実行。合格: `scratch\ps2recomp_stdout_analyzer_jump_tables2.txt` に decode failures `0`、Unhandled instructions `0`、Warnings `186`、Errors `0` を保存。失敗点: warning/promoted 数は変化せず、`sub_00104548` の warning は `JR` だけでなく多数の `JALR $v1` を含む。
- `docs\ai\tmp\hk_high_count_jalr_context.py` で `sub_0011B860` / `sub_002C5250` の warning 対象命令アドレスと生成コード直前命令を抽出。合格: `scratch\hk_high_count_jalr_context.txt` に `sub_0011B860` の `jalr $s7` 群と `sub_002C5250` の `lw $v0/$v1, 0x47xx(...)` 後に `jalr` する pattern を保存。
- `docs\ai\tmp\hk_sub_0011B860_s7_writes.py` で `sub_0011B860` 内の `$s7` 書き込みを抽出。合格: `scratch\hk_sub_0011B860_s7_writes.txt` に `daddu $s7, $a3, $zero` と `ld $s7, 0x98($sp)` を保存。失敗点: caller 側の function pointer 候補は未特定。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `lui $v0/$v1/$s2, 0x8007` と `0x4734`〜`0x47A8` offset load/store を grep。合格: `sub_002C5250` 内で `0x80074734`〜`0x800747A8` 付近を参照する pattern を確認。public info: `https://www.psx-place.com/threads/known-playstation-2-kernel-patch-locations.14187` の `0x80074000-0x800747A8 libosd` と一致。失敗点: 個別 syscall patch entry との対応は未特定。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `0x11B860u` / `0x2920a0u` を grep。合格: `0x292038` の direct call で `$a3 = 0x2920A0` が渡され、`sub_002920A0_0x2920a0` が存在することを確認。失敗点: `sub_0011B860` の全 caller は未特定。
- `docs\ai\tmp\hk_sub_002C5250_high_loads.py` で `sub_002C5250` 内の high-memory load/store を抽出。合格: `scratch\hk_sub_002C5250_high_loads.txt` に `0x4700`〜`0x47A8` の 45 件を保存。失敗点: 各 offset の syscall patch entry 名は未特定。
- `docs\ai\tmp\hk_sub_0011B860_stack_98_writes.py` で `sub_0011B860` 内の `0x98($sp)` 参照を抽出。合格: `scratch\hk_sub_0011B860_stack_98_writes.txt` に `sd $s7, 0x98($sp)` と `ld $s7, 0x98($sp)` の 2 件だけを確認。失敗点: 外部 caller による stack 供給経路は存在せず、callee-saved spill/reload と判断。
- public info 確認: `https://www.psx-place.com/threads/known-playstation-2-kernel-patch-locations.14187`, `https://ps2dev.github.io/ps2sdk/syscallnr_8h_source.html`, `https://ps2dev.github.io/ps2sdk/osd__config_8h_source.html`。合格: libosd patch の OSD config syscall 置換と syscall numbers を確認。失敗点: `sub_002C5250` の個別 syscall 対応は未確定。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `func_11B860` を grep。合格: `0x11bf14` の recursive call で `$a3 = $s7` を渡すことを確認。失敗点: recursive 以外の caller 候補は未特定。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の `sub_002C5250` 内 `0x800747A8` bitfield 更新を `ConfigParam` bitfield と照合。合格: `0x1`, `0x6`, `0x8`, `0x10`, `0x1FE0`, `0xE000`, offset `0x2` halfword copy を確認。失敗点: syscall override への反映は未実施。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `0x11B860u` / `0x11b860u` を検索。合格: recursive 以外の direct caller は `0x292038` の 1 件だけと確認。失敗点: indirect call 経由の dynamic caller は静的検索では特定できず。
- `docs\ai\tmp\hk_sub_00104548_stack_44.py` で `sub_00104548` 内の `0x44($sp)` 参照を抽出。合格: `scratch\hk_sub_00104548_stack_44.txt` に `sw $a0, 0x44($sp)` 相当の write 1 件と read 24 件を保存。失敗点: 関数内には別の write はない。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `jal func_104548` を検索。合格: direct call は `sub_00105308` 内 4 件と `sub_00105448` 内 2 件だけと確認。失敗点: indirect call 経由の caller は検索対象外。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の `sub_00105448` 入口を確認。合格: `sub_0010C9A0` 呼び出し後に `$a0 = 0x1052B8`, `$a1 = $sp`, `$a2 = 0xFFFFFFFF`, `$a3 = caller $a0` として `sub_00104548` を呼ぶことを確認。失敗点: 外部 indirect caller が別の `$a0` を渡す可能性は未排除。
- `docs\ai\tmp\hk_sub_00104548_syscall_constants.py` で `sub_00104548` 内の `addiu $a2, $zero, ...` と `jalr $v1` を対応抽出。合格: `scratch\hk_sub_00104548_syscall_constants.txt` に `0x28`, `0x6`, `0x75`, `0x29`, `0x30`, `0x20` を保存。失敗点: 全 JALR -site の syscall 名対応は public info 範囲でのみ確認。
- public info 確認: `https://ps2dev.github.io/ps2sdk/syscallnr_8h_source.html`。合格: `0x20=CreateThread`, `0x28=EnableDispatchThread`, `0x29=ChangeThreadPriority`, `0x30=ReferThreadStatus`, `0x6=__LoadExecPS2`, `0x75=__print` を確認。失敗点: `sub_00104548` の関数意味は syscall queue helper 候補であり最終確定ではない。
- `docs\ai\tmp\hk_sub_002C5250_high_refs.py` で `sub_002C5250` 内の high-memory reference を抽出。合格: `scratch\hk_sub_002C5250_high_refs.txt` に `0x80074000`, `0x80074088`, `0x80074138`, `0x800742A8`, `0x80074350`, `0x80074498`, `0x80074760`, `0x80074764`, `0x800747B0` 関連を保存。失敗点: 各 offset の意味は未確定。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の `sub_002C5250` 内 `0x1000f000` 参照を確認。合格: `sw 4` 相当の store と bit 4 polling を確認。public info: `https://israpps.github.io/ps2tek/PS2/IO_Maps.html` で `1000F000h INTC_STAT` を確認。失敗点: interrupt bit 4 のゲーム内意味は未確定。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `sub_002C5250` / `func_0741E8` / `0x741E8u` を grep。合格: `sub_002C5250` 定義 line 2281551、`jal func_0741E8` line 2282085、`ctx->pc = 0x741E8u` line 2282105、`dispatchGuestBranch(... DirectCall, "JAL")` line 2282106 を確認。失敗点: `0x741E8` の generated function definition は 0件。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `label_2c52d4`, `label_2c5388`, `label_2c5438`, `label_2c5440`, `label_2c54f8`, `label_2c55ac`, `label_2c55b0`, `label_2c5618` を grep。合格: switch label lines 2281592, 2281637, 2281681, 2281683, 2281729, 2281774, 2281775, 2281801 と label definitions lines 2282317, 2282521, 2282721, 2282729, 2282984, 2283343, 2283345, 2283566 を確認。失敗点: 各 label の public syscall 名対応は候補であり runtime 実証ではない。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で exact hex `0x80074780`, `0x80074700`, `0x800747A8`, `0x800747B0` を grep。合格: 直接 literal は見つからないが、`lui 0x8007` + `addiu 0x4780/0x4700/0x47A8/0x47B0` pattern で同じ high-memory addresses を参照していることを確認。失敗点: runtime table 初期値は静的 literal から取得できない。
- public info 確認: `https://ps2dev.github.io/ps2sdk/osdsrc_8c_source.html`, `https://ps2dev.github.io/ps2sdk/osd_8c_source.html`, `https://ps2dev.github.io/ps2sdk/osd_8h_source.html`, `https://ps2dev.github.io/ps2sdk/_exec_p_s2_8c_source.html`, `https://ps2dev.github.io/ps2sdk/_exec_p_s2_8h_source.html`, `https://ps2dev.github.io/ps2sdk/libosd_8c_source.html`, `https://ps2dev.github.io/ps2sdk/libosd__full_8c_source.html`。合格: `_start`, `SyscallPatchData[]`, `InitSystemConfig`, `SetOsdConfigParam`, `GetOsdConfigParam`, `SetOsdConfigParam2`, `GetOsdConfigParam2`, `ExecPS2Patch`, `SoftPeripheralEEReset`, `Copy(osdsrc, 0x80074000)` を確認。失敗点: 本タイトル ELF 内の `func_0741E8` exact identity は未確定。
- `docs\ai\tmp\hk_elf_2c5268.py` で `0x2c5268` raw JAL を再計算。合格: raw `0x0c01d07a`, target index `0x01d07a`, absolute target `0x000741e8` を `scratch\hk_elf_2c5268.txt` に保存。失敗点: `0x741E8` は ELF PT_LOAD 外。
- `docs\ai\tmp\hk_elf_741e8.py` で ELF program headers / sections と raw target を検索。合格: `scratch\hk_elf_741e8.txt` に `target not found in PT_LOAD or allocated sections`, `raw_le_target_matches=0` を保存。失敗点: `0x741E8` の ELF 内 code/data は存在しない。
- `docs\ai\tmp\hk_elf_2c5970_data.py` で `0x2c5970`〜`0x2c5a0c` の word を dump。合格: `scratch\hk_elf_2c5970_data.txt` に public `ExecPS2.c` static pointer 群と syscall/function pair table を保存。失敗点: runtime copy base `0x74000` / `0x80074000` の loader 経路は未確認。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` で `func_10CC58`, `func_10CD80`, `func_10CCB0`, `func_10CCC0`, `func_10CCD0`, `func_10CD08` を grep。合格: startup `0x1001e8` -> `sub_0010CC58` -> `sub_0010CD80`、`sub_0010CCB0` syscall `0x74`、`sub_0010CCC0` syscall `0x5a`、`sub_0010CD08` syscall `0x5b`、`sub_0010CCD0` word copy loop を確認。失敗点: runtime 実行ログではなく静的生成コード上の確認。
- `scratch\ps2recomp_out_analyzer_jump_tables\ps2_recompiled_functions.cpp` の `sub_0010CD80` を確認。合格: `$s0 = 0x2C59F8`、`setup(0x5a, 0x10ccd0)`、`Copy(0x80074000, 0x2C5250, 0x7A8)`、`FlushCache(0/2)`、`setup(0x5b, 0x80074000)`、`GetEntryAddress(0xffffc402)`、`setup(0xffffc402, entry)` の候補列を確認。失敗点: `sub_0010CD18` の patch 必要判定条件は public `PatchIsNeeded()` 相当として未確定。
- `docs\ai\tmp\hk_elf_osdsrc_j_targets.py` で payload 内 direct J/JAL を scan。合格: `scratch\hk_elf_osdsrc_j_targets.txt` に 2 件を保存し、`0x2c5268` -> runtime `0x800741e8` / local `0x2c5438`、`0x2c57f4` -> runtime `0x800743c8` / local `0x2c5618` を確認。失敗点: indirect JALR target は対象外。
- `docs\ai\tmp\hk_elf_osdsrc_patch_area_initial_values.py` で high-memory offset を original ELF data へ逆写像。合格: `scratch\hk_elf_osdsrc_patch_area_initial_values.txt` に `0x80074780` syscall patch table 5 entries と `0x80074734`〜`0x80074764` function pointer 初期値候補を保存。失敗点: これらが実行時に後から上書きされないかは runtime 実測ではない。
- `scratch\hk_high_count_jalr_context.txt` と generated code surrounding code で `sub_002C5250` の JALR 17 件の直前 load を確認。合格: 全 JALR が `0x80074730`〜`0x80074770` 付近の high-memory function pointer load 由来であることを docs に表で記録。失敗点: 各 kernel function pointer の public 名対応は未確定。
- public `https://ps2dev.github.io/ps2sdk/_exec_p_s2_8c_source.html` を full content で確認。合格: `p_ThreadID`, `p_ThreadStatus`, `p_CancelWakeupThread`, `p_ChangeThreadPriority`, `p_InitPgifHandler2`, `p_InitSemaphores`, `p_DeleteThread`, `p_TerminateThread`, `p_TCBs`, `p_InitializeINTC`, `p_InitializeTIMER`, `p_InitializeFPU`, `p_InitializeScratchPad`, `p_ResetEE`, `p_InitializeGS`, `p_SetGSCrt`, `p_FlushDCache`, `p_FlushICache`, `p_eestrcpy`, `p_ArgsBuffer` の kernel address を確認し、patch area 初期値と名対応表を作成。失敗点: 本タイトル runtime でこれらの pointer が上書きされないかは未実測。
- `python tools\analysis\r006_callers.py func_104548` を実行。合格: `scratch\r006_callers.txt` に direct caller 6 件を保存。内訳は `sub_00105308` 内 4 件、`sub_00105448` 内 1 件、`sub_001054C8` 内 1 件。失敗点: indirect call 経由の caller は検索対象外。
- `python tools\analysis\r006_dump_func_disasm.py sub_00105308 sub_00105448 sub_001054C8` を実行。合格: `scratch\r006_dump_func_disasm.txt` に `sub_00105308` の `$a0` 固定 helper 供給、`sub_00105448` の `$a0 = 0x1052B8`、`sub_001054C8` の `$a0 = 0x1052E0` を保存。失敗点: 外部 indirect caller は未特定。
- `python tools\analysis\r006_dump_func_disasm.py sub_00105260 sub_001052B8 sub_001052E0` を実行。合格: `scratch\r006_dump_func_disasm.txt` に queue writer / syscall queue helper / syscall helper の命令列を保存。失敗点: helper の正式名は未確定。
- `python tools\analysis\r006_dump_func_disasm.py sub_001041F8 sub_001042A8 sub_001041C0 sub_00103C50 sub_00102B90` を実行。合格: `scratch\r006_dump_func_disasm.txt` に syscall queue / flush / syscall byte write 候補の命令列を保存。失敗点: `func_102B90` の syscall 番号供給経路は未確定。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x104548 --out scratch\hk_elf_104548_refs.txt` を実行。合格: `refs to 0x00104548: count=0` を保存。失敗点: ELF data pointer 不在は runtime indirect caller の不在を意味しない。
- `python tools\analysis\r006_callers.py func_292038` を実行。合格: direct caller 0 件を確認。失敗点: `0x292038` は独立関数ではなく `sub_00291F90` 内命令アドレスである。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x292038 --out scratch\hk_elf_292038_refs.txt` を実行。合格: `refs to 0x00292038: count=0` を保存。失敗点: data pointer 不在は indirect call 不在を意味しない。
- `python tools\analysis\r006_callers.py func_291F90` と `python tools\analysis\r006_callers.py func_1234D0` を実行。合格: `scratch\r006_callers.txt` に direct chain `0x100008 -> sub_001234D0 -> sub_00291F90` を保存。失敗点: `$a1` count 供給元は未特定。
- `python tools\analysis\r006_dump_func_disasm.py sub_00291F90 sub_002920A0 sub_0011B860` を実行。合格: `scratch\r006_dump_func_disasm.txt` に `sub_00291F90` の `0x317000` / `0x2920A0` / element size 8 供給、`sub_002920A0` の comparator 命令列、`sub_0011B860` の alignment / count / swap / `jalr $s7` 命令列を保存。失敗点: `sub_0011B860` の正式名と `0x317000` table の実行時内容は未確定。
- `python tools\analysis\r006_dump_func_disasm.py sub_00291F90 sub_002920F0 sub_00292DA0 sub_002661F0 sub_00291E80` を実行。合格: `scratch\r006_dump_func_disasm.txt` に `$a1 = lw $a1, -0x7960($gp)`、counter reset、counter increment、`0x317000 + count*8` 書込、`0x31AE80 + count*16` payload 書込、sort 後 entry 処理を保存。失敗点: 実行時 table 内容と最大 entry 数は未確定。
- `python tools\analysis\r006_callers.py func_292DA0 func_2661F0 func_152F30` を実行。合格: `scratch\r006_callers.txt` に `sub_00152F30 -> sub_002661F0 -> sub_00292DA0` の direct chain を保存。失敗点: `sub_00152F30` の上位 caller とゲーム状態は未特定。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x2F86A0 --out scratch\hk_elf_2f86a0_refs.txt` を実行。合格: `refs to 0x002f86a0: count=1` を保存。失敗点: data pointer 1 件の意味と初期値は未確定。
- `0x317000` / `0x31AE80` の address gap と `sub_00291F90` の `slti $v0, $a1, 0x7D0` を照合。合格: `0x31AE80 - 0x317000 = 0x3E80 = 16000` bytes、entry size 8 で最大 2000 entries、cap `0x7D0` と一致。失敗点: 実行時に 2000 まで埋まるかは未観測。
- `python tools\analysis\r006_callers.py func_281D10` を実行。合格: `scratch\r006_callers.txt` に direct caller 28 件を保存。失敗点: 上位 entry 供給元は dynamic dispatch 候補で未特定。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x281D10 --out scratch\hk_elf_281d10_refs.txt` と `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x150000 --out scratch\hk_elf_150000_refs.txt` を実行。合格: `0x281D10` refs `count=0`、`0x150000` refs `count=102` だがすべて unaligned。失敗点: aligned data pointer 不在は dynamic dispatch 不在を意味しない。
- `python tools\analysis\r006_dump_func_disasm.py sub_00242E80 sub_001330A0 sub_0013F940 sub_001342D0 sub_00137000 sub_00270A50` を実行。合格: `scratch\r006_dump_func_disasm.txt` に object field `+0x64` / `+0x5C` / `+0x44` 経由 JALR、`sub_00270A50` の `$s6 = $a2`、caller 供給 handler address `0x27140` / `0x27350` / `0x271C0` / `0x27360` / `0x27320` / `0x27330` を保存。失敗点: object field 初期化元と table dispatch 内容は未特定。
- `python tools\analysis\r006_dump_func_disasm.py sub_00123A30 sub_0012FEA0` を実行。合格: `scratch\r006_dump_func_disasm.txt` に `sub_00123A30` の `lw $s0, -0x7CC4($gp)` / `lw $v0, 0x0($s0)` / `jalr $v0` / `lw $a0, 0x4($s0)` task dispatch と、`sub_0012FEA0` の object field `+0x00` / `+0x04` / `+0x08` / `+0x0C` 初期化を保存。失敗点: task enqueue 元は未特定。
- `python tools\analysis\r006_callers.py func_123A30 func_12FEA0` を実行。合格: `scratch\r006_callers.txt` に `sub_00123020`, `sub_001234D0`, `sub_00288B70` の dispatcher 呼び出しと `sub_0012F1D0 -> sub_0012FEA0` を保存。失敗点: `sub_0012FEA0` が task queue enqueue かどうかは未確定。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x2F833C --out scratch\hk_elf_2f833c_refs.txt` を実行。合格: `refs to 0x002f833c: count=0` を保存。失敗点: static data pointer 不在は runtime queue head であることを静的に確定する証拠ではない。
- `python tools\analysis\r006\function_callees.py --addr 0x12FEA0 --out scratch\r006_12fea0.txt` と `python tools\analysis\r006\function_callees.py --addr 0x12F1D0 --out scratch\r006_12f1d0.txt` を実行。合格: `sub_0012FEA0` の callee が `func_1CE2D0` / `func_1CEDC0`、`sub_0012F1D0` の callee に `func_12FEA0` / `func_1CEDC0` / `func_1CE2D0` があることを保存。失敗点: task queue enqueue 経路は未確定。
- `python tools\analysis\r006_callers.py func_123FD0 func_124090 func_123710` を実行。合格: `func_123710` が `0x150000` 番地群を含む多数の caller から呼ばれること、`func_123FD0` / `func_124090` が pool/list 候補であることを保存。失敗点: `gp-0x7CC4` / `gp-0x7CC0` への enqueue direct store は未特定。
- `python tools\analysis\r006\hk_elf_ref_lookup.py --vaddr 0x2FC3AC --out scratch\hk_elf_gp_2fc3ac_refs.txt`、`--vaddr 0x2FC3B0 --out scratch\hk_elf_gp_2fc3b0_refs.txt`、`--vaddr 0x2FC710 --out scratch\hk_elf_gp_2fc710_refs.txt` を実行。合格: 実測 gp `0x304070` 基準の gp 相対 global に対する aligned pointer 参照が 0 件であることを保存。失敗点: runtime での dynamic write 有無は未確認。
- `python tools\analysis\r006_dump_func_disasm.py sub_00123020 sub_001234D0 sub_00288B70` を実行。合格: dispatcher caller 3 件に `gp-0x7CC4` / `gp-0x7CC0` direct store がないことを確認。失敗点: caller が task queue を設定する間接経路は未特定。
- `scratch\ps2recomp_out_analyzer_jump_tables2\ps2_recompiled_functions.cpp` line 391836〜391929 を targeted read。合格: `sub_001500A0` が `func_123710` 返り値を object `+0xE0` へ保存し、task-like record field を初期化していることを確認。失敗点: `gp-0x7CC4` / `gp-0x7CC0` への enqueue direct store は未特定。
- runtime task queue watch run39: `scratch\r004_task_watch_run39.log`。合格: `0x2FC3AC` / `0x2FC3B0` への初期 zero write と `sub_00123B00` 候補の clear write を観測。失敗点: tick 1920 まで non-zero task head/tail write は未観測。実験用 header 変更は revert 済み、baseline executable 復元済み。
- `scratch\ps2recomp_out_analyzer_jump_tables2\ps2_recompiled_functions.cpp` line 1687040〜1687119 を targeted read。合格: `sub_00253F90` 候補が object type `+0x4 == 0xB` のとき新 object `+0x64` へ source object を保存することを確認。失敗点: consumer 側 `sub_00242E80` / `sub_00137000` との object 型対応は未確定。
- 未実施: PCSX2 との L3 比較、callback invocation queue から `sub_00297FE0` へ入る直接ログ取得、残存 `Return target=0x0` の本来 return target 特定、invalid 0xFF path の本来の意味確定。

## run81 監視効率化失敗と正常監視復帰（2026-11-28）

- ユーザー指示: ランナー監視の効率化は失敗。監視方式自体は以前の正常時から変更しない。
- 失敗した追加方式:
  - `docs\ai\tmp\monitor_r004_runner.py` による sidecar status file 監視。
  - `PS2X_RUNNER_STATUS_FILE` / `PS2X_RUNNER_METRICS` による runner 内 sidecar/metrics 出力。
  - `[r004:metrics]` を logs に残しつつ watch pattern から外す方式。
- 復帰した正常方式: 恒久 rule `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md` どおり、`background_build.ps1 start` と `<slug>.watch.json` によるプラグイン通知だけを使う。`schedule_wakeup` や独自 Python watcher は継続監視に使わない。
- run81 停止: `background_build.ps1 stop r004_gen_diag39_run81_metrics` で pid `13276` を停止。独自 monitor pid `304` は停止済み。run81 baseline exe は `scratch\r004_gen_diag39_run81_metrics_baseline.ps2EntryRunner.exe` に保全。
- run81 後から届いた保留通知: `progress-stalled` が progress `1026` と `7916`、pattern-matched が `scheduler-missing-target` で `thread=1 entry=0x100008 pc=0x1433e0 branch_pc=0x143208 ra=0x143210`。status TSV は tick `18000`, `pc=0x1433e0`, `black=5257` を示していた。
- scratch source 復帰: `ps2_runtime.cpp` から `<fstream>`、`PS2X_RUNNER_METRICS`、`PS2X_RUNNER_STATUS_FILE`、global `g_r004BlackFrames` 群、`[r004:metrics]`、sidecar file write を削除し、`[r004:request-state]` を `PS2X_CALLBACK_STACK_DIAG` gate 下の run80 型へ戻した。dynamic entry diagnostic target として `0x1433e0` を dispatch-entry / dispatch-tick / scheduler-exec / request-state 対象へ追加。
- run82 準備: 新 missing target `0x1433e0` は `sub_001433A0_0x1433a0` 内 `0x1433e0` block 入口。`g_ps2RecompiledFunctionTable[68854] = sub_001433A0_0x1433a0; // 0x1433e0`、generated `case 0x1433e0u: goto label_1433e0;`、`label_1433e0:` を追加。差分は `scratch\r004_gen_diag40_vendor.diff` と `scratch\r004_gen_diag40_generated.diff`。監視宣言は `scratch\r004_gen_diag40_run82_1433e0.watch.json` で JSON parse OK。
- run82 build: `r004_gen_diag40_build` pid `15576`、log `scratch\r004_gen_diag40_build.log`、status `scratch\r004_gen_diag40_build.status`。split incremental build として実行中。完了後は runner を `r004_gen_diag40_run82_1433e0` として `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` で起動し、sidecar 無しで watch JSON による正常監視に戻す。
- `sub_001433A0_0x1433a0` の dispatch targets 抽出: `scratch\r004_sub_1433A0_targets.txt`。`0x1201a0`, `0x25ff60`, `0x147660`, `0x147e10`, `0x1b2550`, `0x1b1c50`, `0x143480` の 7 unique target はすべて register 済み。
- `sub_001430B0` 内の `0x143208` indirect call 前にある handler table base `0x2C92F0` を dump。結果は `scratch\r004_handler_table_2c92f0.txt`。非 zero handler 13 件は `0x1443b0`, `0x143e10`, `0x143c60`, `0x143a00`, `0x143960`, `0x143860`, `0x143780`, `0x1436a0`, `0x1435c0`, `0x1434d0`, `0x1433e0`, `0x143300`, `0x143260` で、run82 時点で register 済み。
- `r004_gen_diag40_build` 初回失敗原因: 停止済みのはずの run81 runner の child `ps2EntryRunner.exe` pid `4960` が生存し、link 出力ファイルを lock していた。build log 末尾は `LNK1104: ... ps2EntryRunner.exe を開くことができません`。source compile 自体は `EeScheduler.cpp`, `ps2_runtime.cpp`, `ps2_recompiled_functions_part_002.cpp` まで進み、link だけ失敗。残存 child を `Stop-Process -Id 4960 -Force` で停止し、同一 build name で retry した。
- `r004_gen_diag40_build` retry 完了確認: status `exit:0`, elapsed `30秒`。log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は `LNK4006` CloseWindow/ShowCursor と `LNK4088` /FORCE 生成警告。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` は size `56361984`, LastWriteTime `2026/11/28 17:31:34`。
- run82 起動: `r004_gen_diag40_run82_1433e0` pid `5144`、log `scratch\r004_gen_diag40_run82_1433e0.log`、status `scratch\r004_gen_diag40_run82_1433e0.status`、watch `scratch\r004_gen_diag40_run82_1433e0.watch.json`。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` のみ。sidecar status file / metrics log / 独自 Python watcher は不使用。
- run82 初期監視: `[bg-build-notify]` の `pattern-matched` で `perf`, `gsstats-time`, `r010-walk` 受領。log では tick `149`, `248`, `877`, `1033` 附近に `sourceFbp=160` frame upload を確認。black は tick `1032` 付近の一時的なものとして現れ、以後の `[perf]` では `black_frames=0`。FPS は boot/loading 区間で `8.4` から `57.3` 前後まで変動。`0x1433e0` の dispatch/scheduler-exec 証拠は初期 log では未観測。
- run82 progress-stalled 通知の切り分け: 通知時点の `progress=1080` は保留通知として遅延したもの。現在の partial summary `scratch\r004_gen_diag40_run82_1433e0_partial_summary.txt` では `max_tick=7920`, `scheduler_missing_targets=0`, `dispatch_entries=64`。last `[run:tick]` は `pc=0x1cd0b0`, `dma=3900`, `gif=3900`, `activeThreads=4`。したがって scheduler missing target による停止ではなく、run81 の `0x1433e0` 相当地点へまだ到達していない進行中と扱う。`[perf]` 側は `vsync≈9200`, guest/host `≈6-8`, `alone≈90%` の low FPS 継続。
- run82 続報: `background_build stop` 前に partial summary を再取得し `max_tick=22080`, `scheduler_missing_targets=1` を確認。missing target は `thread=1 entry=0x100008 pc=0x23cbb0 branch_pc=0x2816d0 ra=0x2816d8`。`[run:tick]` は tick `8040` 以降も進行しており、先の stalled 通知は遅延情報だった。run82 は停止後 child `ps2EntryRunner.exe` pid `3344` を `Stop-Process` で停止済み。baseline exe は `scratch\r004_gen_diag40_run82_1433e0_baseline.ps2EntryRunner.exe` に保全。
- run83 準備: `0x23cbb0` は `sub_0023C8A0_0x23c8a0` 内 `0x23cbb0` block 入口。`g_ps2RecompiledFunctionTable[324330] = sub_0023C8A0_0x23c8a0; // 0x23cbb0`、generated `case 0x23cbb0u: goto label_23cbb0;`、`label_23cbb0:` を追加。diagnostic target に `0x23cbb0` を追加。差分は `scratch\r004_gen_diag41_vendor.diff` と `scratch\r004_gen_diag41_generated.diff`。監視宣言は `scratch\r004_gen_diag41_run83_23cbb0.watch.json` で JSON parse OK。`r004_gen_diag41_build` pid `17284` で split incremental build 起動済み。
- `sub_0023C8A0_0x23c8a0` dispatch targets 抽出: `scratch\r004_sub_23C8A0_targets.txt`。57 dispatch calls, 49 unique targets, unregistered 0。`0x23cbb0` は `sub_002816D0` 付近の handler table indirect call から選ばれた正当な候補として扱う。
- run82 最終 summary: `scratch\r004_gen_diag40_run82_1433e0_summary.txt`。`max_tick=30960`, `scheduler_missing_targets=1`, last `[run:tick]` は `pc=0x23cbb0`, `activeThreads=4`, `dma=6324`, `gif=6324`。保留通知の `progress-target-reached` は `[perf] vsync=31112 guest_vps=60.0 host_fps=56.6 black_frames=281 last_black(tick=31111 dispfbp=0x0 srcfbp=0x0)` で、目標到達自体は high FPS だが target 付近で black flash が重なっている。run82 は停止済み、残 child pid `3344` も停止済み。
- run83 状態: `r004_gen_diag41_build` status `exit:0`, elapsed `2分16秒`, log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は既存許容 `LNK4006` / `LNK4088`。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` size `56377344`, LastWriteTime `2026/11/28 17:59:57`。`r004_gen_diag41_run83_23cbb0` pid `5100` で起動済み。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` のみ。
- run83 解析: canonical stop で launcher pid `5100` 停止、残 child `ps2EntryRunner.exe` pid `9520` を `Stop-Process` 停止。最終 log summary は `max_tick=21960`, `scheduler_missing_targets=1`, last `[run:tick]` `pc=0x247330`。new missing target は `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x247330 branch_pc=0x2816d0 ra=0x2816d8 ... sp[52]=0x23cbb0 ...`。`0x23cbb0` 登録後は同じ `0x2816d0` 付近の indirect handler table が別の target `0x247330` を選んだ。run82 baseline 相当として `scratch\r004_gen_diag41_run83_23cbb0_baseline.ps2EntryRunner.exe` を保全。
- `progress-stalled progress=1080` / `progress=7925` は `[perf] last_black(tick=...)` の `tick` を progress として拾った結果であり、実際の `[run:tick]` は 21960 まで進行していた。監視方式そのものは変更しない。run83 監視補助として `scratch\r004_gen_diag41_run83_23cbb0_partial_summary.txt` と `scratch\r004_gen_diag41_run83_23cbb0_summary.txt` を生成。
- run84 準備: target `0x247330` は generated part_011 の `sub_002464A0_0x2464a0` 内にある。`register_functions.cpp` に `g_ps2RecompiledFunctionTable[335050] = sub_002464A0_0x2464a0; // 0x247330` を追加し、`ps2_recompiled_functions_part_011.cpp` の dispatch switch に `case 0x247330u: goto label_247330;` を追加。diagnostic lists にも `0x247330` を追加。combined `scratch\r004_gen_diag42_combined_generated.cpp`、diffs `scratch\r004_gen_diag42_vendor.diff` / `scratch\r004_gen_diag42_generated.diff`。`validate_kilo_jsonc.cmd scratch\r004_gen_diag42_run84_247330.watch.json` parse OK。`r004_gen_diag42_build` pid `7308` で split incremental build 起動済み。
- run84 build retry: 初回 `r004_gen_diag42_build` pid `7308` は `exit:1`。エラーは `ps2_recompiled_functions_part_011.cpp(40159,30): error C2094: ラベル 'label_247330' は定義されていません。`。`label_247330:` を target instruction 直前に追加し、combined/diff を再生成。retry `r004_gen_diag42_build` pid `2508` 起動済み。成果物は retry 完了まで未更新扱い。
- run84 build完了: `r004_gen_diag42_build` status `exit:0`, elapsed `1分30秒`, log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は既存許容 `LNK4006` / `LNK4088`。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` size `56378368`, LastWriteTime `2026/11/28 18:38:03`。起動前 `ps2EntryRunner` プロセスなし。`r004_gen_diag42_run84_247330` pid `7292` で canonical watch JSON 監視起動済み。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` のみ。
- run84 解析: `r004_gen_diag42_run84_247330_summary.txt` は `max_tick=15960`, `scheduler_missing_targets=1`, last `[run:tick]` `pc=0x24f830 ra=0x28159c sp=0x1fefec0`。new missing target は `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x24f830 branch_pc=0x281594 ra=0x28159c ... sp[48]=0x2fc488 ...`。`0x247330` の direct `dispatch-entry` / `scheduler-exec` 証跡はまだ見えないが、missing target が `branch_pc=0x2816d0` から `branch_pc=0x281594` へ進んだため、`0x247330` の dense table 登録は進行に有効だった。stop で launcher pid `7292` 停止、child pid `18288` 停止、baseline `scratch\r004_gen_diag42_run84_247330_baseline.ps2EntryRunner.exe` 保全。run84 以降も new missing target 直後から `[perf]` が高 FPS かつ `black_frames=~288`, `last_black(tick=...)` 毎窓更新で黒継続。
- Static analysis: `branch_pc=0x2816d0` は `sub_002815C0_0x2815c0` 内で、`$v0 & 0xffff` を index にして `lw $v1, 0x30($sp + index*4)` した handler table value を `jalr $v1` する。したがって run83 の `0x247330` は静的 ELF table `0x2F5050` 由来ではなく runtime stack table 由来。run83 log の候補 window には `sp[48]=0x220e80`, `sp[52]=0x23cbb0`, `sp[56]=0x2521f0`, `sp[60]=0x21ac40` が見える。`0x220e80` は未登録 candidate だが未観測。`0x2F5050` table dump `scratch\r004_handler_table_2f5050.txt` は登録済み target のみ。`sub_002815C0` dispatch target summary `scratch\r004_sub_2815C0_targets.txt` は generated static dispatch targets を示す。
- run85 準備: target `0x24f830` は generated part_011 の `sub_0024F780_0x24f780` 内にある。`register_functions.cpp` に `g_ps2RecompiledFunctionTable[343562] = sub_0024F780_0x24f780; // 0x24f830` を追加し、`ps2_recompiled_functions_part_011.cpp` の dispatch switch に `case 0x24f830u: goto label_24f830;`、target instruction 前に `label_24f830:` を追加。diagnostic lists にも `0x24f830` を追加。combined `scratch\r004_gen_diag43_combined_generated.cpp`、diffs `scratch\r004_gen_diag43_vendor.diff` / `scratch\r004_gen_diag43_generated.diff`。`validate_kilo_jsonc.cmd scratch\r004_gen_diag43_run85_24f830.watch.json` parse OK。`r004_gen_diag43_build` pid `9736` で split incremental build 起動済み。
- run85 build完了: `r004_gen_diag43_build` status `exit:0`, elapsed `2分0秒`, log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は既存許容 `LNK4006` / `LNK4088`。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` size `56379392`, LastWriteTime `2026/11/28 18:59:47`。起動前 `ps2EntryRunner` プロセスなし。`r004_gen_diag43_run85_24f830` pid `3304` で canonical watch JSON 監視起動済み。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` のみ。
- run85 stalled 通知解析: status は `running`, `scheduler_missing_targets=0`, last `[run:tick]` は `tick=7920 pc=0x1027a8`。通知 progress `7918` は `[perf] last_black(tick=7918 ...)` を progress として拾った結果。直後のログでは `[perf] vsync` が `10325` まで進み、`black_frames=0` だが `guest_vps` は約10へ低下。transition 付近に `[frame:upload] tick=7919 sourceFbp=160`, `tick=7921 sourceFbp=0`, `tick=7922 sourceFbp=160`, `tick=7923 sourceFbp=0` の交互闪现があり、その直後 `[perf]` に `black_frames=47 last_black(tick=7918)` が出る。run82/run83 の scheduler missing で pc 固定・黒継続とは異なるため、現時点では runner 生存中の低 FPS/transition 観測。`dispatch_entries=64` の cap により `0x24f830` 実行 direct log が抑止されている可能性がある。監視方式変更はしない。
- run85 new missing target 確認・停止: 後続の pattern-matched 通知で `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x23a2d0 branch_pc=0x1ce4cc ra=0x1ce4d4 sp=0x1fefe10 ... sp[-48]=0x21ea60 sp[-44]=0x23a500 sp[-40]=0x2510b0 sp[-36]=0x216aa0 sp[-32]=0x240690 sp[-28]=0x232920 sp[-24]=0x254a60 sp[-20]=0x247320 sp[-16]=0x20f1d0 sp[-12]=0x227890 ...` を確認。最終 summary `max_tick=15840`, `scheduler_missing_targets=1`, last `[run:tick]` `pc=0x23a2d0`。canonical stop で launcher pid `3304` 停止、child pid `16976` 停止。baseline `scratch\r004_gen_diag43_run85_24f830_baseline.ps2EntryRunner.exe` 保全。`0x24f830` 経路は直接 log はないが、missing target が `0x23a2d0` へ進んだため進行に有効だった。
- run86 準備: target `0x23a2d0` は generated part_010 の `sub_00239440_0x239440` 内にある。`register_functions.cpp` に `g_ps2RecompiledFunctionTable[321714] = sub_00239440_0x239440; // 0x23a2d0` を追加し、`ps2_recompiled_functions_part_010.cpp` の dispatch switch に `case 0x23a2d0u: goto label_23a2d0;`、target instruction 前に `label_23a2d0:` を追加。diagnostic lists にも `0x23a2d0` を追加。combined `scratch\r004_gen_diag44_combined_generated.cpp`、diffs `scratch\r004_gen_diag44_vendor.diff` / `scratch\r004_gen_diag44_generated.diff`。`validate_kilo_jsonc.cmd scratch\r004_gen_diag44_run86_23a2d0.watch.json` parse OK。`r004_gen_diag44_build` pid `6356` で split incremental build 起動済み。
- run86 build完了: `r004_gen_diag44_build` status `exit:0`, elapsed `1分30秒`, log 末尾は `ps2EntryRunner.vcxproj -> ...ps2EntryRunner.exe`。warning は既存許容 `LNK4006` / `LNK4088`。成果物 `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` size `56379904`, LastWriteTime `2026/11/28 19:21:02`。起動前 `ps2EntryRunner` プロセスなし。`r004_gen_diag44_run86_23a2d0` pid `15020` で canonical watch JSON 監視起動済み。env は `PS2X_CALLBACK_STACK_DIAG=1`, `PS2X_PERF_LOG=1`, `PS2X_GS_STATS=1` のみ。
- run86 初期通知解析: elapsed1分0秒で `[perf] vsync=1150 guest_vps=30.6 host_fps=30.4 black_frames=37 last_black(tick=1035 dispfbp=0x0 srcfbp=0x0)` を拾った。current summary は `max_tick=7920`, `scheduler_missing_targets=0`, `dispatch_entries=64`, `dispatch_entry_targets` に `0x23a2d0` は見えず、last `[run:tick]` `tick=7920 pc=0x1027a8 ra=0x297d98 activeThreads=4 dma=3904 gif=3904`。この時点では `[EeScheduler:missing-target]` なし。その後 `[perf] vsync` は `8300` まで進み、`black_frames=0` だが `guest_vps` は `6.2`〜`9.7` 付近まで低下。`tick=7924` に `sourceFbp=160`, `tick=7926` に `sourceFbp=0` の frame upload 交互闪现がある。`guest-branch:missing-target` の `target=0x0` / `target=0x29a324` / `target=0x29a354` 型は複数観測されるが、scheduler missing target 計上と target `0x23a2d0` の direct 証跡はこの時点ではない。監視は継続する。
- run86 stalled通知解析: elapsed4分0秒の `progress=1041` は `[frame:upload] tick=1041` 由来の見かけ停滞、elapsed7分30秒の `progress=7923` は `[perf] last_black(tick=7923 ...)` 由来の見かけ停滞。180秒待って再集計した `scratch\r004_gen_diag44_run86_23a2d0_stalled_summary.txt` では `max_tick=12240`, `scheduler_missing_targets=0`, last `[run:tick]` `pc=0x1027a8 activeThreads=4 dma=5848 gif=5848`。`[perf]` は `vsync=12585` まで進み、`guest_vps` は 9〜25 で低 FPS 継続。`last_black(tick=11800)` が増えているが、まだ target `30000` 相当到達は未観測、`0x23a2d0` direct 証跡は `dispatch_entries=64` cap で見えない。監視方式変更はしない。
- ユーザー目視更新: 停止操作後も同じ demo transition 付近で black out が見えていた。run81 残存 child 停止後は `ps2EntryRunner.exe` は 0 件。black 原因解析は run82 build 完了後、正常監視で得られる logs / watch notifications で行う。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（実測完了まで保留）
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
