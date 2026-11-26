# Ghidra / PS2 Emotion Engine解析環境 導入

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: 導入と headless 解析は完了。残検証: (1) Ghidra が分割した 1,606 関数境界と PS2Recomp の連続区間のどちらが正しいかの命令列照合、(2) MMI / VU0 マクロのデコンパイル意味論の正誤確認、(3) ghidraRun.cmd による GUI 実起動の確認。MCP は見送り（判断記録済み）

## 意図 / 背景

既存の PS2Recomp 解析環境（`scratch/build/PS2Recomp`・`ps2_analyzer`・`ps2EntryRunner`）を補完する、独立したバイナリ解析環境として Ghidra + Ghidra Emotion Engine: Reloaded を導入する。目的は R010 で特定した関数境界・呼び出し関係・`gp` 相対グローバル参照の解析精度向上と、既存解析（PS2Recomp / Capstone）との照合による新規発見の評価。

制約: 既存 PS2Recomp 環境・既存 Python/Java 環境・ELF/IRX/生成コードは一切変更しない。Ghidra と JDK はプロジェクト本体から独立した場所（ユーザー指示により `S:\AppS\Ghidra_PS2`）に置き、グローバルな PATH / JAVA_HOME を変更せず、Ghidra 起動時のみ環境変数を設定する。Ghidra 解析結果は独立したプロジェクト領域に保存し、元 ELF は読み取り専用で扱う。Phase 06 以降の本実装・GGPO 統合・MCP の大量導入は行わない。

## 調査結果 / 変更内容

### 導入前調査（確定・実測）

- 既存 Java: Oracle JDK 16.0.2（`C:\Program Files\Common Files\Oracle\Java\javapath`）。`JAVA_HOME` は未設定（空）。Ghidra 12.2 は Java 25 64bit の完全 JDK 必須（公式 Getting Started）で、既存 Java では起動しない。グローバル PATH / JAVA_HOME は変更しない。
- Ghidra 最新安定: **12.2**（2026-10-22 リリース、asset `ghidra_12.2_PUBLIC_20261016.zip`、569,712,708 B、SHA-256 `2c2cd776db3c1f6a097ba418922378ac3649cadd5e844a6f5f088ae628a7be67`）。12.1 系が JDK 21 で動いた最終系。
- Eclipse Temurin: **25.0.5.1+2 LTS**（Adoptium API 既定・2026-11-20 更新、`OpenJDK25U-jdk_x64_windows_hotspot_25.0.5.1_2.zip`、141,295,462 B、SHA-256 `849d380ab0a64d9098e7d3a2de28beb73841c3b255c8284f019ccd8748c5eb5b`）。
- Ghidra Emotion Engine: Reloaded 最新: **v2.1.39**（2026-10-29・"Added support for Ghidra 12.2"）。Ghidra 12.2 用 asset `ghidra_12.2_PUBLIC_20261029_ghidra-emotionengine-reloaded.zip`、917,609 B、SHA-256 `68a5657c54252ebd6075ebeb26d7bdec1881d18da4d053f62d9a040cb1de70c6`。`extension.properties` の `version=12.2`。
- 互換性: Ghidra 12.2 ↔ JDK 25 ↔ EE reloaded v2.1.39（12.2 build asset）の 3 点で一致。導入前に GitHub API / Adoptium API で asset 名・SHA-256 を取得して照合した。
- 対象 ELF（EE 側）: `scratch/extracted/SLPM_666.60` 2,082,224 B。ELF32 little-endian MIPS（`e_machine=8`）、`e_type=2`、entry `0x00100008`、`e_flags=0x20924000`。PHDR0 `vaddr=0x100000 filesz=2,081,664 memsz=2,732,288`、PHDR1 は `0x39b100` の zero-length。`.symtab`/`.strtab` は size 0（stripped）。`.mdebug` セクション無し。IOP 側は `modules/ioprp310.img`・`modules/module.pak`（別ファイル）で EE ELF と混同しない。

### 導入（実施・実測）

