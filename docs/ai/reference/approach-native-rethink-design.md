# アプローチ根本見直し設計 — ネイティブ移植の強みを活用する（2026-12-17）

状態: **調査＋設計（コード変更なし・run なし・probe 計画のみ）・採用・方針転換はユーザー判断**
作成: 2026-12-17（ユーザー指示・stall 検証 Phase 1〜4 と並行の調査・設計のみ）
タスク: `docs/ai/tasks/2026-12-17-approach-native-rethink.md`
統合: `reference/save-redesign-candidates.md`（save 側候補 a〜g・本 doc はアプローチレベル＝semantic state／サブシステム切り離し／step 削減／gate 移行／ソース管理／可読性）。save 側の評価は同 doc を正とし、本 doc は参照・補強する。
材料: `tasks/2026-12-15-perf-investigation.md`（run7 [step-prof] 分解・run8b C3・item2 v3 baseline）／`tasks/2026-12-16-perf-shortfall-candidates.md`（save 内訳・REMAINDER_PROF・IR1乖離 signature）／`reference/ggpo-rollback-design.md` §5・§12.1（save scope 正典）／`reference/ps2-performance-baseline.md`（GS/IOP/scheduler 構造）／nested repo・main repo 実物照合（本調査）。

## 0. 結論（1 行）

ゲスト↔ランナーのデータ交換は**既に複数チャネルで実在**（共有 rdram ポインタ・pad backend 注入・save/load callback・関数登録 table・stub）ため semantic state 抽出は既存チャネル乗車で実装可能（採用確度・中）; 一方 **depth 3/7 の律速は step 6.25ms**（save=0 でも depth 1 上限・save-redesign §3 確立）で、step 側の縮小には **post-C1 再プロファイリング（run7 observer 再利用・env ゲート）が最初 probe** — サブシステム切り離し（IOP gate 候補 0.45-1.8ms/F・pre-C1 basis）と guest ホットパスの sizing をこれに依存させる。エミュレータ基準の save 微調整は上限実証済（最良組合せ ~0.4ms/F でも step+save ≈6.65ms ≫ 4/2ms）→ 候補選定基準を「ネイティブ強みを使うか」へ更新する。

## 1. 前提と現行数値（一般基準との比較）

- 一般 rollback 格ゲー: state **10〜50KB**・step+save **~2ms/frame 以下（depth 7）〜~4ms/frame 以下（depth 3）**・再実行バースト 16.67ms 予算内。
- 現行（.104・online battle・現行 exe）: step **6249us/F**（post-C1 adopted battle avg）＋save **1208-1235us/F**（r3/rmd_ctl）≈ **7.47ms** ＋その他 ~0.9ms ≈ steady ~8.4ms（ユーザー背景値・save-redesign §1.4 で item2 v3 9.6−C1 0.95≈8.65ms の推定整合に更新済）。state: delta entry **~7.06MB**・ring N=10 ~0.44GB（理論値）→ **MB 級（一般基準の ~100-700 倍）**。
- burst モデル: (D+1)×(step+save) ≤16.67ms → 現行 depth 1 のみ（D=1: 14.9ms ぎり／D=2: 22.4ms ✗・ユーザー観測「depth 1 がやっと予算内・depth 3〜7 でカクつく」と一致）。
- **save=0 でも depth 1 が上限**（(D+1)×6.25 ≤16.67 → D ≤1.66・save-redesign §3）→ **step 側が硬い律速**。depth 3 には step ≤3.67ms（save 0.5 前提・-41%）／depth 7 には step ≤1.58ms（-75%）が必要。
- ノートPC級目標（既往）: .104 CPU 側 ≤8.3ms（2x 仮定）— item2 v3 実測 steady ~9.6ms（pre-C1）→ C1 adopted で ~0.95ms 削減（wall A/B・t≈6）。

## 2. ゲスト↔ランナー データ交換の実態（ユーザー確認事項A・実物照合）

**結論: 交換は既に複数チャネルで実在し、semantic state 抽出は既存チャネル乗車で実装可能。**

| チャネル | 実態 | 証拠（file:line） |
|---|---|---|
| **同一プロセス＋共有 rdram** | guest rdram は host バッファ（同一プロセス内ポインタ）。runner は rdram を**直接読書** | `runtime.memory().getRDRAM()`（main.cpp:783）・scene enum **0x30bfc1 quad 直読**（stride 0x10・整合検査・main.cpp:784-793）— battle 窓検出（scene==2）／battle end（scene!=2・main.cpp:2235）／D2 arm/disarm／entry gate がすべて this チャネル |
| **入力注入（host→guest）** | runner → **pad backend 注入 mask** → guest pad 読取が消費。frame-locked（guest 実行前に両 store・torn pair なし） | `fi.buttons/buttons2/useButtons2`（ggpo_session.cpp:771-773 forward／1430-1432 re-sim）→ `_runtime.step(fi)`（:1441）→ `padBackend().setInjectedMask(frame.buttons)`＋`setInjectedMaskP2(frame.buttons2, useButtons2)`（ps2_runtime.cpp:7222-7228・§14.2 readState top priority） |
| **save/load callback** | GGPO callback → runtime saveState/loadState → **GameState 構造体（full machine・§12.1 scope）** | onSaveGameState/onLoadGameState（ggpo_session.cpp）→ ps2_runtime saveState/loadState（restoreStateExceptRdram ほか） |
| **関数登録 table** | **507,089 slot** の function table（生成＋スクリプト追記・r004）＋syscall/stub 置換（guest pad API 等を host 実装へ置換済）＋dispatchGuestBranch（missing target 処理） | register_functions.cpp（`g_ps2RecompiledFunctionTable[507089]`・GeneratedFunctionTableInitializer）／perf-baseline §5.3（`0x29A3C8 → scePad2Read` 等 stub 置換実例） |
| **state transfer codec** | charselect 同期チャネル（GameState ファイル codec・TCP event-order） | state_dump.{h,cpp}（runner_sources・nested repo exception tracking） |

- **guest 側からの runner への「通知」チャネルは scene 直読が唯一の構造化観測**（他は checksum/rollback ログ等 host 側観測）。semantic state 抽出は scene 直読の拡張（addr↔意味対応表の拡張）として位置づけが自然。
- 構造体化した state の save/load は**既存改修の流用が可能**（§3.4 流用評価表）。

## 3. 観点1: セマンティック state 抽出

### 3.1 現行 save scope（full machine）との対比

