# R010 実装方式比較と最終アーキテクチャ案

**Status**: 進行中
**Date**: 2026-11-26
**Next Action**: heap 確保失敗の連鎖を dlmalloc まで特定: func_11F210 失敗条件は free list head [0x3088EC]==0、arena base [0x3088D0]==0、func_119CB8(nb=0x1700040) が sys_alloc/hbrk/sbrk へ到達せず 0 を返す。移植側 SetupHeap は size=0xFFFFFFFF を kDefaultGuestHeapEnd=0x1F00000 に丸め、要求終端 0x1FB1100 を収容できない。次は dlmalloc top [0x2C81E0]/top size [0x2C81DC] と func_11A7C0 到達を診断し、System.cpp:575-587 の上限を PS2_RAM_SIZE 基準にする修正案の実効性を検証。修正は別途判断。

## 意図 / 背景

方式 A（PS2Recomp 静的再コンパイル主体）／B（再コンパイル＋独自置換）／C（ゲームロジック再実装）を、選定基準 1〜6 で比較し、再現性が高く開発コストの低い方式を提案する。方式は事前に固定しない。

## 調査結果 / 変更内容

### 比較（根拠は R001・R007・R008・R009 の確定情報）

| 基準 | A: 再コンパイル主体 | B: 再コンパイル＋独自置換 | C: ロジック再実装 | D（追加候補）: PCSX2 上にロールバック |
|---|---|---|---|---|
| 1. 原作挙動一致 | 高（原作コードそのもの） | 高（CPU 部は原作コード） | **中**（観測範囲のみ。バスケ・永久コンボ等のバグ挙動の再現が困難） | 最高（エミュレーション） |
| 2. 対戦システムの再現可能性 | 中（GS/VU・スタブ依存） | 中〜高 | 高（自作で制御） | 高 |
| 3. 実装工数 | 大（GS/VU 未完成・ゲーム固有スタブ） | 大〜中 | 大（演出・音声・アニメの再構築） | 中（PCSX2 フォーク＋決定論化） |
| 4. 高画質化の自由度 | 中（GS 命令再現に依存） | **高**（GS 描画を自作に置換） | **最高**（最初から高解像度） | 中（内部解像度アップスケール頼み。AI 補完は後処理） |
| 5. ロールバック適合性 | 低〜中（guest 全体の状態保存＋意味論修正が必要） | 中（simulation/presentation 分離を作れば可） | **高**（状態を最初から直列化可能） | 低〜中（PCSX2 の save state 再実行一致性が未検証） |
| 6. 保守性 | 中（PS2Recomp 本体が急成長中・API 不安定） | 中 | 高 | 低（上流追随の負担大） |

### 暫定推奨（Phase 05 での最終確定まで暫定扱い）

**主軸: 方式 B（EE 実行コードは PS2Recomp で再コンパイル、GS 描画・音声・入力は Windows 向け自作に置換、simulation と presentation を最初から分離）**
**フォールバック: 方式 C（B がゲートで失敗した場合）**
**追加評価: 方式 D（PCSX2 上のロールバック。仕様書の A/B/C に無い候補として追加提案。ユーザー承認が必要）**

理由:
1. 本作は「バグ込みのゲーム性」が愛されているタイトル（バスケ・永久コンボ・即死コンボ）。方式 C はこれらの**バグ挙動まで再現するコスト**が顕著に高い（R007 で確認）。原作コードを動かす A/B が「原作と同じ入力列で同じ状態」に最も近い。
2. 高画質化（REQ-007/008）は GS 描画の差し替えを要求する。A のままでは GS 命令再現の性能・正確さに縛られる。B は GS 層を自作に置き換えることで高解像度・AI 素材差し替え・UI ベクター化の自由度を得る（R008 で、本作の GS 映像モード書き換えの前例＝640×448→640×480 改造が確認済み）。
3. ロールバック（REQ-005）は B でも成立するが、**R009 の決定論性 5 試験を合格する必要がある**。PS2Recomp の既知の乱数・SIMD・VU・スケジューラ問題（R001）が直接の障害であり、修正量の見積もりが Phase 02 の実測後に必要。

### Phase 05 の分岐ゲート（客观的条件）