- 配置（ユーザー指示）: `S:\AppS\Ghidra_PS2\{jdk25,ghidra,extensions,projects,work,launch,downloads}`。プロジェクト本体・PS2Recomp 環境には一切書き込まない。
- JDK: `S:\AppS\Ghidra_PS2\jdk25\jdk-25.0.5.1+2`。`java -version` / `javac -version` = 25.0.5.1 LTS。導入後もグローバル `java` は 16.0.2、`JAVA_HOME` は空のままを実測で確認（環境分離成立）。
- Ghidra: `S:\AppS\Ghidra_PS2\ghidra\ghidra_12.2_PUBLIC`。SHA-256 一致。
- 拡張: `S:\AppS\Ghidra_PS2\ghidra\ghidra_12.2_PUBLIC\Ghidra\Extensions\ghidra-emotionengine-reloaded`（インストール側 Extensions に配置。`%APPDATA%` 側は使わない）。
- **拡張リリースにはコンパイル済み `r5900.sla` が同梱されていない**。`support\sleigh.bat` で `r5900.slaspec` → `r5900.sla`（43,149 B）を生成（警告 `8 NOP constructors found`、エラーなし）。これが無いと r5900 言語が使えない。
- 起動は `launch\ghidraRun.cmd` / `launch\analyzeHeadless.cmd` 経由。両者とも起動したプロセスツリー内でのみ `JAVA_HOME` を設定する。
- 副作用として Ghidra は `C:\Users\fujim\AppData\Roaming\ghidra\ghidra_12.2_PUBLIC\`（設定・ログ）と `AppData\Local\ghidra\fscache2` を作成する。既存ツールとは共有しない。

### 解析結果（Ghidra 12.2 + EE reloaded・プロジェクト `hokuto_ee`）

- 言語: `r5900:LE:32:default`（MIPS-R5900）。ローグログに `_mips_gp0_value=0x304070` — R010 の `gp[-0x7AA8]=0x2FC5C8` / `gp[-0x7BB0]=0x2FC4C0` と整合。
- 自動実行された拡張解析: `MIPS-R5900 Constant Reference Analyzer` 15.19 s、`MIPS-R5900 Unaligned Instruction Fix` 0.39 s。`STABS Analyzer` は実行されなかった（`.mdebug` 無し）。総解析時間 71 s。
- 関数数 **6,984**（比較: `ps2_recomp` 5,582 / `ps2_analyzer` 出力 5,463）。命令 450,416、`.bad` 0、`halt_baddata` 0。
- Ghidra が生成する PS2 ハードウェア領域マップ: `registers.io 10000000-1000ffff`、`vu0.code/vu0.data`、`vu1.code/vu1.data`、`registers.gs`、`iop_ram 1c000000-1dffffff`、`scratchpad 70000000`、BIOS。既存の Capstone / PS2Recomp 静的解析には無い領域情報。
- **syscall 名の復元（PS2Recomp が持たない新規情報）**: Ghidra は syscall wrapper を SCE 名で命名し、decompiler は `syscall(0x78)` のように番号を出す。確認名: `SignalSema` `iSignalSema` `WaitSema` `PollSema` `ReferSemaStatus` `AddIntcHandler` `RemoveIntcHandler` `AddDmacHandler` `RemoveDmacHandler` `_EnableIntc` `_DisableIntc` `_EnableDmac` `_DisableDmac` `_iEnableIntc` `_iDisableIntc` `_iEnableDmac` `_iDisableDmac` `CreateThread` `DeleteThread` `FlushCache` `SetVTLBRefillHandler` `sceSifDmaStat` `sceSifSetDma` `sceSifSetDChain` など。R003 が手作業で確定した対応（`0x1024D0=_DisableDmac 0x17` / `0x102530=_iDisableDmac -0x1D` / `0x102780=SignalSema 0x42` / `0x102B00=sceSifDmaStat 0x76` / `0x102B20=sceSifSetDma 0x77` / `0x102B40=sceSifSetDChain 0x78`）と Ghidra の命名が独立に一致した。PS2Recomp 生成コードの `handleSyscall` 引数は引き続き `0x0000`。
- 境界比較（`scratch/r010_ghidra_vs_ps2recomp.txt`）: 共通開始 5,378。PS2Recomp の `// Address` が exclusive end（次関数の開始）である点に正規化して完全一致 **1,186**、差 1 命令（4 B）が多数、大きく異なる例は Ghidra 側の分割（`0x1018C0` delta 308、`0x101A58` delta 836、`0x101E10` delta 136、`0x101EB0` delta 284、`0x1020F8` delta 616）。Ghidra のみの開始 **1,606**、PS2Recomp のみ **85**。
- 間接実行関数は Ghidra が生成しない: `0x27F5D0`（callback）と `0x10C640`（例外ハンドラ・`eret` 経由）は Ghidra に関数が無い（`NO FUNCTION`）。PS2Recomp はアドレス空間を順次処理するため関数化している。`0x27F960` は Ghidra では `thunk_FUN_0027e7d0`（末尾 jump の thunk）。
- dlmalloc 制御構造の参照が復元された: `0x2C81E0`(top) 35 件 / `0x2C81DC`(top size) 28 件が `FUN_00119a60` / `FUN_00119cb8` / `FUN_00118cb8` / `FUN_00118f98` から。R010 の heap 連鎖（`func_119A60`=sys_alloc、`func_119CB8`）と一致。guest sbrk cursor `0x2C4B0C` は `FUN_00102e60` の 4 箇所のみ。
- `FUN_001cec50`（pool 生成）: `FUN_0011f530(0x3e0)` の返り値を無検査で `gp[-0x7BB0]` へ保存（R010 の結論と一致）。**新規**: 続けて `FUN_0011f530(0xb100)` を確保して `*pool` に保存し、192 件（stride `0xec`）で `+0x24 |= 8` を初期化。`0xb100` 確保は R010 記録になかった。
- `FUN_0029c340`: 記述子 table `id*0x14 + 0x3645bc` の byte `+0` / `+0x13` 検査、request table `uRam002fc79c*0x7c + 0x364a70`（`0x7c`=124）、`ReferSemaStatus` → `SignalSema`。R010 の記述と一致し、`gp[-0x78D4]` を絶対アドレス `0x2FC79C` で提示。
- `FUN_0029d7d0`（pump）: `WaitSema` → entry type `0x11` / `0x1d` / else の dispatch（entry `+0x24` / `+0x2c` / `+0x74` を読む）→ `jalr v0`（`0x29d8a8`）→ `sceSifDmaStat` / `SignalSema`×2 / `FUN_0011a548`(memcpy 候補)×3。R010 の「`entry+0x30` を `jalr` する」に対して Ghidra は entry type で複数の offset を読むことを示す。命令列との照合は未完了（推測と区別する）。