- 現行: §12.1 確定 scope = **full machine**（guest RAM 32MB＋scratchpad・EE CPU context・EE scheduler・IOP フル状態・DMA queue/VIF・GS レジスタ＋コマンド進行・VU1・guest heap 制御 block・RNG・演出カウンタ・アニメーション/隠しカウンタ）。non-game: レンダラ状態/テクスチャ LUT/音声データ/コードセグメント/GS raster 出力ピクセル/UI 状態（§5.3）。
- semantic 抽出の狙い: **対戦の決定論に必要なゲーム状態**（キャラ位置・体力・タイマ・入力履歴・乱数状態等）のみを save/load し、机械的サブシステム（IOP audio・SPU2・GS presentation 側等）は freeze/stub（観点2）とセットで scope を縮小する。
- **重要な相乗**: rdram dirty marking **917us/frame（~229K RDRAM write/frame・run8b C3 実測）** は rdram 全域 marking → semantic 領域限定 marking なら縮小可能（delta-save 意味論は維持・C3 の「OFF/弱体化不可」は全域 marking の話であり、scope 縮小は別機構）。full base 32MB copy（amortized 408.6us/F）も active 領域限定へ縮小余地。

### 3.2 領域・変数の特定方法（漏れ検出は §3.3）

1. **差分観測（既存データ・最安）**: IR1 rdram dump（7 frame×2 seat×32MB・latched 乖離 **~360B・6 BSS ページ 0x309000-0x30AFFF/0x316000/0x35D000-0x35F000-0x360FFF**・first 0x3099F8・ミラー入替構造）は**対戦クリティカル状態の所在を既に示す**（乖離する＝match 状態である領域）。既存 dump 解析で開始可能（新規 run 不要）。
2. **dirty page 分布（probe 同梱）**: 183 pages/frame（0.75MB）の**ページ分布未計測** → 毎 frame の active 状態集合を特定（step 分解 probe と同一 run で計装可能）。
3. **checksum 範囲絞り込み**: rdram をサブレンジ分割 hash → 乖離 onset の範囲特定（bisect ツール pattern 既存・IR1b/bracket2 の onset bracket 手法流用）。
4. **静的解析（Ghidra）**: BSS グローバルの symbol 化（IR1 4領域は previously 見送り＝headless 工数が cheap でない・**state 抽出の要的領域に絞れば再評価価値あり**・推測は推測と明記）。
5. **既知の構造情報**: record manager **0x2FC4C0**（record 236B・link +0x5E parent/+0x60 first child/+0x62 next sibling）＝ゲームオブジェクト状態の所在・scene enum 0x30bfc1・dlmalloc 0x2C7ED8/game allocator 0x3088D0（`reference/mandatory-addresses.md` — 2026-12-18 AGENTS.md から移設）。

### 3.3 漏れの検出（移行期完全性検証・ユーザー要求）

- **並行比較（漏れ検出器）**: 新方式（semantic save/load）と現行 full snapshot を**並行保持し checksum 照合** — semantic hash 一致かつ **full checksum 不一致＝scope 漏れ**（領域特定へ差分）。移行期は full save も並行実行（perf 利益は検証期間 after・ユーザー要求の「漏れを検出する手順」）:
  1. semantic scope v0 定義（保守的: rdram ゲーム領域＋EE ctx＋sched＋RNG＋heap 制御 block）→ semantic hash 計算（observation only・save scope 不変）。
  2. 並行照合 run: 毎 save boundary（または N=10 周期）で semantic hash と full rdram checksum の両方を記録 → 乖離検出時に**どちらが先か**で漏れ/非漏れを弁別。
  3. semantic save/load 実装（env ゲート）→ A/B: 新方式 load 後の full checksum が現行方式と一致すること（ leak 不在）を gate 化。
  4. 周期 checksum N=10（decisions/2026-12-16-periodic-checksum-n10-design・方針採択済）を恒久バックストップとして併用。
- **決定論ゲートとの関係**: 現行ゲート（rdram checksum・drift 0・gate hash 0x15adf9999b186a51・cross-run 一致）は**移行中は維持**（full checksum を正とし semantic hash を追加観測）→ 漏れ検出期間経過後に semantic gate 主軸へ移行（§5 観点4）。

### 3.4 overlay vs 抽出コピー（両形態比較・ユーザー要求）＋流用評価

| 形態 | 長所 | 短所・リスク |
|---|---|---|
| **overlay（アドレス対応ビュー）** | ゼロコピーで観測/hash 可能（scene 直読の拡張）・extract 漏れが構造的に起きない（ライブ領域を直接参照） | **per-frame 履歴不可**（ring slot はコピー保持が必要・overlay はライブメモリ参照のみ）→ rollback 履歴に不能・ポインタ間接状態（指し先去り先の状態）を VIEW で捕捉できない・guest heap ポインタは heap 状態（scope 内）の決定論的復元で有効性維持 |
| **抽出コピー（extracted copy）** | ring 履歴可能（slot ごとのコピー）・save/load が struct 操作に単純化・hash/codec 流用容易 | **抽出漏れ risk**（フィールド見落とし→漏れ検出器 §3.3 で担保）・抽出コスト（KB-MB 級 ~us・full base 32MB→active 領域で縮小）・ポインタフィールドは heap 復元整合が前提 |
| **推奨: hybrid** | **ring/history は抽出コピー**（slot shrink の主効果）＋**観測/hash/漏れ比較は overlay ポインタ**（ライブ領域直接） | 両形態の管理（scope 定義の単一源＝対応表） |

**流用評価（ユーザー要求: 流用できる部分／新規に要る部分）**:

- **流用（変更不要または小改修）**: GGPO callback（onSaveGameState/onLoadGameState シグネチャ不変・内部実装のみ変更）／ring buffer（slot が GameState を保持する構造はそのまま・size のみ縮小）／checksum・hash 関数群（r011Hash*・scope 縮小のみ・**hash coverage check ツールは EXCLUDED_FIELDS 更新要**（現行 {rdramDeltaEncoded, rdramDirtyPages, rdramDirtyData, remDeltaMask}））／state_dump codec（charselect transfer・semantic 版への拡張は小）／itrace・SeatLog・stall-diag（検証・観測はそのまま流用）／決定論ゲート機械（drift/cross-run/gate hash・移行中は維持）。
- **新規に要る**: semantic scope 定義（addr↔意味対応表＋フィールド一覧）／抽出・復元コード（overlay→copy・copy→apply）／漏れ並行比較（§3.3・full save 並行）／フィールドレベル決定論監査（field 単位の gate）／（IOP gate 併用時）IOP freeze 状態の handling（観点2）。
- **delta-save との両立**: dirty tracking は rdram ページ粒度（既存）→ semantic 領域のページ集合に限定すれば意味論維持で縮小（C3 の「marking 917us は delta-save 不可避」は**全域 marking の話**・scope 縮小は別機構・ただし delta-save の正しさ破壊禁止は不変）。

### 3.5 効果見込み・規模・リスク・確度