| ゲート | 条件 | 不合格時の分岐 |
|---|---|---|
| G1（Phase 02） | 本タイトル ELF で decode 失敗 0 かつ `ps2xRuntime` でブート到達 | 方式 C 主軸へ切替（D を並行評価） |
| G2（Phase 03） | 再コンパイル版で対戦 1 試合完走・PCSX2 とフレーム比較で一致 | 方式 C 主軸へ切替 |
| G3（Phase 08） | 決定論性 5 試験（R009 定義）全合格 | GGPO 実装へ進まない（C での再実装を検討） |
| G4（方式 D 評価） | PCSX2 の save state → 同一入力再実行で状態一致 | 方式 D 棄却 |

### 現状のゲート進捗（2026-11-26）

- G1: boot loop 到達まで解消候補。decode failures 0 は達成。`SetupThread` exclusion を `sp-stackSize..sp` にした実験版 run24 では `EeScheduler:missing-target branch_pc=0x28e514 ra=0x6` が 0 件になり、run24 ログの `run:tick` は 182 行で最終 tick `21840` まで boot loop が継続した。残存 `guest-branch:missing-target Return target=0x0` は callback sentinel として分類済みで、対戦画面到達・PCSX2 一致は未検証。
- G1 blocker 候補評価: `SetupThread(stack=-1, size=0x10000)` が main `$sp=0x1FF0000` を作りつつ callback exclusion を上側 `[0x1FF0000,0x2000000]` に置いているため、callback invocation stack `0x1FEFFF0` が main stack の下側使用領域と重なる。PS2Tek/Play! の参照で main stack は RAM 上位の予約領域として扱われることを確認した。run22 の main `$sp=0x1feffb0` / saved `$ra=0x1feff80` からは実際の使用領域は `0x1FF0000` の下側にあるため、隔離案は exclusion/reserve を main stack 予約領域 `[0x1FE0000,0x1FF0000)` または使用領域と重ならない下側へ移す方向で評価する。第一候補は `SetupThread` の exclusion を `sp-stackSize..sp` にし、callback stack を `0x1FE0000` 以下へ確保する案。runtime の heap hard limit `0x1F00000` と callback floor を静的評価した範囲では `0x1FDC000..0x1FE0000` 確保は衝突しない。実装承認は別途必要。
- G2: 未実施。PCSX2 未導入・フレーム比較未実施。
- G3: 未実施。決定論性 5 試験未実施。
- G4: 未実施。PCSX2 save state 一致性未検証。
- 暫定方式 B は維持。ただし G1 の runtime blocker が解消するまで Phase 06 には進まない。
- 2026-11-26 実験: `SetupThread` exclusion を `sp-stackSize..sp` に変更した結果、callback stack overlap 候補による `branch_pc=0x28e514 ra=0x6` は解消し、tick 10680 まで boot loop が継続した。詳細は `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md`。残存 `Return target=0x0` は `docs/ai/known-issues/KI-20261126-08-ps2entryrunner-return-target-zero.md` として分離した。

### R010 次位 blocker の特定（2026-11-26・run26 実測）

- 実行: 現行 executable `scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe` に `scratch\extracted\SLPM_666.60` を渡した診断 run を `background_process` で実行し、ログを `scratch\ps2EntryRunner_run26.txt`（tick 12840、13.7 MB）に保存した。runtime 変更は行っていない。
- `Return target=0x0` の再確認: run26 でも報告は 16 件（`kMaxMissingFunctionReports = 16u` 上限）で、source は `0x10caf8`(2) / `0x10c250`(1) / `0x298050`(6) / `0x10dafc`(7) の 4 種類のみ。KI-20261126-08 の sentinel 分類が現行 build でも妥当であることを実測で確認した。診断処理が正常終了をエラー扱いしている問題は残るが、停止原因ではない。
- 次位 blocker: main thread が `sub_001CDD40` の link walk から抜けない。`run:tick` 183 サンプルのうち 182 が pc `0x1cddc4` / `0x1cddcc`、5 が GS callback `0x297fe0 ra=0x0`、1 が `0x12338c`。詳細とコードは `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`。
- 進行停止の証拠（run26 ログタグ集計）: `[sceCdSearchFile:ok]` 8、`[sceCdSearchFile:hex]` 5、`[sceSifSetDma:CALL]` / `[sceSifSetDma:DESC]` 各 13、`[IOP] loaded IRX` 11（`sio2man` / `dbcman` / `sio2d` / 無名 2 / `libsd` / `sdrdrv` / `cdvdstm` / 無名 1 / `mcman` / `mcserv`）、`[gs:gif]` 1、`[gs:prim]` 1、`[gs:texa]` 1、`[gs:kick]` 2、`[sceGsSyncVCallback:set]` 1。tick 行の `dma=1 gif=1 gsw=0 vif=0` は 171 サンプルすべてで不変。
- 解釈: CD 検索・IOP module load・GS 初期化 1 transfer の後、guest は DMA / GIF / GS / VIF を一切増やしていない。G1 の blocker は「boot loop 到達」から「`sub_001CDD40` link walk からの離脱と描画/IO の進行」へ移動した。
- 対戦画面到達・PCSX2 フレーム比較は未実施のまま。G1 達成は未達として扱う。
- 次の docs/static 検証: `sub_001CDC80` / `sub_001CE960` / `sub_0023BCE0` を読み、`sub_001CDD40` に渡される record と key `+0x10` の由来、link field `+0x5E/+0x60/+0x62` の生成規則、`*(gp-0x7BB0)`（slot `0x2FC4C0`）の初期化元を特定する。runtime 変更が必要になる場合は link walk の反復回数と link 値 dump の診断専用実験に限定する。