### gp 相対グローバルの抽出（プロジェクト `hokuto_ee_gp2`・bss ブロック補正後）

- 補正内容: preScript で `bss_uninit 002fc380..0039afff`（650,368 B）を作成。これにより `0x364A70`（2 件）・`0x3645BC`（8 件）・`0x3088D0`（4 件）・`0x3088DC`（17 件）・`0x3088EC`（6 件）・`0x3873F0`（1 件）への Reference が生成された。
- Ghidra は gp 相対アクセスを絶対アドレスへ変換しない（命令は `-0x7bb0(gp)` 形式のまま）。そのため `gp[-0x7AA8]` / `gp[-0x7BB0]` の抽出は命令テキストの gp 相対走査で行った。全 program で **gp 相対命令 4,055 件・distinct gp offset 406 件**。
- **`gp[-0x7AA8]`（`0x2FC5C8`）の読み書き箇所は全 3 件で確定**:
  - `0x27F5A0` READ `lw v0,-0x7aa8(gp)`（`FUN_0027f5a0`）
  - `0x27F5C4` WRITE `sw zero,-0x7aa8(gp)`（`FUN_0027f5b0`・delay slot）
  - `0x27F5D8` WRITE `sw v1,-0x7aa8(gp)`（**Ghidra 上関数未生成の領域**・`v1 = 1` は直前の `li v1,0x1`）
  - 命令列実測: `0027f5d0 li v1,0x1` / `0027f5d4 jr ra` / `0027f5d8 _sw v1,-0x7aa8(gp)`。つまり **callback 本体自身が `gp[-0x7AA8]` を 1 にする**。R010 の実行時観測（`gp[-0x7AA8]` の `0 → 1`）の静的な書き込み元が特定できた。
- `gp[-0x7BB0]`（`0x2FC4C0`・record manager pool pointer）は **45 件のアクセス、書き込みは 2 箇所のみ**:
  - `0x1CEC68` WRITE `sw v0,-0x7bb0(gp)`（`FUN_001cec50`・確保結果を無検査で保存）
  - `0x1CEC40` WRITE `sw zero,-0x7bb0(gp)`（`FUN_001cebf0`・manager 破棄）
  - 残りは `0x1CDAC0`〜`0x1CFE30` 系の読み出し。NULL 化の経路が 1 箇所であることが静的に確認できた。
- `FUN_0027f5b0` は `lui a3,0x28` + `addiu a3,a3,-0xa30` で `0x27F5D0` を作り、`j 0x0029c340`（末尾 jump による `FUN_0029c340` 呼び出し）の引数として渡している（Ghidra は `0027f5b8 -> 0027f5d0 PARAM` の参照を持つ）。**callback `0x27F5D0` の登録経路が静的に特定できた**（R010 は実行時ログから推定していた）。
- `0x2FC450`（`gp[-0x7C20]`）は 69 件のアクセス・書き込み 2 件（`0x14A430` clear / `0x14A448` 代入）— record manager 系とは別のグローバルとして新規に抽出。