- **効果推定**: full base amortized **408.6→~50-100us/F**（32MB→active 領域・見積り・領域特定 probe 要）＋state **7.06MB→~1-3MB**（見積り・REMAINDER_PROF volatile 4.0MB のうち spu2/owned は save-redesign e-1/f-1 で別途削減・rdram dirty 0.75MB は semantic 領域で縮小）＋dirty marking **917us/F の縮小余地**（semantic 領域限定 marking・見積り・C3 静的解析の ~4ns/write×write 数縮小）。save 単体 ≤0.5ms への寄与は save-redesign §1.3 の組合せに包含（重複計上しない）。
- **実装規模**: **M-L**（scope 定義＋抽出/復元＋漏れ検出器＋監査・段階移行 §6）。
- **決定論リスク**: **中**（scope 完全性の証明が要る→漏れ検出器 §3.3＋移行中 full checksum 維持で担保・自己判断で scope を縮めない）。
- **採用確度**: **中**（機構は健全・既存チャネル乗用・IR1 乖離 signature で領域手がかり強い・ただし scope 完全性未証明＝probe 必須）。
- 出典: §2 チャネル／§3.2 特定方法／save-redesign §1.1-1.3（save 内訳・上限）／perf-investigation run8b（917us・229K writes）／ggpo-rollback-design §5・§12.1（scope 正典）。

## 4. 観点2: サブシステムのネイティブ置換・切り離し

### 4.1 C1 前例（遅延評価機構・adopted）

- C1 = EE タイマーの遅延評価（scope=all・flush mask=31）: **wall 0.95±0.16ms/F**（A/B 3+3 交互・t≈6 有意）・決定論ゲート全 PASS（flip ゲート3本＋cross-run 16496/16496）→ adopted（decisions/2026-12-16-c1-adoption-default-on.md）。機構は「**作業の遅延**（削除ではない）・flush 時 mask=31 で exact 再現」→ **同種の遅延/gate 機構が step 側に他にあるか**が本観点の課題。
- 前例の教訓（deep decomposition）: advanceEeTimers は **per-call 固定費主体**（36,500 calls/frame×~64ns: IPU 41%/GIF FQC 27%/timer loop 30%・eeCycles 比例作業なし）→ 遅延化で per-call 費を flush へ集約して削減。C2（GIF FQC pointer cache）は **構造的に安全実装不可**で却下（unordered_map の restore/clear で無効化・dangling risk）。

### 4.2 step 内訳の最新実測（run7・pre-C1・dev probe・[step-prof]）と post-C1 の未計測

| 成分 | run7 実測（pre-C1・dev probe） | post-C1 adopted（現行） |
|---|---|---|
| step 合計 | 7831us（seat1・instrumentation 込）/ 判定 baseline 7066us（item2 v3・本番） | **6249us**（battle avg・現行 exe） |
| advanceEeTimers（checkpoint 経由） | **~2.3ms/frame（~30%）**・36,500 calls×~64ns | 遅延化済（per-call check ~1-2ns＋flush amortization）→ **~0.07-0.1ms/F 級**（推定・未計測） |
| iopFlush（advanceIopEeCycles） | **0.45-1.8ms/frame**・~450 calls×1-4us（seat2 は rollback 多く高い） | **未計測**（C1 は EE タイマーのみ・IOP は不変） |
| dispatch（dispatchGuestBranch） | ~10,200 calls/frame（count のみ・timing 未計装） | 未計測 |
| dirty marking（rdram 全域） | **917us/frame（~12%・~229K writes×~4ns）**（run8b A/B・delta-save に必須・C3 却下: 安全削減 >0.5ms 機構なし） | 同（不変・delta-save 必須） |
| guest 実行（再コンパイルコード） | 残部 ~3.7-5ms（**未分解**・C4「guest 実行の大半・削減困難」旧記録） | **未分解**（post-C1 再プロファイル必須＝flag 済未実施） |
| DMA/GIF/VIF 処理・GS frontend | 未計装 | 未計測 |

→ **post-C1 adopted の step 再プロファイリングは未実施**（perf task が「C1 adopted 後の再プロファイル必須」と flag 済）＝ **最初の probe**（§8）。

### 4.3 同種の大物候補（C1 類の遅延/gate 機構）

1. **IOP 分離/gate（最有力候補・probe 要）**: iopFlush 0.45-1.8ms/F（pre-C1 basis・post-C1 未計測）＋remainder の iopState 大部（iopSubsystem 680us/save の iop.ram 2MB＋owned 2MB＋spu2.ram 2MB 等）。**対戦ロジックへの necessary 性**: 入力は host 注入（pad backend・§2）で guest pad 経路は stub 置換済・MC は window 外（§12.8 確定: rollback は battle 窓限定・MC アクセス窓外）・battle 中 RPC は audio（libsd/SPU2）中心の**仮説**（未検証・推測と明記）→ **battle 窓で IOP を freeze/gate できれば step 0.45-1.8ms＋save iopState 削減**（iopState は static 化 → remainder skip 候補にもなる）。**probe**: battle 窓の RPC 呼び出し頻度・方向・内容計測（audio 以外があるか＝EE 状態へ影響する RPC の有無）＋IOP 実行時間計測。リスク: RPC が EE 状態へ影響する経路（iop.ram 経由等・ac-style 候補1「iop.ram 省略不可」の知見）を取りこぼすと乖離 → 決定論ゲート必須。
2. **SPU2/音声**: spu2.ram 省略は save-redesign e-1（probe 計画済・IRQ 影響解決済）。step 側 SPU2 mix コストは**未計測** → step 分解 probe に含める。audio は match 状態非関与の想定（spu2.ram は audio 専用・checksum 対象外）だが、**step 側での音声処理の guest/IOP 経由影響は未検証**（推測）。
3. **GS frontend コマンド処理**: GS raster は async（GS thread・gsVram save=0 P1a）→ frontend（EE thread 側コマンド処理）コスト未計測 → probe 含める。GS 描画は presentation（§5.3 non-game）だが guest 可視コマンドインターフェース状態（FIFO position/status）は保存対象（§12.1）。
4. **guest ホットパス native 置換**: 残部 ~3.7-5ms（pre-C1・未分解）の大半が guest 実行（per-instruction 変換: 1命令=1 C++ 文＋ctx->pc store（P5「除去困難・dispatch/interrupt/rollback 要」）＋macro）。**ホットパス profile（ Which guest functions dominate step time）が未実施** → 機構別: (a) codegen 品質改善（再コンパイル生成器 ps2xRecomp 側・upstream 干渉 risk）, (b) ホット関数の native 置換（mechanical 等価な host 実装へ置換・**behavior-identical 証明必須**（checksum gate）・**旧禁止「生成済み guest コードの変更」との関係はユーザー判断**（§9 注記））, (c) per-instruction store 除去（P5・困難）。
5. **DMA/GIF/VIF・scheduler**: stall 処理/DMA chain/checkpoint（kGuestDispatchCycles=8・決定論 safe point）— 決定論機構に直結、削減は高リスク（C1 機構的発見: kGuestDispatchCycles 変更は batching でなく scheduling 効果・guest 進行影響不可避）。**probe での計装のみ**（削減は個別判断）。