### R010 link chain hang の原因特定（2026-11-26・診断実験）

- 詳細は `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`。要点:
  - record manager pool pointer `*(gp-0x7BB0)`（slot `0x2FC4C0`）が hang 時点で **NULL**。`sub_001CE6D0(index)` は常に 0 を返し、predecessor search は `idx=0` で無限循環する。
  - `sub_001CDD40` の search には `-1` 終端検査が無い（link 追加側の `sub_001CE1B0` には有る）。
  - pool を生成するのは `sub_001CEC50`（`0x1cec68`）だけ。caller は `sub_00123020` の `0x1231d4` と `sub_0028A190` の `0x28a244`。一方 `sub_00123020` は `0x123120` で `func_27F8E0` を呼んでおり、**manager 生成より先に record 系コードへ到達する**。
  - `sub_0027F8E0` は `func_27F5A0()`（`gp[-0x7AA8] > 0`、slot `0x2FC5C8`）が 0 の間 `func_27F960` / `func_28FAA0` を呼ぶ retry loop を持つ。`func_28FAA0` は `j func_100C10`。
  - `sub_001CFE30(pool_ptr, index)` が `record+0x10 = index` を代入し、`sub_001CEC50` は 192 件（stride `0xEC`）を `+0x10 = 0..191`、`+0x24 |= 8` で初期化する。`key == index` 不変条件は pool 生成後にのみ成立する。
- 実測（`scratch\ps2EntryRunner_run27_diag.txt`）: `[r010:detach] rec=0x380 pool=0x0 key=0x39 parent=0x0 child=0x3e next=0x0 flags=0x8`、`[r010:walk] idx=0 / 384 / -1 / 0 / 0 ...`。tick 2280 以降も pc `0x1cddc4`、`gsw=0 vif=0` 不変。
- 診断実験の性質: `scratch\vendor\PS2Recomp\ps2xRuntime\src\lib\ps2_runtime.cpp` の `dispatchGuestBranch` に観測専用ブロック（上限 detach 12 件 / walk 60 件）を追加し、`ps2_runtime.cpp` だけを増分再ビルドした。**guest 生成物・スケジューラ・制御フローは未変更**。`scratch/` は gitignore 対象のため、この runtime 変更はコミットに含まれない。
- 否証した仮説: 「link の循環」単独では説明しない。NULL pool と終端検査欠落で説明できる。探索 key と chain 内値の不一致も pool NULL の帰結として生じている。
- 未解決: `gp[-0x7AA8]`（`0x2FC5C8`）が 0 以下に留まる理由、および `sub_00123020` の `0x123120` / `0x1231d4` の順序が原本どおりか。
- G1 は未達のまま（対戦画面到達・PCSX2 比較は未実施）。Phase 06 本実装・GGPO 統合・大規模 runtime 改修は未開始。

### R010 completion callback 経路の解明と manager 未生成の特定（2026-11-26）