### MCP 導入価値の評価（未導入・判断のみ）

Ghidra 公式の MCP サーバーは存在しない（NSA リポジトリに MCP 実装は無く、関連 PR は未マージ）。コミュニティ製は 138 件あり、2026-11 時点の主要 3 系統を公開情報で確認した。

| 系統 | Ghidra 12.2 対応 | 形態 | 所見 |
|---|---|---|---|
| LaurieWired/GhidraMCP 2.0（2026-10-10） | prebuilt extension は **12.1.4 専用**。12.2 では自前ビルドが必要 | Ghidra プラグイン + Python bridge（ローカル HTTP） | ツール約 30。ローカル HTTP に認証なし。2.0 まで 16 ヶ月 commit 無しの期間あり |
| bethington/ghidra-mcp 7.0.0（2026-10-21） | **Ghidra 12.2 / Java 25 LTS を明示** | GUI プラグイン + headless サーバー（stdio / HTTP） | ツール 219。lazy loading。スクリプト実行系は既定 off。Maven 3.9+ が必要 |
| ReVa v7.3.1（2026-09-03） | Ghidra 12.0 以上・12.2 は Java 25 | Ghidra 拡張内蔵 MCP（streamable HTTP） | scripting 系を公開面に晒すなと警告 |

判断: **今回は導入しない。** 理由:
- 現行の `analyzeHeadless` + 自作 GhidraScript + Python 照合で、必要な出力（関数一覧 CSV・gp 相対アクセス一覧・decompile 結果）は GUI 無しで再現できており、Kilo Code 側は bash で直接実行している。MCP が無いことで失うものは小さい。
- 本プロジェクトの必須手順（`r5900.sla` コンパイル、bss ブロック作成）は MCP 経由では行いにくく、headless 起動引数で制御する方が明確。
- 書き込み系ツール（rename / retype / comment / script 実行）は Ghidra プロジェクトを改変する。対象 ELF・PS2Recomp 生成物へは影響しないが、解析結果の再現性を担保するにはスクリプト化の方が監査しやすい。

再評価条件（満たしたら導入検討）:
1. 関数の名前付け・型設定・コメント付けを反復する作業が、headless 再実行（約 70 s + スクリプト作成）より速い場合。
2. `bethington/ghidra-mcp` を Ghidra 12.2 + 本環境の Temurin 25 でローカル stdio 起動でき、書き込み範囲を `S:\AppS\Ghidra_PS2\projects` 内に限定できる場合。
3. 外部ネットワークへ解析対象を送らない構成（ローカルのみ）を確認できる場合。

### 判明した制約（未対応・要注意）