### 4.4 効果推定・規模・リスク・確度（候補別）

| 候補 | 効果推定（数値と根拠） | 実装規模 | 決定論リスク | 採用確度 |
|---|---|---|---|---|
| IOP 分離/gate | step **0.45-1.8ms/F**（run7 pre-C1 basis・post-C1 未計測）＋save iopState 削減（remainder 680us の大部・static 化） | M | **中〜高**（battle RPC が audio-only の仮説未検証・iop.ram 経由 EE 影響経路の網羅要・ゲート必須） | **中〜低**（probe 結果次第・仮説の裏取りが先） |
| guest ホットパス native 置換 | **unknown**（ホットパス profile 未実施・C4 旧記録「削減困難」は旧禁止スコープ） | 関数毎 S〜L | 中（behavior-identical 証明＝checksum gate＋漏れ検出） | **低**（profile 要・1 関数毎のコスト高） |
| GS frontend 分離/遅延 | 未計測（probe 要） | 未定 | 中（guest 可視コマンド状態の整合） | **低〜中**（計測次第） |
| SPU2 step 側 | 未計測（probe 要・save 側は e-1） | 未定 | 低〜中（audio のみ乖離想定・未検証） | **低**（計測次第） |
| codegen 改善（upstream 側） | 未計測 | L | 高（upstream 干渉・全 guest コード再生成） | **低**（upstream 更新との整理が先・§7 manifest） |

## 5. 観点3: step 自体の削減（内訳と目標到達性）

- **最新実測で確定しているもの**: run7（pre-C1・dev probe）＝advanceEeTimers ~2.3ms（30%・C1 で遅延化済）＋iopFlush 0.45-1.8ms＋dispatch ~10,200 calls（timing 未計装）＋dirty marking 917us（run8b・delta-save 必須）＋guest 実行残部 ~3.7-5ms（未分解）。**post-C1 adopted（現行 6249us）の内部比率は未計測**（再プロファイル必須 flag 済）。
- **削れる部分（native 置換・遅延・gate で削れる候補）**: advanceEeTimers 作業（C1 済・0.95ms 実現）／iopFlush（IOP gate 候補・0.45-1.8ms pre-C1 basis・probe 要）／guest ホットパス（native 置換・profile 要・unknown）／GS frontend（未計測）。
- **削れない部分（決定論・rollback に要る）**: ctx->pc per-instruction store（P5・dispatch/interrupt/rollback 要）／scheduler checkpoint（kGuestDispatchCycles=8・決定論 safe point・変更は scheduling 効果で guest 進行影響不可避）／DMA/VIF 状態処理（guest 進行）／RNG・heap 状態／dirty marking（delta-save 必須・C3: 安全削減 >0.5ms 機構なし・semantic 領域限定 marking は §3.1 の相乗として別計算）。
- **目標到達性**: step+save ≤4ms（depth 3）= step ≤3.5-3.67ms 必要（save 0.4-0.5 前提・現行 6.25 の **-41〜-44%**）。IOP gate（0.45-1.8ms）のみでは不足（6.25-1.8=4.45ms  Still >3.67）→ **guest ホットパス/残部の分解と削減が必須**（probe 後 sizing）。≤2ms（depth 7）= step ≤1.58ms（-75%）→ **codegen/native 置換の構造的削減が必要・遠い・確度低**。
- **save=0 上限**: depth 1（§1・確立済）→ step 律速を再確認。

## 6. 観点4: 決定論の担保方法の変更（gate 移行）

- **現行ゲート**: rdram checksum（32MB FNV・**本番は遅延化され実質ゼロ**（checksum 15us・item2 v3・bbcc266）／診断 run は 2413-2451us）＋drift 0＋entry gate hash（0x15adf9999b186a51@5505）＋cross-run 完全一致＋state hash（ram+ctx+sched+parts・r011）＋hash coverage check（GameState fields == XMacro fields・EXCLUDED_FIELDS 除外）。
- **semantic gate への移行**: semantic state hash（scope KB-MB → **per-frame 現実価**（~us-ms 級・32MB FNV 2413us 比））を主 gate へ。ただし**移行期は full checksum を正とし semantic hash を追加観測**（§3.3 漏れ検出器: semantic 一致＋full 不一致＝scope 漏れ）。
- **置き換え手順**: (1) semantic hash observation only（判断基準不変）→ (2) 漏れ検出検証期間（semantic vs full 並行照合 N runs・乖離なしを確認）→ (3) semantic gate 主軸＋full は周期バックストップ（周期 checksum N=10・decision 採択済）→ (4) 旧 full gate は診断用へ降格。
- **流用**: r011Hash* 関数群／r011_state_hash_compare.py／hash coverage check ツール（EXCLUDED_FIELDS 更新）／entry gate 機械（scope のみ変更）。
- **規模 S-M・決定論リスク低（並行検証で担保）・採用確度中**（機構は単純・検証コスト＝並行照合期間）。

## 7. 観点5: 段階移行計画（env ゲート並行実装＋A/B）

**原則: 全新機構は env ゲート・既定 OFF＝現行挙動 bit-identical**（stall 実装前例「本番パス byte-identical（E/F OFF 時）」・nested 506d33b）。現行方式を壊さず並行実装→A/B 比較。

| Phase | 内容 | 実装規模 | リスク | 検証方法 |
|---|---|---|---|---|
| **0 probe** | step 分解再プロファイル（post-C1・run7 observer 再利用）＋IOP RPC トラフィック＋dirty page 分布（**同一 run 同梱**・env ゲート計装） | S | なし（観測のみ・挙動不変） | 決定論ゲート不変（OFF 時 bit-identical）・計装 overhead 報告 |
| **1 semantic scope v0＋hash 並行観測** | scope 定義（保守的: rdram ゲーム領域＋ctx＋sched＋RNG＋heap）→ semantic hash のみ log（save scope 不変） | S-M | なし（観測のみ） | 漏れ baseline（semantic vs full 相関） |
| **2 semantic save/load（env ゲート）** | 抽出コピー save/load 実装（hybrid §3.4）→ A/B（save/load cost＋決定論ゲート: semantic hash＋full checksum 並行） | M-L | 中（scope 漏れ→漏れ検出器で担保） | A/B: 新方式 load 後 full checksum 一致 gate＋漏れ検出期間 |
| **3 サブシステム切り離し** | IOP gate（probe 結果→実装・env ゲート）→ step A/B | M | 中〜高（RPC 経路網羅・ゲート必須） | 決定論ゲート（checksum/drift/gate hash）＋RPC 監査 |
| **4 gate 移行** | semantic gate 主軸＋full 周期バックストップ→旧 gate 診断降格 | S-M | 低（並行検証済） | 漏れ検出期間経過後の移行判定 |
| **5 cleanup（任意）** | legacy scope 縮小・旧経路整理 | M | 中 | 全ゲート再実行 |