- 詳細は `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`。要点:
  - callback `0x27F5D0` は `sub_0029C340` が request table `0x364A70 + gp[-0x78D4]*124` の **`entry+0x30`** に保存し、引数は `entry+0x34`。登録には記述子 table `0x3645BC + id*20` の byte `+0` / `+0x13` が非ゼロであることと `ReferSemaStatus`（syscall 0x47）の `count < max` が必要。
  - `entry+0x30` を `jalr` するのは `sub_0029D7D0` だけ。その唯一の caller `sub_0029D7B0` は `while(1) func_29D7D0();` の pump loop で、**`sub_0029B640` の `CreateThread`（syscall 0x20、entry `0x29D7B0`、stack `0x3873F0`、size `0x2000`、priority 4、id → `gp[-0x7D98]`）で生成される**。生成経路は `sub_00123020@0x1230ec → func_27F9B0 → func_27F780 → func_27E860 → func_29B640`。
  - pump は `WaitSema`（0x44）で開始し、`sceSifDmaStat`（syscall 0x76）が**負（完了）**のときだけ callback を起動。`>= 0` なら `SignalSema`（0x42）してやり直す。
  - 実測（run28 / run29）: pump thread は実行され（`source=0x29d7b8`、`activeThreads=4`）、`gp[-0x7AA8]` は `0 → 1`。**callback 未実行仮説は否証**。hang 時点は `produce=2 / consume=2` で未処理要求なし。
  - hang の一段上流: `func_1CEC50` は `sub_00123020@0x1231d4` から呼ばれるが、直後の record 初期化で **manager slot が 0**。`sub_001CEC50` は `func_11F530(0x3E0)`（= `func_11F210(0x3E0, 0x20)`）の返り値を無検査で `gp-0x7BB0` へ保存するため、**確保が 0 を返すと manager が生成されない**。
  - hang 直前: `sub_00122F10`（caller `sub_001234D0@0x123528`）→ `func_1CE770`（dirty flush）が NULL manager の `+0xDC` / `+0xE0` を読み `rec=0x380` を得る。
- 未解決: `func_11F210` が 0 を返す条件（heap 制御 block `0x3088DC` / `0x3088EC` の初期化状態）、`rec=0x380` の出所 offset。
- 変更禁止事項は維持: 初期化順序変更・callback 強制実行・loop 回避・guest 生成物変更は未実施。

### R010 heap 確保失敗の根本原因特定（2026-11-26）

- 修正判断資料: `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`。原因特定まで実施し、修正は未実施。
- 確定した連鎖: `sub_001CEC50 → func_11F530(0x3E0) → func_11F210` 失敗（free list head `[0x3088EC] == 0`）← arena base `[0x3088D0] == 0` ← `func_11F570` の arena 要求 `0x1700000` が `func_28FF40 → func_119830 → func_119858 → func_119CB8(nb=0x1700040)` で 0 を返した。`sys_alloc`（`func_119A60`）/ `func_11C270` / guest `sbrk`（`func_102E60`）には到達していない。
- `func_11F210` の確保アルゴリズムと失敗条件を静的に確定（free list head 0 → 即失敗、`0x11f498` で OOM 報告 `func_11EB00` / `func_105448` / `func_27EE10`）。heap 制御 block の各 field（`0x3088D0` base / `0x3088D4` end / `0x3088D8` size / `0x3088DC` used / `0x3088E8,EC,F0` free list / `0x3088F4,F8,FC` used list）と初期化元 `func_11F570` を確定。
- 初期化経路は原本どおりと確定: `sub_00123020` の `0x123020-0x1231e4` は直線列で `0x1230b4 jal func_120210`（heap init）を飛ばす分岐が無い。
- 移植側の不一致: `SetupHeap(0x39B100, 0xFFFFFFFF)` に対し `Kernel/Syscalls/System.cpp:575-587` が `kDefaultGuestHeapEnd = 0x01F00000` 固定。ゲームの要求終端 `0x39B100 + 0x530000 + 0x1700000 = 0x1FB1100` を収容できない（PS2 本来 32 MB = 0x2000000 なら収まる）。`configureGuestHeap` は `m_guestHeapEnd = base`（サイズ 0）で設定。
- guest `sbrk`（`sub_00102E60`）は cursor `[0x2C4B0C]`（ELF 初期値 `0x39B100`）+ 要求 > `EndOfHeap()` で `-1` を返す。今回は未実行。
- 分類: A（初期化未実行）= 否。B（領域設定の誤り）= 該当箇所あり。C（管理構造の不整合）= 候補（dlmalloc top が bins sentinel サイズ 0）。D（移植側と PS2 の差異）= 確定寄りの候補。E（メモリ不足）= D と表裏。dlmalloc 内部の最終分岐は未確定。
- 修正案（未実施）: `SetupHeap` の `size == 0xFFFFFFFF` を RAM 末尾までとして扱い上限を `PS2_RAM_SIZE` 基準にする（`System.cpp:575-587` の 1 箇所）。実施は別途判断。
- 検証（run30〜run33）: 診断ログ `scratch\ps2EntryRunner_run30_heap.txt` / `run31_sbrk.txt` / `run32_chain.txt` / `run33_unlock.txt`。合格: `[r010:heap-init] want=0x1700000` 実行確認、`[r010:arena] size=0x1700000` 確認、`[r010:dlmalloc] nb=0x1700040` 確認、`sys-alloc`/`hbrk`/`sbrk` 0 件確認、`[r010:alloc-fail]` の `heapBase=0x0 freeHead=0x0 freeCount=1 used=0x0` 確認。失敗点: dlmalloc 内部の分岐と top 実行時値は未観測。