- Ghidra の既定 ELF インポートは PHDR0 の **filesz 分（0x100000..0x2FC37F）だけをマップ**し、memsz 末尾 0x39AFFF までの 0x9EC80 バイトを未マップに残す。未マップ状態では `0x364A70`・`0x3645BC`・`0x3088D0` 群への Reference が生成されず、decompiler は `uRam002fc79c` / `piGpffff8450` のような擬似名になる。preScript でブロックを作成して解消した（`hokuto_ee_gp2`）。
- Ghidra は gp 相対アクセスを絶対アドレスへ変換しない。命令は `-0x7bb0(gp)` 形式のまま残り、`getReferencesTo(0x2FC4C0)` は 0 になる。gp 相対グローバルの抽出は命令テキストの走査が必要。
- delay slot の命令は mnemonic が `_sw` / `_lw` のように `_` 付きで出る。READ/WRITE 分類は前置 `_` を除く必要がある。
- 関数ポインタや `eret` でしか到達しないアドレス（`0x27F5D0`・`0x10C640`）には関数を作らない。命令は逆アセンブルされるが関数境界は PS2Recomp の順次関数化の方が有用。
- `STABS Analyzer` は `.mdebug` が無い本 ELF では機能しない（型・グローバルのデバッグ情報復元は不可）。
- 拡張 v2.0.0 で VU microcode の逆アセンブルは削除済み（VU0 マクロモードのみ対応、microcode は vutrace）。MMI / VU0 マクロは pcodeop stub であり、デコンパイル結果の意味論は命令別の正誤検証が未実施。
- Ghidra の `syscall` 命令数 77 は到達可能コードのみ。Capstone の全 word 走査（348）や PS2Recomp の `handleSyscall`（168）とは母数が違い、直接比較できない。
- Ghidra の関数境界は制御フロー由来、PS2Recomp の `// Address` は次関数開始を end とする連続区間。表記差（exclusive end）と実質差を分離して評価する必要がある。
- Ghidra は `%APPDATA%\ghidra\ghidra_12.2_PUBLIC\` と `%LOCALAPPDATA%\ghidra\fscache2` に状態を書く。既存ツールとは共有しないが、ユーザーディレクトリへの書き込みは発生する。

## Verification

- 配布物検証（合格）: `Get-FileHash` 実測値が公式 API 取得値と一致。
  - Ghidra 12.2 `2C2CD776DB3C1F6A097BA418922378AC3649CADD5E844A6F5F088AE628A7BE67` / 569,712,708 B
  - Temurin 25.0.5.1+2 `849D380AB0A64D9098E7D3A2DE28BEB73841C3B255C8284F019CCD8748C5EB5B` / 141,295,462 B
  - EE reloaded v2.1.39（12.2 asset）`68A5657C54252EBD6075EBEB26D7BDEC1881D18DA4D053F62D9A040CB1DE70C6` / 917,609 B
- JDK 動作（合格）: `jdk25\jdk-25.0.5.1+2\bin\java.exe -version` → `openjdk version "25.0.5.1" 2026-11-17 LTS` / `Temurin-25.0.5.1+2`。`javac -version` → `25.0.5.1`。
- 環境分離（合格）: 導入後も `java -version` は `16.0.2`、`$env:JAVA_HOME` は空。グローバル環境は無変更。
- 拡張ロード（合格）: headless ログに `MIPS-R5900 Constant Reference Analyzer 15.191 secs` と `MIPS-R5900 Unaligned Instruction Fix 0.387 secs`。解析言語は `r5900:LE:32:default`。`r5900.sla` 未生成では言語が選べないことを先に確認し、`sleigh.bat` で生成（43,149 B・エラーなし）。
- 対象 ELF 解析（合格）: `analyzeHeadless ... -import scratch/extracted/SLPM_666.60 -processor r5900:LE:32:default` → 解析 71 s、関数 6,984、命令 450,416、`.bad` 0、`halt_baddata` 0。ログ: `S:\AppS\Ghidra_PS2\work\headless_log.txt`。
- 元ファイル非変更（合格）: `scratch\extracted\SLPM_666.60` は 2,082,224 B / LastWriteTime 2026-11-26 1:11:35 のまま。`git status --short` の変更は `docs/ai/` の 3 ファイルのみ。
- 境界比較（合格・数値）: `docs/ai/tmp/r010_ps2recomp_function_bounds.py` → PS2Recomp 5,463 関数。`docs/ai/tmp/r010_compare_ghidra_ps2recomp.py` → 共通開始 5,378 / 正規化一致 1,186 / 実質差 4,192 / Ghidra のみ 1,606 / PS2Recomp のみ 85。出力 `scratch\r010_ghidra_vs_ps2recomp.txt`。
- syscall 命名の照合（合格）: Ghidra の `SignalSema` `sceSifDmaStat` `sceSifSetDma` `sceSifSetDChain` `_DisableDmac` `_iDisableDmac` が R003 の手作業確定（`0x42` / `0x76` / `0x77` / `0x78` / `0x17` / `-0x1D`）と一致。decompiler は `syscall(0x78)` を出力。
- gp 相対抽出（合格）: `R010Xrefs.java` → gp 相対命令 4,055 件 / distinct offset 406 件。`gp[-0x7AA8]` は 3 件（READ 1 / WRITE 2）、`gp[-0x7BB0]` は 45 件（WRITE 2）。出力 `S:\AppS\Ghidra_PS2\work\r010_gp_slots.txt`。命令照合は `work\dump_27f5a0.txt`・`work\dump_1cebf0.txt`。
- 失敗点・未完了:
  - Ghidra は `0x27F5D0`（callback）と `0x10C640`（例外ハンドラ）に関数を作らない。命令は逆アセンブル済みだが関数境界は PS2Recomp 側の方が有用。
  - `0x29D7D0` の entry type dispatch が読む offset（`+0x24` / `+0x2c` / `+0x74`）と R010 の「`entry+0x30` を `jalr`」の対応は命令列の全量照合が未完了。Ghidra 推定を確定扱いしていない。
  - 境界差 4,192 件のうちどれが正しいかは未検証（Ghidra の分割が正しい例と PS2Recomp の連続区間が正しい例を切り分けていない）。
  - STABS Analyzer は `.mdebug` 不在で未実行。VU microcode は未対応。
  - MMI / COP2 命令のデコンパイル品質は命令別の正誤検証を未実施（pcodeop stub である点は README で確認）。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