- **実行タイミング**: probe（Phase 0）は **stall Phase 1〜4 の後**（.104 runner 直列・local runner 同時 1 本・perf 判定は .104 のみ）。Phase 1-4 完了＋P2（.114）完了後。
- **各 Phase の判断**: 採用・着手はユーザー判断（自己判断しない・probe 実装自体もコード変更＝実装行為で承認要）。

## 8. 観点6: やらないことの明確化＋候補選定基準の更新

- **エミュレータ基準の save 微調整は目標に届かない（数値）**: 微調整upper bound = save-redesign §1.3 組合せ（f-1+e-1+e-2+N=60/a）で **save ~0.4ms/F** → step+save ≈ **6.65ms** ≫ 4.17ms（depth 3）≫ 2.08ms（depth 7）。**save=0 でも depth 1 上限**（step 6.25ms）。個別: remainder delta net≈0（実測・非既定化決定）／#1 +0.080 BELOW（実測 2 sample）／N=30 +0.064／dirty marking 917us は delta-save 不可避（C3・安全削減 >0.5ms 機構なし）／C2 却下（GIF FQC cache 構造的 unsafe）／圧縮・並列 memcpy・coalescing・EE/IOP 並列・VirtualProtect は棄却理由成立（save-redesign §2-g）。
- **候補選定基準の更新（提案・判断はユーザー）**: 今後の候補は「**ネイティブ移植の強みを使うか**」で判定 — semantic state 抽出／サブシステム切り離し（IOP gate 等）／遅延評価機構（C1 類）／guest ホットパス native 置換＝**強みを活用**（主軸）／save 直列化の微調整（delta・圧縮・並列・頻度）＝**強みでなく上限実証済**（二次・save ≤0.5ms は到達可能だが depth に届かない）。
- **C1 前例の意義**: 遅延評価機構（作業の遅延＋flush 時 exact 再現）で 0.95ms/F 実現 → **同種の遅延/gate が step 側に他にあるか（IOP・GS frontend・guest ホットパス）が main 線**（観点2/3・probe 依存）。

## 9. 可読性改善（ユーザー確認事項B）

- **現状**: 生成コードは per-instruction 変換（1命令=1 C++ 文＋元命令メモ comment＋`sub_ADDR_0xaddr` 命名＋block 再入場 switch・part_016 サンプル実物確認）— **~2.29M 行（17 parts）**・意味（変数名・構造体・意図）は読みづらい。一方命令レベルの comment（アドレス＋元命令）は完全。
- **全体書き直し: 費用対効果で不可** — 2.29M 行・behavior-identical 証明不能・**再生成との矛盾**（ps2_recomp.exe＋TOML config で再生成すれば上書き・reference/ps2recomp-scratch-environment.md §0.1）。
- **段階的改善（推奨・ユーザー指定スコープ）**: 対戦ロジック・state 抽出・ホットパスに限定 —
  1. **addr↔意味対応表（docs 層）**: guest アドレス→意味の対応表を docs/ai/reference に整備（既存 pattern: guest-heap-allocator-layout.md・record manager・scene enum）。**Ghidra symbol 化＋人手確認**（IR1 4領域は previously 見送り＝headless 工数が cheap でない・state 抽出の要領域に絞れば再評価価値あり）。**推測は「推測」表記・確定扱いしない**（global 規約）。
  2. **構造体への切り出し（hand-written 層）**: record 236B layout 等は runner bridge（hand-written・nested repo exception tracking）側で struct  view を定義可能 — **生成 parts は手編集しない**（再生成で消失・ユーザー条件）。
  3. **関数/変数の意味付け（命名）**: hand-written 層のみ（生成 parts の命名変更は再生成矛盾＋2.29M 行）。
  4. **ホットパス native 置換（観点2.4）**: 可読性改善と速度化が重複（等価 host 実装へ置換）。
- **挙動不変が前提（ユーザー条件）**: 対応表・命名（docs/hand-written 層）= bit-identical 想定（compile 影響なし）／構造体切り出し・native 置換 = **behavior-identical 証明必須**（決定論ゲート: checksum 一致・drift 0・gate hash 通過＋漏れ検出器 §3.3）。改変前後でゲートを通す手順を各改変に添える。
- **ソース管理との関連**: hand-written 層の改変は nested repo exception tracking（ggpo_session 等）または runner_sources mirror に乗せる（§7 棚卸し）。生成 parts の手編集は禁止（再生成消失 risk・ユーザー条件「手編集が再生成で消える形にしない」）。

**addr↔意味対応表 調査結果（2026-12-17・監視側指示「可読性対応表作成」・調査のみ・表本体未作成）**: 利用可能ソース実物確認 = (1) **register_functions.cpp** `g_ps2RecompiledFunctionTable[507089]`（slot→`sub_ADDR_0xaddr` 記号＋comment addr・base 0x100008/end 0x2ef34c・duplex 保全 synced）＝ addr→symbol 主要ソース。(2) **Ghidra symbol**（ghidra-ee-environment.md・`sub_` 命名の由来）。(3) **生成 parts コメント**（per-instruction 元命令＋アドレス・part_016 実物確認）。(4) **既存 layout 文档**（guest-heap-allocator-layout.md・hk-idx-container-layout.md＝addr→意味の pattern 例）。手法 = Ghidra symbol 化＋人手確認（**推測は「推測」表記・確定扱いしない**）。スコープ = **state 抽出要領域／ホットパス限定**（領域選定は probe の dirty 分布＋dispatch histogram＝主線 step 1 結果に依存）。**表本体（Ghidra symbol 化＋人手確認）＝後続**（大工数・タイミング/スコープはユーザー判断・probe 結果依存）。

## 10. ソース管理棚卸し（ユーザー条件・ゲストコード改変の前提）

### 10.1 現行状態（実物照合・2026-12-17）

> **訂正（2026-12-17 棚卸し検証・詳細 §10.3）**: 下記「HEAD 506d33b」は superseded（現行 **bf3d4ce**・probe 計装 commit・346 tracked 不変）。下記「register_functions.cpp … nested repo は gitignore 除外・main repo mirror のみ tracking」は**不正確** — 実物検証で **nested repo にも tracked**（ls-tree HEAD＋506d33b 両方 blob b317de0・73092 行・mirror と同期）。理由: 過去 commit（05dc8eb/385e2fa 作業ツリー保全）で追跡済で、その後の .gitignore :29 `src/runner/*` は **tracked file に effect しない**（gitignore は untracked のみ影響）→ tracked 維持。よって duplex 保全（mirror のみではない）。

