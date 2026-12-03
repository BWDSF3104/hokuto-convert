# RECOMPATIBILITY — PS2Recomp 適合性評価

一次情報と実測計画。詳細は `docs/ai/tasks/archive/2026-11-26-r001-ps2recomp-survey.md`・`2026-11-26-r004-instruction-coverage.md`。

## 対象プロジェクト

| 項目 | 値 |
|---|---|
| リポジトリ | `github.com/ran-j/PS2Recomp`（GPL-3.0・C++） |
| 状態 | 活発。Release v0.1〜v0.4（pre-release・2026-04-05）。2026-11 時点で open issue 58 / open PR 174 |
| 要件 | CMake 3.20+・C++20（MSVC 中心にテスト）・SSE4/AVX |
| 使うコミット SHA | 調査環境は **`ccc1655f4fe015b1615eb1a5d63e15acf6d69561`（2026-11-24 の `main`）に固定**。再現手順と patch レコード: `docs/ai/reference/ps2recomp-scratch-environment.md`。採用決定時に上流を再評価して差し替える |

## 命令対応表（測定は 3 層）

| 層 | 内容 | 測定方法 | 現状 |
|---|---|---|---|
| L1 decode | 翻訳可否 | `ps2_recomp` 出力の Unhandled instructions / decode failures を opcode 別に集計 | 本タイトル実測: decode failures `0`。全関数処理で Unhandled instructions `8015`。7 関数除外後は Unhandled instructions `1`、warnings `192`（unresolved JR/JALR） |
| L2 意味論 | 翻訳結果の値の正しさ | `ps2x_tests` ＋追加回帰テスト（PCSX2 比較） | **既知の不一致あり**（下表） |
| L3 実行 | ブート〜対戦完走 | `ps2xRuntime` で起動し PCSX2 とフレーム比較 | 未測定 |

### L2 既知の不一致（open issue・2026-11 時点）

| 命令/領域 | 問題 | Issue |
|---|---|---|
| `PSLLH/PSRLH/PSRAH` | shift 16-31 が `sa[3:0]` 扱い（SSE は 0 / sign fill） | #434 |
| `PADDUH/PSUBUH`・`PABSW/PABSH`・`PSLLVW/PSRLVW/PSRAVW` | 誤値 | #397 |
| `PROT3W` | 誤翻訳 | #435 |
| VU0 macro `VRNEXT/VRGET/VRINIT/VRXOR` | R レジスタ意味論未実装（VRNEXT が ft を書かない） | #439 |
| VU1 interpreter | 同ペアの下位命令が上位命令の vf0 書き込みを見る | #393 |
| `BC0T/BC0TL`・`BC0FL/BC0TL` | 常に不成立／delay slot 無条件実行 | Issues 一覧 |
| `rand()` / `srand()` | 15bit（newlib は 31bit）／host `std::rand` 使用で seed 消失 | #440・#406 |
| EeScheduler | 同優先度スレッドを time-slice（EE kernel はしない） | #441 |
| MMI2（`PMADDH/PHMADH/PMSUBH/PHMSBH`） | opcode 誤写 → 2026-08 修正済み（#194）。**修正進行中なので SHA 固定が必須** | #194 |

### 本タイトル L1 実測（2026-11-26）

| 設定 | Functions | decode failures | Unhandled instructions | Warnings | 備考 |
|---|---:|---:|---:|---:|---|
| 全関数 | 5582 | 0 | 8015 | 204 | `scratch\ps2recomp_stdout.txt` |
| 7 関数除外 | 5582（recompiled 5575 / skipped 7） | 0 | 1 | 192 | `scratch\ps2recomp_stdout_skip.txt` |
| 8 関数除外・worker 1 | 5582（recompiled 5574 / skipped 8） | 0 | 0 | 192 | `scratch\ps2recomp_stdout_skip2.txt` |

- 除外対象: `sub_002C7D80`、`sub_002EF348`、`sub_002EEC88`、`sub_002EE290`、`sub_002C4BE0`、`sub_002C5A18`、`sub_002C49F0`。Unhandled の大半がここに集中し、データ混入または関数境界誤認の可能性が高い。
- 除外後の唯一の unhandled: `sub_002EF308 addr=0x2ef33c - Unhandled COP0 instruction format: 0x1C raw=0x43800000`。`sub_002EF308` を追加除外すると unhandled は 0 になった。raw は IEEE754 float `128.0` 相当で、データ混入の可能性が高い。
- 除外後の warning はすべて `unresolved JR/JALR` の control-flow fallback 昇格。jump table / indirect call 解決が次の課題。
- `output_worker_threads = 4` では combined output completion queue の内部エラーが再現し、`output_worker_threads = 1` で解消した。