### 技術スタックの暫定確定（R001 実測に基づく是正）

- **C++20 に修正**: PS2Recomp は C++20（MSVC 中心にテスト）・CMake 3.20+・SSE4/AVX。仕様書の C++23 は PS2Recomp と統合する上で利得が確認できないため、**B 採用時は C++20 に合わせる**（Phase 06 で確定）。
- 静的解析: Ghidra（PS2Recomp 推奨手順・ExportPS2Functions.java あり）＋ Capstone。
- 描画: Direct3D 11 は「GS 置換層」として暫定維持。PS2Recomp 側の GS 実装は未完成のため統合利得なし（R001）。
- 通信: GGPO（pond3r/ggpo・MIT）を第一候補。UDP/P2P、必要時リレー。
- テスト: GoogleTest ＋ PS2Recomp 同梱 `ps2x_tests`（repo root で実行すること。#351 指摘）。

## Verification

- 比較表の各評価は R001（PS2Recomp 実測情報）・R007（AC 版・バグ挙動）・R008（GS 改造前例）・R009（GGPO 要件）の確定情報に基づく。
- 2026-11-26 run26 実測: `ps2EntryRunner.exe` + `scratch\extracted\SLPM_666.60` を `background_process` で実行し `scratch\ps2EntryRunner_run26.txt` に保存。合格: tick 12840 到達、`Return target=0x0` 16 件の source 4 種分類、`run:tick` pc 分布（`0x1cddc4` 140 / `0x1cddcc` 42 / `0x297fe0` 5 / `0x12338c` 1）、ログタグ集計（`sceCdSearchFile:ok` 8、`loaded IRX` 11、`gs:gif` 1、`gsw=0` 不変）。失敗点: guest が描画・IO を進められず、停止原因（link chain の実データ）は未特定。
- 2026-11-26 診断実験: `ps2_runtime.cpp` の `dispatchGuestBranch` に `0x1CDD40` / `0x1CE6D0` の観測専用 dump（上限 12 / 60 件）を追加し `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner` で増分再ビルド、`scratch\ps2EntryRunner_run27_diag.txt` に保存。合格: `pool=0x0`（`*(gp-0x7BB0)` NULL）、`idx=0 / 384 / -1 / 0 ...` の循環、`key=0x39` と不一致を実測で確認。失敗点: `gp[-0x7AA8]` が 0 以下に留まる理由は未特定。診断コードは scratch 内のみで git 追跡外。
- 2026-11-26 診断実験2: 同じ block に `0x29B640` / `0x29C340` / `0x29D7B0` / `0x29D7D0` / `0x1CEC50` / `0x1CEBF0` / `0x1CFE30` の観測専用 dump（上限 4〜24 件）を追加。ビルドログ `scratch\build_r010_diag2.log`（exe 56296960 B / 20:28:01）と `scratch\build_r010_diag3.log`（exe 56297472 B / 20:33:45）、実行ログ `scratch\ps2EntryRunner_run28_diag.txt` / `scratch\ps2EntryRunner_run29_diag.txt`。合格: pump thread 実行（`source=0x29d7b8` 3 回、`activeThreads=4`）、`gp[-0x7AA8]` の `0→1`、`mgr-create source=0x1231d4 mgrBefore=0x0`、`rec-init mgr=0x0`、`mgr-destroy 0 件`。失敗点: `func_11F210` が 0 を返す理由は未特定。callback 未実行仮説は否証。
- 未確定: G1/G2/G4 の実測（ISO 未受領）。方式 D の PCSX2 決定論性は未検証。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除（方式確定まで保留）
- [x] `decisions/2026-11-26-provisional-architecture-b-with-gates.md` を作成