- **nested repo**（`scratch/vendor_unified/PS2Recomp`・HEAD **506d33b**・**346 tracked**・working tree **clean**・origin=`ran-j/PS2Recomp`（upstream））: 手写し runner ソースを **tracked**（.gitignore exception: ggpo_session.{h,cpp}・ggpo_wsa・charselect_sync・state_dump）＋フレームワーク＋**生成器（ps2xRecomp/ps2xAnalyzer）tracked**。**生成物は除外**（.gitignore: ps2_recompiled_functions.cpp・register_functions.cpp・generated/・include/ps2_recompiled_*.h）。**自前 commit は local のみ**（upstream へ push しない・spec）→ 上流と自前改変の分離が commit 履歴で保持済（`git log origin/main..HEAD` = 自前改変一覧）。
- **main repo**（1370 tracked）: `runner_sources/` mirror **55 files**（generated 17 parts＋runner 手写し subset＋vendor_runtime 15 files）— push 対象（decisions/2026-12-14-push-scope-source-retain.md・ユーザー確定）。**stale**: ggpo_session.cpp/h がビルドツリーより **621/133 行遅れ**（506d33b stall＋dc20313 delta＋5e81cc4 prof＋23884a6 itrace 未反映）・**main.cpp**（506d33b の 136 行）・**ps2_runtime.cpp/h**（dc20313/5e81cc4/8d2feaa）も未反映。**generated 17/17 はビルドツリーと同一**（無変更）✓・register_functions.cpp 同一 ✓。
- **カバレッジ gap**: dc20313（remainder delta）が変更した **iop_* 7 ファイル**（iop_memory.{h,cpp}・iop_emulator・iop_subsystem・iop_state.h 等）は runner_sources mirror に**含まれない**（vendor_runtime subset 15 files のみ）→ IOP 改変は nested repo commit にのみ保全（mirror 外）。
- **register_functions.cpp**: 507,089 slot・**生成 base＋スクリプト追記**（r004_apply_dispatch_entries_v2.py）— nested repo は gitignore 除外・**main repo mirror のみ tracking** → 単一保全点（現行同期済）。再生成時: r004 apply スクリプトが追記を再適用（再生成手順に含める必要）。
- **再生成手順**: 文書化済（`reference/ps2recomp-scratch-environment.md` §0.1: `ps2_recomp.exe tools\analysis\config\ps2recomp_hokuto.toml`（＋skip2/analyzer config）・生成器は nested repo tracked・config は main repo `tools/analysis/config/` tracked）。**再生成は generated parts を上書き** → parts 内手編集は消失（**現行: parts 手編集なし**・17/17 同一で確認）。
- **未コミット改変**: nested clean ✓・main repo tracked ソース clean ✓（本調査の doc 変更は commit 対象・291 untracked は既存雑多ファイル（runner_config/watch json・logs・.bak 等）・非ソース・クリーンアップは本タスクスコープ外）。

### 10.2 ユーザー条件への適合と整備計画（不足分）

| 条件 | 現行状態 | 整備計画（判断はユーザー） |
|---|---|---|
| 改変はソース管理下・パッチ/差分追跡・再生成で再適用 | nested repo commit = パッチ履歴 ✓・parts 手編集なし（再生成安全）✓ | **生成 parts の手編集を禁止し hand-written 層（runner bridge/stub/登録）へ寄せる**（既存運用の明文化） |
| 改変ごとに「対象/理由/差分/決定論影響/切り戻し」記録＋env ゲートで無効化 | stall 実装が前例（commit message に機構・gate・rollForward 記録・全 env 既定 OFF）✓ | 同パターンを semantic scope/IOP gate 等へ拡張（env ゲート既定 OFF 原則） |
| commit+push 同時・ソース必須（generated 含む）・除外は ISO/素材/build のみ | runner_sources generated 17＋手写し tracked ✓・push 対象確定 ✓ | **mirror stale 是正**（snapshot_runner_sources.py 再同期・タイミングはユーザー判断: push 時 vs milestone 時 — decision 2026-12-14 に「依然としてユーザー判断」と記録済） |
| 上流更新と自前改変が混ざらない（manifest 維持・再適用/競合確認可能） | nested repo `origin/main..HEAD` = 自前改変一覧（local-only）✓ | **manifest 文書化**: 自前改変一覧（commit→機構→gate→rollForward）を docs/ai/reference に整備・milestone 同期時更新・upstream 取込時 re-apply/競合確認手順化 |
| mirror カバレッジ | iop_* 等 2026-12-15 以降変更ファイルが mirror 外 | **RUNNER_SRCS リスト拡張**（snapshot スクリプトは 2026-12-15 に修復実績あり「vendor 側手編集ファイル増加は同リストへの追加が必要」） |
| register_functions.cpp 単一保全点 | mirror のみ tracking（同期済） | nested repo exception 追加または mirror 正規化の提案（ユーザー判断） |

### 10.3 棚卸し実行結果（2026-12-17・監視側指示「ソース管理棚卸し実行」・実物検証済・改変/既定化なし）

**検証した現行状態（実物）**:
- **nested repo**（scratch/vendor_unified/PS2Recomp）: HEAD **bf3d4ce**（probe 計装 commit・§10.1 の 506d33b は superseded）・**346 tracked**（不変）・working tree clean・origin=ran-j/PS2Recomp（upstream・自前 commit local-only）。
- **生成物の追跡範囲**: .gitignore（:16-19 generated 4 file 明示＋:29 `src/runner/*` 包括＋:30-37 hand-written bridge 例外 ggpo_session/ggpo_wsa/charselect_sync/state_dump）により、ps2_recompiled_functions.{cpp,h}・ps2_recompiled_stubs.h・generated/ は **untracked（ignored）** ✓（check-ignore 検証済）。
- **訂正（§10.1 stale・実物検証）**: **register_functions.cpp は nested repo に tracked**（§10.1 の「mirror のみ tracking」は不正確）。ls-tree HEAD＋506d33b 両方 blob b317de0・**73092 行**・mirror（runner_sources/runner/register_functions.cpp 73092 行）と**同期**。理由: 過去 commit（05dc8eb/385e2fa 作業ツリー保全）で追跡済→ subsequent .gitignore :29 は tracked file に effect せず tracked 維持。よって **duplex 保全（nested＋mirror・両方同期）**。「単一保全点（mirror のみ）」懸念（§10.2 最終行）は**部分的解消**（nested にも保全あり・ただし再生成時の r004 apply 再適用は両保全点で要）。
- **mirror stale（再確認）**: runner_sources/ **55 files**・ggpo_session.cpp mirror **1273 行** vs build **1803 行**（**530 行遅れ**・§10.1 の「621 行遅れ」は probe commit bf3d4ce 前の値・stale）。register_functions.cpp は同期 ✓。
- **再生成消失リスク**: register_functions.cpp（生成 base＋r004_apply_dispatch_entries_v2.py 追記・507,089 slot）は再生成で上書き → **r004 apply 追記の再適用要**（再生成手順に含める・§10.1 記録どおり）。nested tracked 現行版は commit 保全済（消失せず・再生成後は再 apply 必須）。生成 parts 手編集はなし（17/17 同一・再生成安全）✓。
- **manifest 整備の準備（本体未作成・基底は定量化済）**: 改変 manifest = 自前改変一覧（**commit→機構→gate→rollForward**）を docs/ai/reference へ整備する計画（§10.2 どおり）。**基底（2026-12-17 実物検証）**: nested main は origin/main（ran-j/PS2Recomp）に対し **ahead 85** ＝ **自前改変 commit 85 件**（`git log origin/main..HEAD`・多くは env ゲート probe/診断計装で既定 OFF＝本番ゼロ影響・例: probe bf3d4ce／stall 対策 E+D2+F+A3 506d33b／REMAINDER_PROF 5e81cc4／INPUT_TRACE 23884a6／C1 adoption 0ab0a64・base interval ec82f18 等）＋別 **perf/c2a-iopram-clear 評価 branch**（C2a iopRam dead buffer clear 候補・commit message は判定用 branch 隔离・**既定化ユーザー判断待ち**）。**manifest 本体（85 commit × 機構/gate/rollForward）＝大規模後続**（工数大・整備 timing/スコープはユーザー判断・**挙動影響のあるもの（probe/stall 対策/C1 adoption 等）を先 staging する段階整備を推奨**・env ゲート probe のみは gate 列記で足りる見込み）。
- **改変/既定化なし**: 本次は棚卸し＋実物検証＋記録のみ（ソース/設定変更なし・既定化なし・ユーザー条件「改変そのものや既定化は行わず」遵守）。