## ハードウェア/ランタイムの成熟度（公式申告）

- 「runtime is currently the most underdeveloped part of the project. Expect to implement/fix syscalls and stubs per-game」
- 「performance is very bad for VU and GS」「hardware emulation is partial with many paths stubbed」
- runtime が保持する状態: 32MB RDRAM・16KB scratchpad・EE I/O・BIOS window・GS register・VU memory window・`R5900Context`（`__m128i r[32]`・PC・HI/LO・HI1/LO1・SA・COP0・COP1・VU0 マクロ状態）・関数 dispatch table
- `ps2xIOP`: R3000A IRX 実行・仮想 IOP kernel・generic HLE fallback

## 移植性の制約

- `handler@0xADDRESS` はその ELF ビルドの関数開始位置である必要。**ゲーム/リージョン/ビルド間で移植不可**。handler 名は `PS2_SYSCALL_LIST` / `PS2_STUB_LIST` に存在必須。
- 生成コードは巨大（Vanguard で 7.31M 行・ビルド 28.6 分）。`low_memory_mode` は単一出力 worker になる（`output_worker_threads` が無効化される）。
- `ps2x_tests` は repo root 外実行で失敗する（相対パス解決）。root で実行する。
- 設定した stub が関数境界外だと**警告なしで無視**される（#351 指摘）。設定の逆チェック（全 stub が適用されたか）を自前で行う。
- 対象 ELF `SLPM_666.60` は `.symtab` / `.strtab` が **size 0 の strip 済み**（実測: e_shnum 8、`.symtab` type=SYMTAB off=0x0 size=0x0・entsz 16、`.strtab` size=0x0、`.reginfo` あり。e_entry `0x100008`・PHDR 2 個・`.comment` あり。再現: `python tools/analysis/r010_elf_sections.py`）。したがってシンボル名から stub 適否を判定する経路は ELF 側には存在せず、analyzer の stub 名は ps2sdk / host handler 名由来になる（stub 監査の分類限界の原因側）。

## 決定論性: 実時間・乱数・スレッドの実装棚卸し（2026-11-28 実測）

監査指摘 P0-2 への対応。ロールバック対戦（Phase 09）の前に、PS2Recomp runtime が guest 可視状態へ「guest 外の時間・乱数・host 速度」を流入させている箇所を実コードから列挙する。以下はすべて 2026-11-28 時点の `scratch/vendor/PS2Recomp` 実コードで確認した事実（確定）。再取得コマンドを併記する（行番号は vendor 更新でずれるため、確認は grep 側で行う）。

```text
rg -n "std::time\(nullptr\)|system_clock::now\(\)|steady_clock::now\(\)" scratch/vendor/PS2Recomp/ps2xRuntime/src scratch/vendor/PS2Recomp/ps2xIOP/src
rg -n "g_newlibRandNext" scratch/vendor/PS2Recomp/ps2xRuntime/src
```

### 1. 実時計が guest 可視値になる箇所（確定）

guest から読める値（syscall 戻り値・stat 構造体・CD の現在時刻）に host の壁時計が直接書き込まれている。

| 経路 | 実装位置 | guest への見え方 |
|---|---|---|
| IOP CDVD の現在時刻 | `ps2xIOP/src/emulator/imports/iop_cdvd.cpp` の `std::time(nullptr)` | CD サブシステム時刻として guest が読む |
| EE `sceCdGetDiskType` 系 stub の時刻 | `ps2xRuntime/src/lib/Kernel/Stubs/CD.cpp` の `std::time(nullptr)` | stub 戻り値 |
| メモリカードの更新時刻 | `ps2xRuntime/src/lib/Kernel/Stubs/MemoryCard.cpp` の `std::time(nullptr)` と file mtime→`system_clock` 変換 | `sceSif*`/mc 読み取りで guest が見る |
| syscall helper の時刻・stat | `ps2xRuntime/src/lib/Kernel/Syscalls/Helpers/Runtime.h` の `std::time(nullptr)` と `file_time_type::clock::now()`→`system_clock` 変換 | file stat / syscall 戻り値 |
| 仮想 FS の mtime | `ps2xRuntime/src/lib/ps2_vfs.cpp` の `std::chrono::system_clock` 変換 | guest の file stat |

影響: 実行日時・ファイル mtime が guest 状態に混入するため、**保存→復元や 2 ノード比較で一致しない**。ロールバック前に「固定 clock 差し替え」または「guest 時刻の仮想化」が必要。

### 2. EE スケジューラが host 壁時計で event 順を決めている（確定）

`ps2xRuntime/src/lib/Kernel/EeScheduler.cpp`:

- VBlank event を `std::chrono::steady_clock::now() + kVBlankPeriod` で再スケジュールする（`scheduleEvent` の hostDeadline 引数）。
- alarm も `steady_clock::now() + microseconds(tickCount * kAlarmTickMicroseconds)`。
- `processDueDeadlines()` は deadline を「`deadlineCycle <= m_eeCycle` **かつ** host wall clock の `hostDeadline` 到達」で発火させる。host が速い場合は cycle 側が律速、host が遅い場合は wall clock 側が律速になる。
- VBlank が 1 period 以上遅れた場合、`hostBase` を `now` で再アンカーする（滞留 deadline を一度に流して game を速く走らせないための処理）。この分岐自体が host 速度に依存する。

影響: guest 側 cycle 数だけでなく **host の実行速度が event 発火順を変える**。同一入力でも run ごとに vsync 間隔・alarm 発火順がずれうる（Phase 08 決定論性ゲート G3 の直接脅威）。低 FPS 制約（GS raster 律速を無効化して FPS を稼がない方針）はこの溝を隠さないために必要。

### 3. 乱数（確定）

- `ps2_stubs::rand` は newlib 系 LCG（`g_newlibRandNext * 6364136223846793005 + 1`、`>>32 & 0x7FFFFFFF`）。
- `ps2_stubs::srand` は guest の `$a0` を seed にする（guest 入力由来）。
- ただし state `g_newlibRandNext` は **host 側 static** で guest RAM 外。save/load・ロールバック時に復元対象にならない。

影響: seed が guest 由来なので単一 run 内では再現性がある。ただし host static であるため**状態復元・2 ノード同期では別領域として显式に扱う必要がある**。

### 4. スレッドモデル（確定）

- guest 実行は GameThread 単一（`PS2Runtime` の gameThread が `EeScheduler::run()` を呼ぶ）。
- GS 処理は別スレッド（`[gsstats] gs-thread time` で観測）。GS backend は guest RDRAM を参照しない。
- `ps2xIOP` とオーディオ backend に `std::thread` なし。
- guest memory write 経路の既存 static カウンタ（`ps2_memory.cpp` の watch log、`ps2_runtime.h` の trace カウンタ）は GameThread 専用。

影響: guest 状態更新は現状単一スレッドで、**決定論性を壊すのはスレッド競合より host 時計**。診断用の共有カウンタのみ atomic を採用している（`[r010:*]` watermark 系）。

### 5. 状態保存機構の不在（確定）

`ps2xRuntime/src` に `SaveState` / `LoadState` / スナップショット復元 API は存在しない。あるのは `EeScheduler::snapshot()`（**読み取り専用**の debug 公開用。`publishSnapshot()` が host 側 mutex 下で生成）だけで、guest RAM・DLmalloc state・host static（rand state・stub の残り状態）を戻す機能はない。

影響: TEST_STRATEGY の D3（状態保存→復元一致）・D4（ロールバック一致）は**この runtime 単体では実施不能**。Phase 08 前に保存機構の自作が必要。

### 6. 状態ハッシュ計測ツール（2026-11-28 追加・未検証）

決定論性試験 D1/D2 を測るため、scratch vendor の `EeScheduler.cpp` の VBlankStart 末尾に env gate 付き state hash 出力を追加した。

- 起動: `PS2X_STATE_HASH=<interval>`（0 または未設定時は一切出力せず、負荷なし）
- 出力: `[r011:state-hash] vblank=... eeCycle=... heapEnd=... ram=... ctx=... sched=...`
  - `ram`: 32MB RDRAM 全域の FNV-1a
  - `ctx`: 実行中コンテキストの PC と 32 レジスタ下位 32bit
  - `sched`: `eeCycle` / `sliceEndCycle` / `nextEventCycle` / 実行中 thread id / vsync tick / id 採番カウンタ / deadline・invocation・sema・evflag・alarm 数 / priority queue 長 / thread・sema・evflag スナップショット列
- **含まない（未測定）**: IOP 状態、GS レジスタ、DMA キュー、host static（`g_newlibRandNext`・DLmalloc host 状態・alarm host deadline）、VU 状態。
- 状態: 実装済み・**ビルド/実行未検証**（run91 実行中のため未反映）。ハッシュ差分が実際に run 間で出るかは次ビルド後の実測で確定させる。

### 7. 未確定・次に必要な測定

### 7A. state hash による run 間比較（2026-11-29 初計測）

同一 exe（diag55）・同一 ELF・入力なしの 3 run を `[r011:state-hash]` で比較した結果 **一致せず**。