## 11. 候補評価まとめ（効果見込み／実装規模／決定論リスク／採用確度）

| 候補 | 効果見込み（数値と根拠） | 実装規模 | 決定論リスク | 採用確度 |
|---|---|---|---|---|
| **step 分解再プロファイル（probe・§7 Phase 0）** | 情報価値（観点2/3/5 の sizing を gate・post-C1 未計測） | S（env ゲート計装・run7 observer 再利用） | なし（観測のみ） | N/A（probe） |
| **semantic state 抽出（§3）** | full base amortized 408.6→~50-100us/F（見積り）＋state 7.06→~1-3MB（見積り）＋dirty marking 917us 縮小余地（見積り） | M-L | 中（漏れ検出器で担保） | **中** |
| **IOP 分離/gate（§4.3-1）** | step 0.45-1.8ms/F（run7 pre-C1 basis）＋save iopState 削減 | M | 中〜高（RPC 網羅未検証） | **中〜低**（probe 次第） |
| **gate 移行（§6）** | checksum 診断 2413-2451us→semantic hash ~us-ms 級・per-frame 現実価 | S-M | 低（並行検証） | **中** |
| **guest ホットパス native 置換（§4.3-4）** | unknown（profile 要・C4 旧記録「削減困難」は旧禁止スコープ） | 関数毎 S〜L | 中（behavior-identical 証明） | **低** |
| **GS frontend／SPU2 step 側（§4.3-2/3）** | 未計測（probe 要） | 未定 | 中 | **低〜中**（計測次第） |
| **可読性 段階改善（§9）** | 直接速度化なし・state 抽出/native 置換の enabler（対応表） | 機能毎 | なし（docs/命名）〜中（切り出し） | N/A（enabler） |
| **ソース管理整備（§10）** | 消失リスク解消（mirror stale/カバレッジ gap） | S | なし（hygiene） | N/A |

## 12. 推奨移行順序と最初の probe 1 件

**推奨順序**（ユーザー依頼による明示的推奨・採用はユーザー判断）:

0. **ソース管理整備**（mirror 再同期＋manifest 文書化・§10 — hygiene・タイミングはユーザー判断）
1. **最初の probe = post-C1 step 分解再プロファイリング**（**IOP RPC トラフィック＋dirty page 分布を同一 run に同梱**）— 理由: **step 6.25ms が硬い律速**（save=0 でも depth 1 上限・§1/§5 確立）→ 観点2/3 の sizing がすべて内訳依存; run7 [step-prof] observer pattern 既存（pre-C1）→ post-C1 再計測; env ゲート・挙動不変; ~1 run コスト（.104 のみ・stall Phase 1〜4 後・runner 直列）。
2. **semantic 領域特定**（§3.2 — 既存 IR1 dump 解析＋dirty page 分布（probe 同梱分）＋checksum 範囲絞り込み・**static＋既存データで probe と並行可**・新規 run 不要部分が多い）
3. semantic scope v0＋semantic hash 並行観測（§7 Phase 1）
4. semantic save/load A/B（Phase 2・env ゲート）
5. IOP gate 実装（Phase 3・probe 結果依存）
6. gate 移行（Phase 4）→ cleanup（Phase 5・任意）

**最初の probe 1 件（単数）**: **post-C1 step 分解再プロファイリング（IOP RPC＋dirty page 分布同梱）**。
- 併記: save-redesign の最初 probe（f-1 owned transition flag・save 側・~5-10 行）は**独立して並行キュー可能**（別 build/run）。両 design を通した単一キューとする場合の推奨: **step 分解を先**（step が main 線の律速・内訳が方向を決める）— f-1 は save 側 quick win として随時投入可。
- probe 実行タイミング: stall Phase 1〜4 完了後（.104 runner 直列・perf 判定 .104 のみ・local runner 同時 1 本）。

## 13. 既存記録との関係

- `reference/save-redesign-candidates.md`: save 側候補 a〜g（本 doc §3/§8 から参照・save ≤0.5ms 到達性は組合せで維持・depth には届かないことを本 doc §8 で確認）。f-1（owned transition flag）は save 側最初 probe として有効（独立）。
- `tasks/2026-12-17-stall-vulnerability-investigation.md`: Phase 1〜4（stall 検証）— 本 doc の probe は Phase 完了後（runner 直列）。F/A3 は崩壊防止（steady fps 高速化ではない・perf-candidates §stall 対策）。
- `tasks/2026-12-15-perf-investigation.md`: run7 [step-prof]／run8b C3（917us・229K writes）／item2 v3 baseline（steady 9.6ms・save 2052us・checksum 15us 遅延化）／C1 adopted（0.95ms/F）／C2 却下／C4 旧記録。
- `reference/ggpo-rollback-design.md` §5・§12.1: save scope 正典（full machine・本 doc の semantic 抽出はこれを縮小する方向・移行中 full checksum 維持で担保）。
- `reference/perf-candidates-beyond-c1.md` §効果推定と採用確度（2026-12-17 更新）: 候補選定基準の更新提案は本 doc §8（判断はユーザー）。
- **旧禁止「生成済み guest コード・ELF・IRX の変更」（AGENTS.md 禁止事項・R004/R010 調査スコープの記録）と本指示の関係**: 本指示はゲストコード改変をソース管理条件付きで候補 category として扱う → **禁止の解除範囲はユーザー判断**（未確認のまま確定扱いしない・§9/§10 で hand-written 層優先を推奨として記録）。

## 14. 確定計画（ユーザー決定 2026-12-17・方針転換 native-first 承認済）

ユーザーが以下を確定・並行可能な検証を指示。

### 主線（native-first）— 6 step

1. **step 再プロファイリング probe 完了**（build→run→解析＋sizing）: step 6.249ms/frame 内訳・IOP gate 候補・guest ホットパス確定。【完了 2026-12-17・probe data＝seat log（`scratch/probe_stepdeep_104_p1_e_off_a1_seat{1,2}_err.log`）・handoff＝主線2 task Step 1 前提】
2. **semantic state 抽出の最初 probe**: 対戦状態候補領域特定・semantic hash と full checksum 並行照合で漏れ検出（§3.2/§3.3）。【進行中 — Step 1（範囲限定対応付け）完了 2026-12-17・Step 2（動的アンカー特定）シナリオ設計**承認済 2026-12-17**・Run A 完了（S1 接近移動/S2 攻撃命中/S6 タイマ経過 有効・S2 較正通過＝SQUARE 弱パンチ単発の体力バー減少は視覚判定可能）・Run B-D 投入済（chain・pid 9640）・task＝`tasks/2026-12-17-semantic-state-extraction-probe.md`・シナリオはシナリオ妥当性ゲート必須（ユーザー指示 2026-12-17: 状態変化確認→対応付け／攻撃は接近→攻撃→命中確認／無効シナリオ記録・修正再実行／独立命中証拠＝画面体力バー＋ヒット反応／候補はページ水準に留まる）・Run B-E 完了（S3 被弾有効・S4/S5 無効→**保留＋具体コマンド再設計**（ユーザー指示 2026-12-17: 秘孔・醒鋭孔 236+C 本命／バニシングストライク／ヘヴィーストライク／天破の構え））・**Steps 3-4 進行中**（Step 3 静的解析: `reference/semantic-state-mapping.md`・sub_002920A0＝3-way 比較推測／sub_00292D10＝bump pointer stack push 推測／sub_00293D10＝fixed-point 座標変換推測（位置系有力候補）／絶対アドレス参照 0x309A00・0x2E67D0-0x2E67F4 float 配列・0x2E64A0 系）・S4/S5 は E2（原因 (a) 開幕増加なし画面確定・100% 未達→無効記録）＋E3 投入済（pid 16164・バニシングストライク溜め再挑戦）】
3. **構造体化＋save/load 置換**: ring 履歴＝抽出コピー・観測/hash＝overlay hybrid・既存 GGPO callback へ搭載（§3.4）。
4. **step 削減実装**: probe (big物)から env ゲート＋決定論ゲート＋ソース管理条件で 1 つずつ（§5）。目標 step ≤3.67ms（depth 3）→ ≤1.58ms（depth 7）。
5. **ソース管理整備＋可読性改善**: 改変 manifest・addr↔意味対応表・ホットパス限定意味付け（§9/§10）。
6. **周期 checksum・乖離機構(i)・ホールパンチ＋外部接続テスト**: native-first 土台後（§12/§13＋backlog）。

### 並行可能な検証（.104 exe ロック／タイミング測定と競合しない範囲）

- **.114 側**: semantic 抽出候補観測 run・メモリ内訳外部カウンタ計測（別ツリー・.104 probe と非競合）。
- **anomaly 弁別（KI-20261217-50）**: commit-frame vs save-frame 比較・e_off 再現 run（ログ解析中心）。【first-pass 完了・KI-50 帰属解析 item 4 — 決定的弁別は commit-frame 計装要（.104 後回し）】
- **ソース管理棚卸し**: 生成ソース追跡範囲・既存改変記録・再生成消失リスク（§10.1/§10.2 設計済・実行は棚卸し）。
- **可読性対応表作成**: addr↔意味対応付け調査（§9）。

### 直列・後回し

- **stall 検証 P2 再実行／P3**: exe ロックで probe と競合 → 後回し。P3 は post-hoc 乖離チェック組み込みで実行可能という推奨済・**起動はユーザー再判断待ちで保留継続**。

### 競合軸とスケジュール規則

- **競合軸＝.104 exe とタイミング測定**。**.104 build/run とタイミング測定は直列**（runner 同時 1 本＋exe ロック）。**文書・ログ解析・.114 run は並行**（非競合）。
- 各実装は **env ゲート・決定論ゲート・ソース管理条件**（パッチ追跡／理由／差分／決定論影響／切り戻し・commit+push 同時・ソース必須）を通す。**既定化判断は都度ユーザーへ戻す**。

### 並行検証 実施状況（2026-12-17・監視側指示の精査）

- **.114 メモリ内訳外部カウンタ＝不実施（条件食い違い）**: 従来条件＝「doomed 再現時のみ .114 並行・未再現で no-go・stall 検証完了後の計画」。現行＝.114 doomed 再現失敗（P2 .114 fire=0→no-go）＋stall 検証（P2/P3）後回し/保留（native-first 優先）→ 従来条件未充足 → **不実施**（ユーザー指示「条件が食い違う場合は実行せず、その旨を記録」）。11:16 確定計画が「.114 並行」と列挙的是従来条件と食い違う → **従来条件を優先**（メモリ内訳スロットの目的＝doomed 再現実証が未充足のため）。
- **.114 semantic 抽出候補観測 run＝defer（2026-12-17 更新）**: §3.2 semantic 領域特定の入力に「dirty page 分布（probe 同梱分）」＝主線 step 1 probe 結果を含む — **probe 完了済み**（dirty 分布・ホット領域は主線2 task `tasks/2026-12-17-semantic-state-extraction-probe.md` Step 1 に記録済・元の defer 理由「probe 結果待ち」は解消）。領域選定の入力はそろうが、**defer 維持**: 実施には事前確認（.114 録画・負荷・空き・**録画プロセスには絶対に触らない**）が要り、領域選定手法は主線2 Step 2（シナリオ妥当性ゲート・ユーザー指示 2026-12-17）で確定 → 本次は不実施。

## 関連

- `docs/ai/tasks/2026-12-17-approach-native-rethink.md`（本調査の task）
- `docs/ai/reference/save-redesign-candidates.md`（save 側候補評価）
- `docs/ai/reference/perf-candidates-beyond-c1.md`（候補の効果推定と採用確度）
- `docs/ai/tasks/2026-12-15-perf-investigation.md`（run7/run8b/item2 v3/C1）
- `docs/ai/reference/ggpo-rollback-design.md`（save scope §12.1 正典）
- `docs/ai/reference/ps2recomp-scratch-environment.md`（再生成手順 §0.1）
- `docs/ai/decisions/2026-12-14-push-scope-source-retain.md`（push 範囲・mirror 同期はユーザー判断）