| 比較対象 | 条件 | vblank 100 時点 |
|---|---|---|
| run93 | 単独実行 | `ram=0x3dfc05e92559c564`・`ctx=0x59110a925cf3d320`・`sched=0x5c3d66f1da0da404` |
| run94 / run95 | 同時起動（CPU 競合） | 両者同一: `ram=0x276345c9ef648cf5`・`ctx=0xb9be3171e0af9d47`・`sched=0x32a05d68e1ad4233` |

- `heapEnd` は全 run 一致。`eeCycle` は vblank 100 では一致し、vblank 2600 で 16 cycle 差。
- 逐次比較の実測:

| 組 | 条件 | 最初の分歧 |
|---|---|---|
| run93 vs run94 | 単独 vs 競合 | `ram` / `ctx` / `sched` = vblank 100、`eeCycle` = 2600 |
| run94 vs run95 | 競合同士 | `ram` / `sched` = vblank **200**、`ctx` = 300、`eeCycle` = 2600 |
| run93 vs run95 | 単独 vs 競合 | `ram` / `ctx` / `sched` = vblank 100 |

- **ram / sched が ctx より先に分歧する**（run94 vs run95 では vblank 200 で RAM と kernel 構造がズレ、実行コンテキストの分歧は 300）。分岐時点でも `eeCycle` は一致している → cycle 順序の揺れより先に **guest RAM の内容が変わっている**。したがって主因候補は §1 の壁時計由来値（`std::time(nullptr)`・file mtime→`system_clock`）の guest RAM 書き込み。host 速度依存（§2）は §ram 分歧の後で効いている可能性。
- 3 run すべて `last_pc=0x24f790` で停止し vblank 12600 まで進行（進行距離は一致）。
- 比較コマンド: `python tools/analysis/r011_state_hash_compare.py scratch\r004_gen_diag55_run93_batch.log scratch\r004_gen_diag55_run94_batch.log scratch\r004_gen_diag55_run95_batch.log`
- 切り分け実験（2026-11-29 diag57）: 同一 exe で baseline 反復（run97 / run99）と virtual-clock 反復（run98 / run100）を単独実行した。baseline 反復では `ram` / `ctx` / `sched` が vblank 100 で分歧し、`eeCycle` は vblank 3200 で分歧した。virtual-clock 反復でも `ram` / `ctx` / `sched` が vblank 100 で分歧し、`eeCycle` は vblank 2600 で分歧した。4 run 共通一致 field は `heapEnd` のみ。


**現時点の結論（確定）: 同一マシン内の別プロセス実行（D2 のローカル部分）で状態ハッシュ不一致を観測した。D1（同一プロセス内 3 回）は実行状態の reset 機構が不在で実施不能。diag57 の同一 env 反復（baseline run97 / run99、virtual run98 / run100）で `ram` / `ctx` / `sched` が vblank 100 で不一致。`PS2X_GUEST_VIRTUAL_CLOCK` は §1 の壁時計由来 guest 可視値を変えるが、単独では决定論性を回復させない。§1・§2・§3 の壁時計・host static・scheduler host clock 経路を客観的に塞がない限りロールバック対戦は成立しない。**

### 7B. 次に必要な測定

1. 同一 exe・同一入力の 3 回実行で `[r011:state-hash]` が全一致するか（D1・D2 の実測）。比較は `python tools/analysis/r011_state_hash_compare.py <run1.log> <run2.log> <run3.log>`（vblank 単位で `eeCycle` / `heapEnd` / `ram` / `ctx` / `sched` を突き合わせ、最初にズレた成分と vblank を返す）。一致しない場合、どの vblank で分岐するか（=`§2` の host 時計影響の実測）を特定する。
2. `PS2X_ENABLE_AGRESSIVE_LOGS=OFF` / 診断無効ビルドとの実行順比較（診断負荷が順序を変えるか）。
3. 保存機構不在（§5）を前提に、Phase 08 用の状態保存方式（guest RAM + host static 一覧）を設計する。

## 本タイトル向けの未測定項目（ISO 受領後に実施）

1. ELF の decode 失敗数（opcode 別内訳） → 実施済み。decode failures `0`、Unhandled instructions は全関数 `8015` / 7 関数除外後 `1`
2. 関数数・生成行数・ビルド時間 → 関数数 `5582`、生成 `.cpp` 113,089,673 bytes。MSVC ビルド時間未測定
3. SCE 呼び出しの出現一覧（`sceGs*`/`sceGsKit*`/`sceSif*`/`sceCd*`/`sceSpu2*`/`scePad*`）→ ゲーム固有スタブ必要量
4. VU0/VU1 使用量（本作は 2D 描画中心。VU 依存の大きさが方式 B の成否を左右する）
5. ブート到達と対戦 1 試合完走（G1/G2）
