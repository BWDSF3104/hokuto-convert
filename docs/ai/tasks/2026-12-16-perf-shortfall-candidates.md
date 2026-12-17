# 性能不足分候補の実装: pre計測→full base間隔延長先頭→remainder差分化（効果/リスク順に1つずつ＋A/B・flip後 steady 0.95ms/F に対し目標 ~1.3ms 不足 ~0.35ms）

**Status**: 進行中（stall原因切り分け完了: rmd_ctl_104 順序入替対照run both CLEAN（A=n10_on先430s/B=n10_off後573s）→事前固定判定「intermittent, not a deterministic ON bug」→stallはremainder delta起因でないと三重反証＋delta-alone benefit無し（same-session net≈0・N=10）＋0.12 shortfall reliably cover構成なし＋pre-existing stall脆弱性は全online構成に影響→ユーザー判断待ち。remainder delta既定化は 2026-12-17 決定済: 非既定化・判断待ちから除外（decisions/2026-12-17-remainder-delta-not-default.md）。残判断待ち: 候補#1／N=30）
**Date**: 2026-12-16
**Next Action**: ユーザー判断待ち: 候補#1／N=30の既定化（remainder deltaは 2026-12-17 決定済: 非既定化・判断待ちから除外・env PS2X_REMAINDER_DELTA 既定OFF維持・コード削除は今回なし・詳細: decisions/2026-12-17-remainder-delta-not-default.md）。stall切り分け結論: stallはremainder delta ON起因でない（三重反証: 夕方r3 A/B delta無しexe 23884a6で5/6arm同一signature（rc=4 1039-1177・stall 13004-15704）＋対照runでON先頭CLEAN（430s）＋静的解析でdeltaにstall機構なし（flagカバー完備・resim-safe・pacing非関与）；rc=4=GGPO_ERRORCODE_PREDICTION_THRESHOLD既存pacing症状）。stallはpre-existing intermittentなGGPO peer-wait/pacing脆弱性（持続的pacing oscillation（limit cycle）・deadlock/stormではない・frame~13000-15700・N非依存・delta非依存・環境/順序依存で間欠発現・rmd batch内ON/OFF相関は順序環境交絡）。remainder delta ONは測定可能benefit提供しない（delta-alone same-session net≈0（-0.001・range-0.005..+0.003）・N=10・Task2静的所見整合: flagがRAM書き込み毎に設定→skip発火希少→削減実現せず）— 2026-12-17 決定済: 非既定化確定（補足実測: 常駐メモリ削減≈0・N=60 ON 2.28GB対OFF 2.25GB・見積り前提（40-80% skip→0.28-0.55ms/F）不成立）。0.12 shortfall reliably cover構成なし（#1-alone+0.080 BELOW 2sample／N=30+0.064 BELOW／combined+0.200は1sample且つnoise可能性大）。推奨: ON現時点で既定化しない（理由「不安定」から「無益」へ迁移・benefit測定不可）— 2026-12-17 決定済: 非既定化に確定。性能必要なら設計済みspu2.ram省略probe（~0.2ms/save・IRQ計装前提・未実装）を朝の判断材料として検討。pre-existing stall脆弱性の個別調査は完了済（2026-12-17-stall-vulnerability-investigation: 機構=持続的pacing oscillationがwall budgetを枯渇（rc=4＋peer-wait barrier・実効~14.7fps vs clean~48.5fps）→900s launcher kill・exit 2=timeout kill・TIMESYNC pacingはrunner logのみ未処理・transport loopback 127.0.0.1でnetwork非関与；修正候補提案済（計装E先行・TIMESYNC pacing A・fail-fast D）・ユーザー判断待ち）。他の既定化（候補#1／N=30）はユーザー判断・自己判断しない。.114ゲートpending。判定exe保全（a22b727a・vendor dc20313）。乖離機構(i)§5自前resimカウンタ本命（38bd771・別主線）

## 意図 / 背景

ユーザー決定 2026-12-16（adoption）: C1（lazy＋flush mask=31）は既定ON化・決定論ゲート通過済み（flip ゲート 3本全 PASS＋cross-run 完全一致・task 2026-12-16-c1-pursue-determinism-fix.md 完了済）。steady wall 削減実測 **0.95±0.16ms/frame**（A/B 3+3 交互・t≈6 有意）→ 目標 ~1.3ms/frame（v3 baseline 9.6ms・~14% 削減要件）に対し **不足 ~0.35ms**。counter 推算 2.13ms/F と wall の乖離 ~1.18ms/F は未解明（最大候補: 2seat 同期待ちによる効果消滅・per-frame 計装未導入）。

ユーザー指示: 不足分は別候補で埋める。**着手前に pre 計測**（save 3分解: copy/checksum/alloc・残余 step プロファイル: C1 adopted 後の再プロファイル必須・LLC/DTLB は non-temporal 判断材料として要否判断）→ **効果とリスクの順に1つずつ実装＋A/B**（full base 間隔延長先頭・rollback 復元 chain 長＋load p95/p99 計測含め・remainder 差分化など）。**rolling base／non-temporal store は実測根拠なしで計画値に入れない**（外部精査: 楽観的・single-core 負荷移動/cache汚染未実測）。**IPU/GIF batching は C1 scope=all に内包済み**（per-call 62ns 中 ipu 25-26ns＋gif 16-17ns ≈ 66% が既に遅延済み）→ 候補外。**per-frame 計装（p50/p95/p99・seat別 CPU・peer 待ち）は候補判定に必要なら着手してよい**。

材料: `docs/ai/reference/perf-candidates-beyond-c1.md`（評価記録＋第5弾精査注意）／`decisions/2026-12-16-c1-adoption-default-on.md`／`decisions/2026-12-16-periodic-checksum-n10-design.md`（実装ゲート「C1・P1a の後」＝C1 完了・P1a 検証済 → N=10 設計は再検討対象・ユーザー判断）。既計測材料: save-prof remainder sections（iopSubsystem 640-656us/save 支配・saveFull ~4.1-4.3ms・saveDelta ~1.0-1.1ms・dirty_avg ~119us・remainder_avg ~998us・gsVram=0（P1a 活性））／deep decomposition run7/8b（既往・step 7.07ms は C1 採用前値→adopted 後再プロファイル要）／A/B wall（OFF 256.3s・ON 235.3s・σ≈7s）。

## 調査結果 / 変更内容

### pre 計測結果（2026-12-16・flip 既定ON 現行構成基準・実測根拠見積り）

**計測 basis**: c1flip_def_a/b＋rel_ab_on_* logs（[ggpo:timing]＋[save-prof]・SAVE_PROFILE=1・22000F・battle 区間 16.5k frames）。

1. **per-frame コスト構造（battle・adopted 後・seat1/seat2 一致）**: step avg **6249us**（OFF 6963us → **-714us**・C1 実効）／checksum **2451us**／saveState **1354us**（save avg 3866＝saveState＋checksum）／load n=20-41・avg 7.5ms・max 21.6ms／save ~1.0/step（delta 14873＋full 1651 ≈ 9:1）。
2. **save 3分解（exclusive・新規計測不要で成立）**: saveState copy＝dirty **123us**（183 pages・max 4310）＋ remainder **927us**（sections exclusive: **iopSubsystem 625＋iopRam 234＝93%**・gsVram=0（P1a）他は小）＋ full amortization（saveFull 3972us＝full copy＋remainder 込み）／checksum **2451us**（独立 timing 項目）／alloc-sync-metadata＝**無視できる**（state ring warm slot 再利用・single executor・no locks・コード照合）→ 第5弾「exclusive time 分解」要件は既存 data＋コード照合で充足。
3. **full base 間隔延長 10→60（候補#1）見積り**: `kGgpoBaseInterval=10`（ggpo_session.cpp:99・`f%10==0` で full・ring 64 slots・two-base retention（newer＋B-N）・rollback 窓 ~[cur-10,cur]）。**save 側: 1651→275 bases × 3972us ＝ -0.25ms/frame**（実測 saveFull コスト basis）。**load 側: chain ≤9→≤59 deltas**（per-delta apply＝dirty data memcpy avg 183p×4KB≈750KB）→ load max 21.6ms→概算 25-40ms・gate run の RB 率は低（20-41/run）→ wall 影響 **+0.03〜0.05ms/frame 概算**・実通信（RB 率が高い場合）ではより可能性大 → **A/B で load min/avg/max＋chain 実測**。ring 64 > retention window 61（[B-N,cur]）→ 2 base 保持は成立見込みだが**実装時に retention/復元コード照合必須**。**正味見積り ~-0.2ms/frame**（0.15-0.22 見積りと整合・**候補#1 として進行**）。
4. **remainder 差分化（候補#2）見積り**: remainder **927us/save × ~0.75 save/frame ＝ 0.70ms/frame が目標プール**（iopSubsystem 625＋iopRam 234＝93%）。差分化（static 比較/hash skip/dirty tracking）で **40-80% skip なら -0.28〜0.55ms/frame**（見積り整合・**候補#2 として進行**）。実装前に **iopSubsystem remainder の内容（static か変動か）のコード分析必須**（skip 可否の根拠）。
5. **LLC/DTLB 計測: 見送り（判断記録）** — 候補#1/#2 は save 側 op direct timing basis で counter 乖離経路に非依存・non-temporal/rolling base は実測根拠なしで計画値不入り（ユーザー指示＋外部精査）→ LLC/DTLB は **#1+#2 で不足が残る かつ non-temporal が次候補になった場合のみ**計測（current-task ではなく本 task に記録）。
6. **per-frame 計装（item 4）: 候補判定には不要（判断記録）** — save 側見積りは direct timing・step 再プロファイルは候補選定の critical path 外。**A/B が見積りと矛盾する場合のみ**条件付き起動（乖離解明にも効く）。
7. **counter 乖離（~1.18ms/F）の part 説明**: step 実測 -714us vs counter 推算 2.13ms → 乖離は step 内（サンプラー overhead clock_pair 13ns×753M≈0.45ms/F＋2seat 同期待ち mask＋cache 効果）→ **C1 benefit は step レベル証拠（-714us）基準に更新**・save 側候補判定には影響なし。
8. **候補順序（確定）**: #1 full base 間隔延長 → #2 remainder 差分化 → 不足残り時のみ GS 描画スレッド分離（0.20-0.50・要プロファイル）→ LLC/DTLB 計測 → non-temporal/rolling base（実測根拠得られた場合のみ）。**IPU/GIF batching は候補外（C1 scope=all に内包済み・66%）**。
9. **合計見込み**: 不足 ~0.35ms vs #1+#2 ＝ **0.48-0.80ms → 不足カバー見込み**（#1 のみ -0.2ms では不足残り → #2 まで実施する価値を確認済）。

### 候補#1 実装記録（2026-12-16・vendor ec82f18・build 投入済）

- **実装（ggpo_session.cpp/h・vendor commit ec82f18）**: `PS2X_GGPO_BASE_INTERVAL` env 引数化（`ggpoBaseInterval()`: 既定10・clamp [1,240]・無効値は既定 fallback）。state ring slot 数を間隔から導出（`ggpoStateRingSlotsFor()`: **N≤30→64・N>30→2N+8**・N=60→128）。メンバ `_baseInterval`/`_ringSlots` をセッション開始時（startSession＋startSynctest 両方）に設定・findState/save/selfcheck はメンバ値使用。`[ggpo:cfg] base_interval=N ring_slots=M` 起動ログ追加（A/B で env 効き検証に使用）。
- **既定動作 bit-identical**: env 不在時 N=10/ring 64 → 従来と同一スロット mapping・同一 isBase 判定（flip ゲート基準の再現性が構造的に保証される）。
- **retention/復元コード照合結果（N=60 の安全根拠）**:
  - slot = frame % ringSlots・明示 eviction なし（ring wrap で再利用）・findState は slot->frame を検証（stale → nullptr・安全エラー）。
  - **depth budget 解析**: target T 用の full base B（B = T - T%N）の slot は frame B+ringSlots の save で上書き → rollback depth が **ringSlots-N+2** に達すると load 失敗（worst case T-B = N-1）。ring 64: N≤30 → budget ≥36（GGPO 窓 ~[cur-10,cur] → margin ≥23 ✓）。**N=60 を ring 64 のままだと budget ≥6 → 窓 13 が超過し ~13% の target で load 失敗（unsafe）→ ring 128 必須（budget ≥70 ✓）**。`ggpoStateRingSlotsFor` の 2N+8 導出の根拠。
  - **chain 復元（onLoadGameState:1062-1103）**: target から下向きに最初の非 delta（full base）まで walk → loadState(base) → loadStateDelta を base+1..target で順適用。chain 上限 N-1・gap 時は "[ggpo:load] delta chain gap" → return false（安全失敗・corruption なし）。
  - **load cost 試算**: per-delta apply = dirty memcpy（avg 183p×4KB≈750KB）＋ remainder 復元 → chain ≤9→≤29（N=30）/≤59（N=60）→ load avg 7.5ms→~13ms/~22ms 試算・gate run の RB 率は低（20-41/run）→ wall +0.01-0.04ms/F → **A/B で load min/avg/max 実測**。
  - checksum は LIVE rdram を hash（N 非依存・ggpo_session.cpp:863-882）→ 判定ゲート/fingerprint に影響なし。
- **build 完了（2026-12-16 14:34 JST）**: `baseint_release_build` exit 0・39m9s・exe **60,090,368B @ 14:34:24**・manifest `6a4cb92b9ad8723b`（vendor head **ec82f18**・dirty false・flagcheck PASS・RELEASE_OK・LTCG full）※LNK4088 /FORCE＋LNK4006 warning は既存 build 構成（flip build と同一・regression ではない）。ack 済。**ゲート run 投入済**: `baseint_gate_run`（pid 7064・start ~14:36 JST・log `scratch/baseint_gate_run.log`・n10/n30/n60 各 22000F＋N=60 dbg 2000F・INPUT_LOG=1 で RB depth 証拠取得）。
- **ゲート計画**: N=30＋N=60 各1 run（vs2p・deterministic env・flip ゲート same form）→ gate hash **0x15adf9999b186a51 一致**＋cross-run 完全一致＋drift 0＋P1a drift0（gsVram=0）維持。N=10 既定は flip ゲート（c1flip_def_a/b）で再現性確認済を参照。**RB depth 証拠**: gate/A-B run で `PS2X_ONLINE_INPUT_LOG=1` 有効化（observation-only・buffered・既存 flip/ab logs は未設定で depth データ無）→ `[ggpo:rollback]` depth 行で **depth budget（slots-N+2）≥ 実測 max depth＋margin** を検証（N=60 の ring 128 安全根拠の実測確認）。**chain 完全性診断**: N=60 で `PS2X_GGPO_DEBUG=1` の短 run（c1b1_gate_n60_dbg・2000F）→ save-time self-check（base＋chain 復元 ≟ live・match=1/diffPages=0）＋load-side hash match で chain ≤59 の可逆性を実測（debug overhead あり・perf 比較用ではない）。
- **A/B 計画**: 同一 exe・**N=10×3 vs N=60×3 交互反復**（seat1+seat2・SAVE_PROFILE=1・[ggpo:cfg] で env 効き検証・saveFull 数 1651→~275 期待・load min/avg/max）→ wall＋step/save 分解比較。N=30 は N=60 がゲート不合格の場合のみ A/B。
- **memory 増（N=60・ring 128）**: ggpo-battle-integration-design §6.3 の delta エントリ 〜7.5MB basis で full 〜2＋delta 〜126 ≒ 〜1.0GB/instance（N=10・ring 64 の 〜0.6GB 比 **+〜0.4GB/instance**・2seat で +〜0.8GB）→ pkg 配布側（ユーザー機メモリ）への影響は大きく、既定化判断時に明記要（既定は N=10 のまま・flip はユーザー判断）。reference 文書 §6.3 は stale 記載（delta gate OFF 前提・ring 64 固定）を 2026-12-16 に更新済。

### 候補#2 pre 分析（2026-12-16・baseint_release_build 実行中に静的解析）

- **即 win 発見: iopRam mirror は dead buffer（#2a・-0.234ms/F）**:
  - `GameState.iopRam`（ps2_runtime.h:579）=「legacy PS2Memory::iop_ram mirror — **a dead buffer, never written by emulation**」＋:582「the iopRam mirror above is **always zero**, so iopState carries the actual IOP RAM」。
  - コード照合: ps2_memory.cpp:391-394 は初期化時 `new uint8_t[2MB]`＋`memset(0)` のみ・**書き込み経路ゼロ**（grep getIOPRAM/iop_ram/m_iopRam = 読取のみ: save 6086／restore 6228-6230／hash 6624-6626／diag dump 5467）。
  - restore 側は size check 済み（`in.iopRam.size() == kIopRamSize` → empty skip・ps2_runtime.cpp:6228）＝**P1a gsVram clear と同パターン**。dump も length-prefixed blob（state_dump.cpp:1007/1062 wBytes/rBytes・gsVram 同経路で gate 通過済）。hash は mem を直接読む（snapshot 非依存）。
  - → **`out.iopRam.assign(...)` → `out.iopRam.clear()`（2 行変更）で -234us/save × ~1.0 save/step ＝ -0.234ms/F**。決定論的に中立（mirror は常にゼロ・restore skip は no-op）。
- **iopState（625us section）構造（ps2xIOP/include/ps2x/iop/iop_state.h）**:
  - 大ブロック: `IopMemorySnapshot.ram`（2MB 実 IOP RAM）＋`.owned`（2MB ownership bitmap）＋`.spu2.ram`（2MB サウンド RAM）＋`.cdvd.metadataSectors`（2052B/sector・ISO metadata cache）＋sio2 fifo/cards 等 → 合計 ~6-8MB copy で 625us 整合。
  - 変化頻度: ram/spu2.ram/kernel/timers/sio2 は毎フレーム変化（IOP 実行＋オーディオストリーム）→ 差分化困難。**owned（IOP ヒープ ownership map）は alloc/free 時のみ変化 → battle 中 static の可能性大** → source-side dirty flag（IopMemory 側変更）で ~2MB copy 削減余地。**cdvd.metadataSectors/modules/imports/ioman は boot 後 static** → base-only capture＋delta 参照可能だが GameState レイアウト再設計要（工数大・リスク高）。
  - → **候補#2 スコープ: #2a = iopRam dead buffer clear（easy・-0.234ms/F・P1a 前例・検証済）を先に。#2b = iopState 内部差分化（owned dirty tracking 等・remainder プール 693us/save の iopState 625us が対象）は #1+#2a で不足が残る場合のみ評価**（工数 M・リスク中）。
- **改訂合計見込み**: #1（~-0.2・load 増込み正味）＋ #2a（-0.234）＝ **-0.43ms/F ≥ 不足 0.35 ✓**（margin +0.08・#1 A/B 実測が見積り未満なら #2b 評価を開始）。
- **検証 script 準備済（docs/ai/tmp・gitignored）**: `baseint_gate.ps1`（n10/n30/n60・22000F・flip gate same env）／`baseint_ab.ps1`（N=10×3 vs N=60×3 交互・SAVE_PROFILE=1）／`baseint_analyze.ps1`（gate hash 0x15ad… 一致＋cross-run＋[ggpo:cfg] ring_slots＋saveFull 数 1651→~275 期待＋[ggpo:timing] load min/avg/max）。

### ゲート Round 1 結果（2026-12-16・baseint_gate_run 完了・判定: **軌道不変＋シートペアリング反転異常 → adoption HOLD**）

**run**: n10/n30/n60 各 22000F（wall 439/388/431s・全 seat exited=True code=0）＋ dbg n60 2000F（**無効**: target 2000 < battle entry 5505 → session 未確立・self-check 0 行）。

**PASS 項目**:
- **entry gate 一致**: 全 3 config で `[entry-gate] checksum MATCH frame=5505 hash=0x15adf9999b186a51`（基準同一）✓・entry drift 0 ✓。
- **[ggpo:cfg] 検証**: n10→ring64・n30→ring64・n60→ring128（env 効き確認）✓・P1a gsVram=0 維持 ✓。
- **load 失敗ゼロ**: 全 log で "not found in state ring"/"chain gap"/"no full base retained" 0 行 → ring 128（N=60）で eviction 欠如なし ✓。
- **RB depth**: 全 config max_depth=7（n10: 64/75 event・n30: 59/73・n60: 81/82）→ depth budget（slots-N+2: n60=70）に対し大きな余裕 ✓。

**異常発見: seat ペアリング反転（config 相関・機構未診断）**:
- config 間 cross-run checksum 比較（n10 vs n30/n60・seat タグ付き）= **rate 0.4625・first diff 7109**（flip gate の def_a/def_b 100% 一致と非対照）。
- **pairwise 解析（baseint_paircheck.py）で本質判明**: `n10_s1 == n30_s2 == n60_s2`（16496/16496・rate 1.0000）かつ `n10_s2 == n30_s1 == n60_s1`（1.0000）→ **権威軌道集合 {A,B} は N 不変**（10/30/60 で完全同一）。n30/n60 は **process↔軌道の割当がペア対称に反転**（seat1 process が n10 の seat2 軌道を持つ）。
- **入力供給は同一**: press 行 diff=0（n10_s1 vs n30_s1・345 行一致・mash_p1 固定）→ 反転は入力ではなく **session レベルの role/handle 割当**に起因。
- **RB 履歴は config 毎に異なる**（event 数 64/75・59/73・81/82）→ timing 依存の prediction 補正（benign・権威軌道は不変）。
- intra-run seat 一致率 0.4625 は baseline 構造（intro 5505-7108 一致→round 開始 7109 以降分岐・first_diffs [7109,7142,7146] が全 config/全ペアで同一）— vs2p run の既存挙動（flip 判定も intra rate を基準にしていない）。
- **機構未診断**: pacing（save 頻度）→ frame timing → charselect/handle 割当感度の仮説有力だが未確定。**entry gate は MATCH 維持**（entry 時整合は保たれる・反転は entry 後＝intro 中なので entry gate では検出不可能）。

**含意と判定**:
- **N はゲーム sim/復元を壊さない**: 軌道集合 {A,B} 不変＋load 失敗ゼロ＋drift 0 → 復元は集合レベルで無損。
- **しかし seat ペアリング反転は baseline netcode 脆弱性（pacing 感応の session 割当）の露出**: 実通信（2 peer・machine timing 不同）で割当が peer 間不一致に解決される場合 **desync リスク**。entry gate では検出不能。**候補#1 単独の欠陥ではなく、N が露出した既存脆弱性**として別途調査対象。
- **判定: adoption HOLD**（機構診断＋ver2 再現性確認＋ユーザー判断待ち）。**性能 A/B は有効**（wall/op timing はペアリング非依存・軌道内容同一）→ ver2 で並行採取。
- **ゲート手法訂正**: config 間比較は seat タグ付き無効 → **軌道集合比較（paircheck）が正**（trajectory-set invariance を ゲート基準に採用）。

**ver2 run 投入済（baseint_ver2_run・pid 17528・start ~15:1x JST・~70 分）**: V1/V2 = n60×2（per-config 再現性: 反転が config 安定か run-to-run jitter か）／V3 = n10×1（5 本目・flip 安定性再確認）／V4 = dbg n60 target 8000（battle 窓 chain self-check・match=1/diffPages=0 期待）→ 続いて Part A = A/B 3+3（wall＋[ggpo:timing] load min/avg/max＋saveFull 数）。
※ ver2 は .104/.114 分離指示（ユーザー 2026-12-16）により停止（killed=10）・.104 は A/B のみ再開（baseint_ab_run・pid 12824）、非性能検証は .114 へ移管（下記）。

### .114 並行検証結果（2026-12-16・c1b1_ver_114 完走・flip 再現性判定不能＋cross-host 軌道一致で input 効きを確認）

**run**: host=.114（DESKTOP-4KSUC1J）・exe = .104 baseint build を SMB 転送＋SHA256 一致検証済（`8582644b…110a9f`・60,090,368B・manifest `6a4cb92b9ad8723b`）・5 run 全完走（smoke/n60_a/n60_b/n10_c/dbg60・全 seat code=0・**クラッシュなし**＝.104 ver2 の seat2 access violation と対照）。投入は submit1（profile 未反映）・submit2（harness `$root` 導出バグで missing exe）を経て **submit3 で成功**（15:17 投入・15:36 完走・run exit 0）。

**重要発見: .114 軌道 = .104 軌道 B（input は実際に効いている）**:
- .114 全 6 log（n60_a/n60_b/n10_c × seat1/2）pairwise **rate=1.0000**（16496/16496 完全一致）→ .114 は **1 軌道のみ**を生成。
- **cross-host 照合（決定打・baseint_paircheck.py）**: `.114 n60_a_s1 == .104 n10_s2 == .104 n60_s1`（rate 1.0000）= **軌道 B**（.104 の {A,B} のうち n60_s1/n10_s2 側）。→ **.114 は input-less でない・入力が sim に実際に効いている**。
- .104 との構造差: .104 n60 = s1=B・s2=A（**2 軌道に分離**＋config 間 flip）、.114 n60 = s1=B・s2=B（**両 seat 軌道 B に収束**）。相違は seat2 側（.104=A・.114=B）。

**判定**:
- **flip 再現性は .114 で判定不能**。ただし理由は「input 非適用」ではなく **.114 が 1 軌道（B）のみ生成**のため（flip 判定には 2 軌道 A/B の両方が要る）。input は効いているので「入力が効いていない run の一致」でもない → **反転の再現性証拠としては使えないが、input-less 故也无効というでもない**。
- **chain self-check（dbg60・N=60・8000F・DEBUG=1）: `[ggpo:dbg] selfcheck … match=1 diffPages=0` 全フレーム＋load-side hash match**。これは **input が効いた軌道（B）での証拠**であり、「入力が効いていない軌道」ではない（cross-host 一致で確認）→ **chain 整合性（save 時 base+chain 再構築 ≟ live rdram）は有効に確認**。ただし検証軌道は B 1 本（A 未検証）・Round 1 .104 dbg run（target 2000 < entry 5505 で無効）の置き換えとして成立。

**rc=4（`add_local_input failed`）の正体（log＋コード実物）**:
- rc=4 = **`GGPO_ERRORCODE_PREDICTION_THRESHOLD`**（ggponet.h:99）。main.cpp:2036「§5.2 peer-wait barrier: rc=4 means the peer lags」＋:2312「frames_behind >= 8」→ **peer が 8 フレーム以上遅延した時の wait-and-retry barrier**（pumpNetwork＋retry・60s timeout・「Never advance with a guessed input」・recovery 時 `[online] peer caught up`）。恒久失敗ではなく同期待ち。
- 発生数: .114 seat1 ×34（seat2 は add_local_input 呼出 0 件）、.104 gate seat1 ×85・seat2 ×137。**両 host に発生**するため、「.114 seat1 の反復 vs .104 分岐正常」の差そのものにはならない（.104 も rc=4 多数で分岐している）。

**per-port input model（ggpo_session.cpp:621-632・item1 2026-12-14）**:
- `_numPlayers >= 2` 時、**両 seat が同一の完全入力集合（inputs[0]=P1 port0・inputs[1]=P2 port1）を消費** → 両 seat の sim は同一軌道になる設計（「historical local-seat-only single mask は seat 分岐を生んだ」是正・GGPO は state を cross-check しない §15.1）。
- .104/.114 とも `[ggpo] session started: players=2`（numPlayers=2・per-port model 対象）＋`[ggpo:cfg] base_interval=60 ring_slots=128`（candidate #1 exe 同一）＋charselect-sync peer connected。
- **per-port model が効いていれば両 seat 同一軌道のはず → .114（両 seat B）は設計動作と整合・.104（s1=B・s2=A 分離）が異常側**というreadingが自然。

**未確定（host 差の機構・推測で closed にしない）**:
- 同一 exe・同一 N=60・両 host numPlayers=2 に対し、**.104 のみ 2 軌道に分離する機構は静的解析では確定できず**。
- 候補（**いずれも未確認・実測裏付けなし**）: ① launcher 差＝.104 gate は `vs2p_fight_run.ps1` 経由で `-CaptureFrames 4500,6000,16000,20000,24000`＋`-CaptureDir` 付与／.114 は `online_seat_launch.ps1` 直呼びで CaptureFrames・CaptureDir なし → CaptureFrames の rdram dump I/O が frame timing を攪乱し peer desync を誘発した可能性。② launch 経路差＝.104 local background_build／.114 relay（profile `c1b1-ver-loopback-114`）経由。
- → **.104/.114 の軌道分離差は追加調査対象**（CaptureFrames 有無の A/B・per-frame input 適用トレース・peer 同期状態の観測）。**flip 再現性の結論には 2 軌道が出る条件（.104 側構成）での再検証が要る**。

**含意と判定**:
- **adoption HOLD 維持**（flip 機構未診断＋再現性未検証＋ユーザー判断待ち・自己判断で flip/既定化しない）。
- chain 整合性は .114 で**有効確認**（input 効き軌道 B・self-check match=1/diffPages=0）。
- .114 の「全 seat 一致」は per-port model の設計動作と整合するが、**.104 の 2 軌道分離との差が未解明**のため flip 再現性は保留。.104 A/B（perf 信号・pairing 非依存）は継続中で perf 判定は .104 で進める。

### .104 A/B 結果（2026-12-16・baseint_ab_run 完走 exit 0・54m56s・**判定: perf 比較不能・A/B 無効**）

**run**: N=10×3 vs N=60×3 交互（baseint_ab.ps1・vs2p_fight_run 経由・SAVE_PROFILE=1・22000F）。job は exit 0 だが **harness は `exited=True` のみ検査・seat 終了コード未検査**（baseint_ab.ps1:32・`exited=False` のみ throw）のため code=2 run も通過した。

**timing は clean exit（code=0）のときだけ flush される**（code=2 run は `[ggpo:timing]`/`[save-prof]` 0 行）→ perf 解析には code=0 run が必須。

**完走 / timing 一覧**（vsyncs=最終 GPU frame・target 22000）:

| run | seat1 | seat2 | timing | vsyncs | 備考 |
|---|---|---|---|---|---|
| n10_1 | 0 | 0 | ✓ 5 行 | 21504 | clean |
| n10_2 | 2 | 2 | ✗ | 22528 | 終了理由不明（termination 行なし） |
| n10_3 | 0 | 2 | seat1 のみ | 21504 / — | seat2 GPU fatal |
| n60_1 | 2 | 2 | ✗ | 17408 | **frame 17807 checksum MISMATCH → desync abort** |
| n60_2 | 2 | 2 | ✗ | 11264 | 未完走・終了理由不明 |
| n60_3 | 2 | 2 | ✗ | 11264 | 未完走・終了理由不明 |

**問題点**:
1. **N=60 腕は全 run code=2・timing 0 行・未完走**（vsyncs 11264-17408 < 22000）→ **N=60 perf データ欠如で A/B 比較不能**。
2. **n60_1 desync**: entry gate 5505 MATCH（`0x15adf9999b186a51` 基準）後、**frame 17807 `[entry-gate] checksum MISMATCH local=0xf50b433505f067a7 peer=0x3d324d7ef05b9265 -> aborting (no desynced match)`**。battle 中 hard desync abort（gate run の soft 分岐＝軌道集合不変・code=0 とは別挙動・機構未診断）。
3. **n10_3_seat2 GPU backend fatal**: `[gs-backend] fatal: GPU backend intended but initialization failed; aborting (no silent CPU fallback)`。.104 は GPU backend 利用可（n10_1 clean・RTX 3090）だが本 run で初期化失敗。**GPU fatal による peer 離脱が他 seat の desync/未完走を誘発した可能性**（未確認）。
4. clean run は **n10_1（両 seat）＋ n10_3_seat1 のみ・すべて N=10**。N=60 の clean run 皆無。

**判定と次工程**:
- **perf A/B は今回で確定不能**（N=60 腕データ欠如）。**adoption HOLD 維持**。
- desync（n60_1）と GPU fatal（n10_3_seat2）は **candidate #1 由来か環境/インフラ由来か未切り分け**。gate run（N=60・code=0 完走）と対照で、intermittent か A/B 時間帯の環境問題か。
- **次**: ① GPU fatal・N=60 code=2/未完_desync の原因調査（.104 GPU 状態・peer 離脱連鎖・candidate #1 影響の切り分け）② 原因解消後に A/B 再投入（clean run 3+3 確保・seat 終了コード検査付き）③ 並行で反転機構診断（静的・.104 runner 非占有）→ **①の原因調査は下記「A/B 無効原因調査」で candidate #1 非関与を確定済**。

### A/B 無効原因調査（2026-12-16・harness 対策済・**candidate #1 非関与を証拠で確定**）

**harness 恒久対策（完了）**: `vs2p_fight_run.ps1` で **non-zero seat exit を DONE 行出力前に throw**（`SEAT_NONZERO_EXIT`）追加。全 caller（baseint_gate/baseint_ab/baseint_ver2_run/c1_flip_gate/c1_build2_*/c1_scope_controls）は `exited=True` のみ検査だが、DONE 行が出なければ caller 検査が失敗する＝単一拠点で全 harness を covered。`c1b1_ver114.ps1` は元々 ExitCode 検査済（OK）。docs/ai/tmp（gitignore・throwaway）内のため commit 対象外。

**exit code=2 源泉（ソース実物・2 経路のみ）**: ① **GPU backend fatal**＝`std::quick_exit(2)`（ps2_runtime.cpp:4419・`initializeRasterBackend`・**startup**・GPU 初期化失敗「no silent CPU fallback」abort）② **desync abort**＝`std::_Exit(2)`（main.cpp:1678・entry-gate checksum MISMATCH「no desynced match」abort・**runtime**）。quick_exit/exit/_Exit 全出現を grep し exit code=2 はこの 2 経路のみと確認。

**run 別終端分類**:
- **n10_3_seat2**＝GPU backend fatal（err log 2 行・0 frame・startup abort）。
- **n60_1**＝desync abort（frame 17807 checksum MISMATCH・`_Exit(2)`・wall 551s・timeout 未満）。
- **n10_2 / n60_2 / n60_3**＝code=2・wall 604-605s＝**launcher default timeout 600s 一致**。n60_2/n60_3 未完走（vsyncs 11264＜22000・err log 行途中切断＝abrupt kill）。n10_2 は vsyncs 22528 だが code=2。
- **launcher timeout**: `online_seat_launch.ps1` default `TimeoutMs=600000`（600s・line 31）。`vs2p_fight_run.ps1` は未 override（`c1b1_ver114.ps1` のみ 900000 指定）。A/B は 600s default で実行され slow run は完走前に kill。

**candidate #1 非関与の証拠**:
1. **gate run N=60 は code=0 完走**（wall 431s・同一 exe/harness）→ N=60（candidate #1）は基礎的に壊れていない。
2. **A/B 失敗は N=10（n10_2・n10_3_seat2）と N=60（n60_1/2/3）両方に発生** → candidate #1（N=60）固有ではない。
3. exit code=2 源泉（GPU fatal・desync abort）は**いずれも candidate #1 外の既存機構**。
4. candidate #1（ec82f18）は**既定 N=10 を bit-identical 維持**（env 不在時 N=10/ring64）。
→ **A/B 無効は candidate #1 由来ではない**。slow run 根本（gate run 431s に対し A/B ~600s 未完走）は**未確定**（peer-wait rc=4 過多・ver2 seat2 access violation crash/stop 後の system 状態・600s timeout が候補・切り分け未）。

**flip pkg 無影響確認（今夜の外部接続）**: 現行持ち出し pkg＝`hokuto_online_20261216_flip`（C1 lazy+flush mask=31 adopted・manifest `81c6e23af9f9501b`・tonight-external-connection-procedure.md §A.1）。起動コマンド（§C・online_battle_start.ps1 / seat wrapper）に **PS2X_GGPO_BASE_INTERVAL 設定なし＝既定 N=10**。candidate #1（N=60）は HOLD・不採用のため **flip pkg は影響受けない**。pkg manifest（81c6e23a）は candidate #1 build（6a4cb92b）と別物。

**判定**: A/B 無効は **candidate #1 非関与確定**。harness は exit code 検査済（再投入時 code≠0 を成功扱いしない）。A/B 再投入は clean run 3+3 が揃うまで perf 判定を出さない。slow run（timeout 到達）の根本は再投入時 monitor 対象。

### 静的診断（A/B 並行・2026-12-16・機構候補＋切り分け run 設計）

**A. 確定事実（コード実物＋ログ実測）**

1. **entry-gate＝毎 battle entry 発火**（main.cpp:1639-1691・scene==2 & !inBattle）: charselect-sync 制御チャネルで entry hash（full rdram fnv1a64）交換 → 一致で GGPO 開始／**不一致 _Exit(2)（desynced match 拒否）**／timeout fail-open。**n60_1 実測**: MATCH@abs 5505（entry#1）→ 戦闘終了@abs 16929（scene enum=1）→ **再戦 entry@abs 17807 → MISMATCH → abort**。abort は gate が desync 再戦を正しく拒否した下流結果であり、**根源は match 1 中の乖離**。gate n60 完走＝target 内で再戦 entry 無し（2 回目 gate 非発火）。
2. **checksum frame space 訂正（重要）**: `[ggpo:state-checksum] frame` は **session 基準**（frame=0 開始＝battle entry ~abs 5505・unique 16496 frame ≈ 22000 abs − 5505）。**first_diffs [7109,7142,7146] ＝ abs ~12614/12647/12651**。既存記録の「intro 5505-7108 一致→round 開始 7109 分岐」は **frame space 混在**（5505=abs・7109=session 基準）—「round 開始 7109」のラベルは疑惑（abs ~12614＝戦闘開始から約2分）。peer-stats（abs frame）の「7054 stall」相関窓は真の onset 窓ではない（=session ~1549）。
3. **ハッシュ構造と blip 形態**（ggpo_session.cpp:50-93）: word-based 4-lane FNV-1a 64＋逐次 fold（h=((h0^h1)*P ^h2)*P ^h3)*P）。P 奇数→乗算は trailing-zero 数を保つ→**ワード差が上位32bit 限定なら最終ハッシュは下位32bit 同一・上位32bit のみ差**（数学的性質・偶然ではない）。**7109/7146 blip**（s1=0x8fa30173`bc8826a7` / s2=0xe98a40c8`bc8826a7`・下位半一致）＝rdram ワード差が上位32bit 限定＝**構造化された特定フィールド差**（host 依存 64bit フィールド候補）。7142/10000+/17807 の full avalanche＝実コンテンツ乖離。
4. **乖離は断続的・単調ではない**（gate n60 実測）: 7142 差→7143-7145 同一→7146 差（上位半）→7147-7150 同一→16000-16004 全差。rate 0.4625＝intro 一致＋断続乖離＋約5% 偶然。
5. **rollback 再計算は再 save する（309 frame ×2）**: gate n60 seat1＝16805 行／unique 16496 frame → **309 frame が修正状態で再 save**。ログは forward-pass と修正状態の両方を含む。**paircheck ツール所在不明**（workspace glob `*paircheck*` No files found）→ r2 解析は重複行（first/last）処理が未確定のため**比較スクリプト再作成要**（docs/ai/tmp・scratch）。
6. **乖離にもかかわらず描画同一**: gate n60 capture PNG が**座位バイト同一**（f6000=30DC3430…／f16000=CB7D8053… SHA256 一致）だが 16000-16004 checksum は full 乖離 → **乖離は非描画 rdram 領域**（または当該時点の presentation に影響しないフィールド）。
7. **真の onset 窓の同期 turbulent**（abs 12550-12560＝session ~7045-7055・onset の ~55 frame 前）: seat1 remote_behind=31/ping=0/send_q 12→16・seat2 remote_behind=44/**ping=307ms**/send_q 6→10・両者 timesync 推定が矛盾 → 12555-12558 に reset。**.104 loopback ping 異常高（39-307ms）**。
8. **rollback 数と乖離の相関（決定打・SMB 実測）**: **.114＝4-7 event/run**（n60_a 7/7・n60_b 4/0・n10_c 5/1・peer caught up 0-1）→ **収束**（rate 1.0000）。**.104＝59-82 event/run**（gate n10/n30/n60）→ **乖離**（0.4625）。**storm run＝138-207+**（n60_1 138/n60_2 172・peer caught up 78/207）→ **最悪**（abort/timeout）。乖離の強さは rollback 頻度と単調相関。
9. **入力パスはコード両 PATH 整合**: per-port model は forward（ggpo_session.cpp:621-632）と **rollback 再計算（1204-1211）**で整合（inputs[0]+inputs[1]・useButtons2・"re-simulated state would not match the saved one" コメントあり）。入力スクリプトは host 間 SHA256 同一（51621E46…／B0B65896…）。fi.frameNumber は diagnostic のみ。step() は buttons/buttons2 のみ注入（ps2_runtime.cpp:6564-6570）。
10. **P2-b 完了済みだが D3 は静的検証のみ**: D3 PASS drift=0（commit d902331・サブシステム save/restore: RPC/SIF/audio＋VU＋IOP フル状態）＝mid-run save→restore→再実行の**静的**シナリオ。**動的オンライン rollback**（入力補正＋peer-wait barrier＋network thread 並行＋31-44 frame offset）は D3 未カバー。**既知不整合**: current-task.tsv 行17（g3-determinism）が「P2-b Stage 1 実装進行中／D3 FAIL 残留」のまま — p2b タスク（2026-12-09-p2b-ggpo-impl.md「P2-b 完了・D3 PASS」）に対し stale。g3 タスクの Status 行のため**単独では rewrite せず報告のみ**。

**B. 機構候補（ランキング・証拠付き・未確認は未確認と明記）**

- **M1（最有力): rollback 動力学／prediction-confirmation サイクルが乖離源** — 証拠 #8（相関）#7（onset turbulent）#5（再 save）#4（断続形態）。副仮説（いずれも未確定）:
  - **M1a（測定 artifact）**: checksum ログは leading seat の **prediction 時点 state**（confirmation horizon を超える forward frame）を含む → 54% 差のほどは prediction noise で、真の resolved state はより近い可能性。**paircheck の重複行処理＋SeatLog 実測でないと判定不能**。
  - **M1b（実乖離）**: rollback 再計算後の実 state 乖離（入力補正／再計算パスの動的 gap・D3 静的カバー外・例: pad 注入状態／barrier retry パス／再計算の二重適用）。
  - **M1c（host フィールド）**: 再計算時に書かれる host 依存 64bit フィールド（#3 の上位32bit のみ blip＝特定フィールド差候補）。
- **M2（強い・環境要因): host timing/stall 感応が M1 の rollback 頻度を駆動** — 証拠: .104 ping 39-307ms／send_q 蓄積／conn-badge 作成失敗（error 1158）／CaptureFrames I/O stall（abs 4500,6000,16000,20000,24000）／GPU window 競合 vs .114 headless クリーン → 低 RB → 収束。**flip（座位が A/B どちらの軌道か）＝pacing 依存の seat offset/rollback timing**。CaptureFrames は .104 限定の構成差（**因果未確定** — M2 の構成要素か独立か）。
- **M3（弱）: charselect-sync race** — entry hash MATCH@5505＋session 0-7108（abs 5505-12613）一致 → charselect 段階は同期済。onset はるかに後続。
- **M4（除外）**: 入力供給差（スクリプト SHA 同一・press 行 diff=0）・per-port model コード欠陥（両パス整合）・candidate #1 の N 自体（軌道集合 {A,B} は N 不変）・capture の状態破壊（quiescent boundary での read-only PNG・rollback 再 capture は同一 overwrite）。

**C. desync リスク評価（adoption 関連）**

- 乖離は **baseline**（N=10 でも発生・.104 gate n10 も分離）— **candidate #1 由来ではない**。N=60 は flip（pacing）に影響しうるが軌道集合 {A,B} は不変。
- entry-gate は **desync 再戦を安全に拒否**（abort・desynced match をoplay しない）— 安全属性はpositive。
- match 内: 16000 で描画同一（#6）→ プレイヤーは同一ゲームを見ている可能性が高い。ただし実 rdram 乖離は存在（17807 mismatch）→ **state 依存機能（再戦／リプレイ／永続化）の latent リスク**。
- **オンライン展開リスク**: 実 LAN（2 peer・timing 差）で .104 型 turbulent（#7）が再現すれば乖離＋再戦 abort リスク。**機構確定には切り分け run＋SeatLog 実測要**（M1a artifact vs M1b 実乖離の判定が adoption 判断の鍵）。

**D. 切り分け run 設計（A/B 完了後実施・.104 のみ・GPU 競合なし・各 ~8-15分）**

- **IR1（決定打: confirmed input 収束＋乖離フィールド特定）**: .104・N=60・target 14000 abs（session 7109 onset＋余裕カバー）＋ **SeatLog ON**（-SeatLog）＋ **rdram dump**（-RdramDumpFrames abs 7100,7146,7160,12600,12614,12647,12651,12660 ＋ -RdramDumpDir）＋既存 checksum/rollback/peer-stats。**DEBUG=1 は付けない**（per-frame cerr slow-mode・KI-46）。解析: (1) onset 近傍で SeatLog in0/in1 の座位一致 → **M1a/M1b 判定**（confirmed input 一致で state 乖離＝M1b/host 依存・input 乖離＝入力パス）(2) onset frame の rdram dump byte diff → **差 address/フィールド特定**（#3 上位32bit blip フィールド・M1c 確定）(3) 重複 frame の修正 vs forward 比較 → artifact 判定。
- **IR2（CaptureFrames 因果）**: .104・N=10・target 14000・**CaptureFrames なし**（vs2p_fight_run の -NoCapture 変数要・または online_seat_launch 直呼び）＋ SeatLog ＋ checksum。収束（rate~1.0）→ **CaptureFrames 因果（M2 確定）**。なお乖離 → host/timing baseline（capture 構成要素は除外）。
- **IR3（任意・cross-host）**: .114＋CaptureFrames → 乖離するか。IR2 が曖昧な場合のみ。ユーザーの .114 使用制限（事前確認＋ソース同一性）が適用。
- **IR0（flip 再現性）**: r2 A/B の N=60 腕 3 回の checksum でカバー（腕間 s1 軌道一致性）— 追加 run 不要（r2 腕完走時）。

**E. r2 A/B 解析準備**: paircheck 所在不明 → 比較スクリプト再作成（docs/ai/tmp・scratch）。項目: (1) clean 腕判定（3+3）(2) 腕内 seat rate（乖離安定性）(3) 腕間 s1 軌道一致性（flip 再現性）(4) [ggpo:timing] load chain min/avg/max（clean 腕のみ・timing は code=0 のみ flush）(5) saveFull 数（~1651 vs ~275 期待）(6) storm 分類（rollback/peer caught up 数）(7) 終端種別/N 依存。

### 静的診断 追記（arm1 解析＋run 間軌道割当検証・2026-12-16 16:44・A/B r2 実行中）

**解析ツール確定**: `tools/analysis/item1_input_check.py` が旧 paircheck の後継（座位 checksum 一致率＋first_divergence＋rollbacks＋peer-stats＋[ggpo:seat] 入力 swap/double-apply 検査＋capture pixel diff・frame space 文書化: ggpo_frame = frameNo − B0・B0=battle entry）。docs/ai/tmp の paircheck は所在不明（glob 不在・削除済みか）→ r2 解析は本ツール使用。

**arm1（r2 n10_1・clean・wall 491s）実測**:
- checksum agreement: overlap=16496 match=7629 mismatch=8867 **rate=0.4625・first_divergence=7109**（gate n60 と同一構造 → .104 乖離は N 依存しない baseline の再確認）。乖離フレームは 7109/7142/7146/7172/7275 の単点 blip → **7491 以降多発**（7491-7494・7549-7552・7642-7649…）。
- rollbacks=225（s1 113／s2 112 対称）・depths=[1..7]（ring 64 budget 内に余裕）・peer rows=16495。
- **captures 全 4 枚（4500/6000/16000/20000）座位 pixel 同一（diff_px_pct=0.0・mean_abs_diff=0.0）** — 乖離 onset（session 7109＝abs ~12614）後続の 16000/20000 でも描画同一 → **乖離は非描画 state**（プレイヤーは同一ゲームを見ている）。gate n60 の PNG ハッシュ一致（f6000/f16000）も同構造。
- timing（clean のみ flush）: save avg 3931us・checksum avg 2389us・**load n=113 avg 7306us**・step avg 8591us／max 1.81s（outlier 1 frame）・saveFull n=1689（期待 ~1651 整合）・eeLazyFlush total=5.7M 活性（**C1 adopted 既定 ON の状態での N 比較＝設計通り**）。
- event checks 全 MISSING（seat-log frames=0・SeatLog OFF のため検査空振り）→ **IR1 で -SeatLog 必須が確定**（無いと入力パス検査が vacuous）。

**run 間軌道割当検証（重要な訂正 — 既存「config 相関反転」は小サンプル artifact の可能性）**:
- **r1 n10_1_s1 vs gate n10_s2: rate=1.0000（16496/16496）** → r1 n10_1 の seat1 は gate n10 の seat2 軌道（=B）上。
- **r2 arm1_s1 vs gate n10_s1: rate=0.4625** → arm1 seat1 ≠ gate n10 seat1 軌道 → arm1 s1=B（排除による特定。直接確認は arm1_s1 vs gate_n10_s2 で可）。
- **割当マップ**: gate n10（14:41）s1=A/s2=B・gate n30/n60（14:4x-5x）s1=B/s2=A・**r1 n10_1（15:14）s1=B/s2=A・r2 arm1 n10_1（16:28）s1=B/s2=A**・.114 両seat=B（収束）。
- → **軌道割当は run-to-run 双安定（config 安定ではない）**。同一 N=10 構成で gate と r1/r2 の間で割当反転。既存記録の「config 相関反転（n10 vs n30/n60）」は gate 3 run のみ基準＝小サンプル artifact の可能性大。**B が多数派軌道**（.114 両seat＋gate n30/n60 s1＋r1/r2 n10 s1）、**A が少数派**（leaky seat 候補）。.114 両seat B＝leak 無し。
- **含意**: ver2 の「flip は config 安定か run-to-run jitter か」は既存データで **run-to-run jitter 存在**が回答済（gate vs r1/r2 反転）。IR0（flip 再現性）は r2 の N=60 腕 3 回の s1 割当一致性で追加検証可能（arm1 と同一なら r2 窓内安定、反転なら run-to-run 反転再確認）。割当（どちらの seat が A に leak するか）は run 毎の timing（handshake/connection/pacing 詳細）で決定 → **M2（host timing 感応）の説明力強化**。M1（rollback 動力学）は乖離源候補として維持（arm1 RB 225・乖離あり vs .114 RB 4-7・乖離なし）。
- **desync リスク評価更新**: 乖離は非描画（capture 全frame pixel 同一）→ 単一 match ではプレイヤー体感への影響なし可能性が高い。ただし実 rdram 乖離は再戦 entry（abs 17807）で entry-gate が検出 → **再戦／リプレイ／state 永続化の latent リスクは維持**。entry-gate の安全 abort は有効に機能（desynced match をoplay しない）。

### A/B r2 結果＋run 間 seat ペアリング反転再現＋clean run 二次 entry 未達＋IR1 投入（2026-12-16 17:17-17:4x・c1b1_ab_r2 完走・判定: **perf A/B 判定保留**）

**run**: c1b1_ab_r2（16:28:54-17:17:07・48m12s・exit 1・fault-tolerant harness＋腕別 launcher TimeoutMs 900s＋SEAT_NONZERO_EXIT ゲート）。**clean 2/6**（clean_n10=2/3・clean_n60=0/3）。

**腕結果＋終端分類**:

| arm | N | wall | status | 終端分類 |
|---|---|---|---|---|
| n10_1 | 既定 | 491s | CLEAN | code 0/0・rate 0.4625・first_div 7109・RB 225（113/112）・timing flush ✓ |
| n60_1 | 60 | 635s | FAILED | **desync abort**: entry-gate MISMATCH @abs 13336(s1)/13343(s2)・0x1eac8a9597022a4 vs 0xcc4b90e5378ac15e 相互入替 → _Exit(2)・乖離は第1戦闘中に発生（r1 の 17807 とは別 entry） |
| n10_2 | 既定 | 173s | FAILED | **seat1 GPU window transient 失敗**: child_window_failed err=1158＋overlapped_window_failed err=1158 → gs-backend fatal（no CPU fallback・ps2_runtime.cpp:4419 quick_exit(2)）・seat2 は peer 離脱で 172s exit 0 |
| n60_2 | 60 | 176s | FAILED | **seat1 WGL transient 失敗 → AV クラッシュ**: GLFW 65544（WGL dummy context current 失敗）→ exit -1073741819（0xC0000005）・err log 0B・seat2 は 176s exit 0 |
| n10_3 | 既定 | 513s | CLEAN | code 0/0・rate 0.4625・first_div 7109・RB 236（120/116）・timing flush ✓ |
| n60_3 | 60 | 905s | FAILED | **rollback ストーム → 900s timeout kill**: abs ~15660-15690 で add_local_input failed rc=4 反復（rc=4=GGPO_ERRORCODE_PREDICTION_THRESHOLD・peer-wait barrier）＋RB depth 7＋peer caught up サイクル・err log 1.98MB（~15690F 到達） |

- **GPU transient 2/6 腕（n10_2/n60_2）＝.104 環境の交絡要因**（r2 harness は retry なし）: いずれも seat1・起動後 20-30s・前腕終了後 0-1s の連続起動窓・err=1158 は conn-badge 失敗と同一 signature・GLFW 65544 は WGL context 失敗。**candidate #1 非関与**（N=10 と N=60 両方に発生・GPU 初期化経路）。launcher ドキュメントは既に "transient GS window-creation failure"（ConnectTimeoutMs 引き上げ推奨）を明記済み。
- **n60_3 ストーム**: abs ~15660（r1/r2 の N=60 ストーム圏 15660-15690 一致）→ RB ストームで減速 → 900s 内に 22000F 未達。

**seat ペアリング反転の再現（run 間・3 系統統計の完全一致で確認）**:
- arm1 腕内（n10_1 s1vs s2）・arm5 腕内（n10_3 s1vs s2）・cross-run（n10_1_s1 vs n10_3_s1）の 3 比較が**完全一致**: `overlap=16496 match=7629 mismatch=8867 rate=0.4624757516973812 first_divergence=7109`（16 桁一致）。
- 解釈: **n10_3 の seat 軌道割当が n10_1 の完全入替（s1↔s2）**＋A-vs-B 乖離パターンは順序対称 → 統計同一。arm1 s1=B → arm5 s1=A・**既存割当マップ（双安定）と整合**。
- **軌道決定論も確認**: T1/T2 が run ペア内で完全再現（統計一致がビット再現の証拠）→ run 間割当反転は軌道ドリフトではなく**双安定の選択**。M2（host timing 感応）の説明力がさらに強まる。

**clean run は二次戦闘 entry に未達（entry-gate では M1a/M1b 判定不能）**:
- n10_1/n10_3 の scene-trace は 3 変化のみ（frame 0 enum0 → 4627 enum1 → 5505 enum2=battle・SCENE_TRACE=1）・**scene は 22000F まで enum2 滞留**・entry-gate は MATCH @5505 hash=0x15adf9999b186a51 の 1 件のみ。
- → **"clean exit 0" ≠ "乖離なし"**: rate 0.4625 の乖離は存在するが再戦 entry に未達（戦闘終了せず）→ abort 非発火。n60_1 は対照（13336 に再戦 entry 到達 → MISMATCH → abort）。
- **M1a（rollback 再計算の測定 artifact）vs M1b（実 state 乖離）は既存データで判定不能** — clean run の乖離は戦闘間検証を受けていない。**IR1 の rdram バイトダンプが決定的**。

**perf A/B 判定: 保留（clean 3+3 未達）**: N=60 clean 0/3 → r2 データでは N=60 perf 比較を出せない。N=10 clean wall 491s/513s・RB 225/236。旧 gate n60 429s（clean・RB=81）は旧 harness（baseint_gate・条件差あり）のため**参考のみ・比較不可**。**r3（N=60 clean 確保＋GPU transient retry 内蔵）を提案** — IR1/.114 結果と合わせて報告し、実施はユーザー判断。

**IR1 投入済（決定打・.104・A/B 完了後 runner 空き）**: `ir1_104_run`（pid 17556・log `scratch/ir1_104_run.log`・harness `docs/ai/tmp/ir1_104.ps1`）。構成: N=60・**target 14000 abs**（onset 12614-12651＋再戦 ~13336 をカバー・ストーム圏 ~15660 を回避）＋**SeatLog ON**（PS2X_GGPO_SEAT_LOG=1）＋INPUT_LOG＋SCENE_TRACE・**rdram dump abs 12600,12605,12614,12647,12651,12660,12665**・**per-seat dump dir**（scratch/ir1_104_dumps/<tag>-seat1/2・dump ファイル名 rdram_<frame>.bin に seat id なしの衝突回避）・captures なし・SAVE_PROFILE なし・DEBUG なし・**GPU transient retry ×1**（gs-backend fatal/pcsx2gs-fallback signature のみ再試行・desync abort/timeout は有効結果として非再試行）。
- **dump frame space 確定**: main.cpp:1592-1599 `frameNo == df` 比較＝**絶対 frameNo** → session 相対 onset（7109/7142/7146）は +5505 換算（12614/12647/12651）＋pre-onset 12600/12605＋post 12660/12665。
- 解析計画: (1) **dump 座位バイト diff** = rdram の実体: 同一 → M1a（checksum 測定 artifact）・乖離 → M1b＋**乖離 address/フィールド特定**（M1c 確定・#3 上位32bit のみ blip のフィールド候補）(2) SeatLog confirmed input の onset 近傍座位一致 → 入力パス vs state パス判定 (3) 重複 frame（再計算 re-save）の修正 vs forward 比較。

**IR2-.104（CaptureFrames 因果）は IR1 依存で保留**: dump バイト同一（M1a）→ capture は乖離無関係・IR2 不要。バイト乖離（M1b）→ 再評価（capture × GPU transient の交絡残り）。**IR2-114（.114＋capture）は .114 結合ジョブに組込み済**（c2a-gate-flipir114・7 run・build 完了後投入）。

**#2a judge build 状況**: .114 c2a_judge_build 実行中（16:54:48 投入・vendor clean gate PASS HEAD 8d2feaa=#2a ブランチ確認済・fresh configure＋_deps 再取得（raylib/imgui/sdl2 ~600MB clone）・**sccache なし**（フルコンパイル・30-60 分見込み）・完了通知待ち）。

### IR1 結果（2026-12-16 17:22-17:28 run・解析 ~17:45・判定: **M1b（実乖離）確定 — 乖離は小さく構造化されたミラー入替（~360B・BSS 6ページ）・非描画・SWAP-SUSPECT は item1 artifact**）

**run**: ir1_104_a1（**CLEAN**・wall 342s・code 0/0・N=60・target 14000・SeatLog ON・rdram dump 7 frame×2 seat×32MB 完全ダンプ（main.cpp:1600 PS2_RAM_SIZE）・retry 不要）。戦闘 5505-13180（scene-trace: enum2→enum1 @13180・戦闘終了）— 14000 までに二次 entry 非達 → entry-gate MATCH @5505 のみ → abort 無し。RB 50/48・checksum frames 7677。

**決定判定 — rdram バイト diff（docs/ai/tmp/rdram_diff.py・rdram_diff2.py hexdump）**:
- 全 7 frame（12600-12665）**DIFF・~360B/frame（rdram_diff2: 20 クラスタ/1038B・overlap 込）・first offset 0x3099F8 全 frame 同一・4KB ページ 6**: 0x309000-0x30AFFF / 0x316000 / 0x35D000 / 0x35F000-0x360FFF（**全て ELF BSS 域 0x2FC380-0x39B100 内**）。
- **M1a（測定 artifact）除外**: rdram バイトが実際に異なる → **M1b（実 state 乖離）確定**。ただし 32MB 全損ではなく **很小・構造化乖離**。

**乖離形態（hexdump 実物）— ミラー入替構造（座位間でペアが入れ替わる）**:
- **ペア構造体入替**: 0x309A1C↔0x30A5B4（170B×2）＋0x309B58↔0x30A6F0（170B×2）: seat1 構造体A（4×0x28＋カウンタ 0x1505→0x1525）＝seat2 構造体B、seat1 構造体B（4×0x03＋0x1421→0x1441）＝seat2 構造体A。カウンタは ~0.5/frame 逓増（12600→12665・両構造体）。
- **マーカー入替**: 0x3099F8↔0x30A590（0xADFF パターン・s1=0/0x10・s2=0xADFF 一定）＋0x309B34↔0x30A6CC（0x81FF）＋0x316F80↔0x316F98（2B 版・ミラー）。
- **フラグ配列入替**: 0x35D714↔0x35D9A4（54B・0x00×16 vs 0x01×16＋共有 0x80808080 中枢）＋0x309E28↔0x30A9C0（41/73B・0/1/2 小整数配列・**ラッチ安定**＝時間不変）。
- **入力風レコードバッファ スロット入替**: 0x35FC9C/0x35FD1C/0x35FD90（18B×3: 先頭2B=`ff 7f`(0x7FFF SQUARE) or `ff ff`/`00 00`＋0x80808080＋12×00/01）vs 0x35FF1C/0x35FF9C/0x360010（ミラー）— **seat1 アクティブ レコードはグループ1・seat2 はグループ2（互いのグループはゼロ）＝ダブルバッファ現スロット入替（ping-pong 位相不一致の signature）**。

**onset**: checksum は session 3988（abs 9493）まで完全一致・**3989（abs 9494）以降 3688/3688 frame 全不一致（100% 永続）** — gate n60/arm1 の断続 46% とは別の形態。**onset は run 毎に変動**（今回 abs 9494 vs 既存 abs 12614）→ 固定ゲームイベントではなく timing/rollback 依存。dump 窓（12600+）は onset から 3000+ frame 後で安定 ~360B → 乖離は速やかに 6 ページへ飽和。

**SWAP-SUSPECT ×512 = item1 検査の偽陽性（確定・ artifact）**:
- item1 ロジック（item1_input_check.py:169-204）: seat1 イベントの正キュー=in0・誤キュー=in1・**両座位ログ**で他キュー出現を wrong_queue 加算 → verdict=SWAP-SUSPECT。
- **両 mash スクリプトが同一 SQUARE マスク 0x7FFF を使用**（p1: RIGHT+SQUARE／p2: LEFT+SQUARE）→ seat2 自身の SQUARE が in1 に正当出現（per-port model: 両座位が同一入力集合を消費）→ 「誤キュー」と誤検出。512 ≈ 両座位 SQUARE イベント総数・OK×3（RIGHT/LEFT 固有マスク）・MISSING×40（戦闘前イベントの negative ggpo 範囲＋戦闘終了後）。
- → **入力パスは正常（M4 除外と整合）**。実乖離は rdram ~360B 構造化フィールドのみ。

**機構候補（更新・推測は推測と明記）**:
- **最有力（推測・未確定）: 動的 rollback 時の save/restore 隙間** — 本 task 記録行「動的オンライン rollback（入力補正＋peer-wait barrier＋network thread 並行＋offset）は D3 未カバー」が該当領域。RB 50/48（座位差）＋ダブルバッファ スロット入替＋onset 可変（timing 依存）が整合。rdram 全 save/restore なら BSS もカバーされるはず → **入替 originates が host 側 index か save/restore 盲点か未確定**。
- 代替（推測）: **プレイヤー相対レイアウト**（self/opponent データがミラー slot に格納され設計上差になる）— ただし entry hash MATCH（5505）＋onset が戦闘中盤（9494・setup 時ではない）に整合せず（設計差なら session ~0 から乖離するはず）。
- 除外: M1a（バイト diff で実乖離証明）・入力パス（SWAP=artifact）・capture 状態破壊（read-only・pixel 同一既証）。

**含意と判定**:
- **乖離は実在（M1b）だが非描画・小（~360B）・構造化** → 単一 match のゲームプレイ影響は従来どおり低（描画同一＋match 正常完走）。**再戦/リプレイ/永続化の latent リスクは実在**（entry-gate が desync 再戦を abort = 安全網機能は有効）。
- **adoption HOLD 維持**（機構未確定＋ユーザー判断待ち）。candidate #1（N=60）は乖離源ではない（baseline N=10 も同乖離・onset 形態は異なり得るが両方実乖離）。
- **次期診断提案（ユーザー判断）**: (1) **onset 直前 dump run** — 最初乖離 frame 特定（dense dump 例: abs 9400-9600・onset run 毎に変動するため checksum 窓＋dump 併用）→ 最初乖離フィールドの直接証拠（**推奨**: 証拠が直接・run コスト低 ~6分）(2) Ghidra で 4 領域（0x309000/0x316000/0x35D000/0x35F000）の symbol 化試行（BSS グローバルは通常無名・ゲームコード参照経由の可能性）(3) rollback パスの save/restore 盲点の的を絞ったコードレビュー（D3 未カバー領域）。

### rollback save/restore 盲点コードレビュー（2026-12-16 ~17:45・IR1b 実行中並行・**確認済事実と推測を分離**）

**確認済コード事実**:
1. **delta save 既定 ON**（ggpo_session.cpp:139-143: `env==nullptr||strcmp(env,"0")!=0`・iso11 2026-12-11 以降）→ IR1/A-B/gate 全 run が delta mode。
2. **KI-42「battle-window marking completeness is unverified」が文書化済みの残存盲点**（ggpo_session.cpp:135-136・"desync detection (§7.6) is the backstop"）— boot-window gap は解消済・page-907 (0x38b000) MC write-back は修正済（MemoryCard.cpp markMcRdramWriteback）だが **battle-window は未検証**。
3. **unmarked write は delta save に絶対に入らない**（ps2_rdram_write_trace.cpp:40-41 "a page written-but-unmarked never reaches saveStateDelta"＝KI-42 discriminator・saveStateDelta ps2_runtime.cpp:6409-6456 は bitmap mark ページのみ収集＋per-page consume＋always-full remainder）→ **mark 漏れページ＝delta chain での data loss（base 価値に stale 化）**。
4. loadStateDelta は delta 適用後 `resetRdramDirtyTracking()`（6477 "bypasses chokepoints — re-baseline"）→ load 側 stale bitmap なし ✓。chain 復元 contract（base→delta 順適用・gap 時安全失敗）確認。
5. **GameState struct coverage は完全**（ps2_runtime.h:574-644）: rdram＋scratchpad＋iopState（フル IOP）＋gsVram＋GS/VIF/DMA regs＋eeTimers(4)＋TLB＋ioRegisters（DMAC/GIF 等）＋VU0/1 code/data＋codeRegions（SMC）＋**rng（host static g_newlibRandNext）**＋**R5900Context cpu（EE CPU レジスタ）**＋guest heap＋scheduler＋RPC/SIF/audio＋VU0/1 interpreter＋pending GIF transfers → **EE レジスタ/RNG/サブシステム盲点は除外**（struct level は完全）。
6. **.114 selfcheck PASS だが .104 は untested**: dbg60（.114・DEBUG=1）selfcheck match=1 diffPages=0 全 frame（＝chain が live rdram を完全再構築→その窓の marking 完全）一方 **.104 全 run は DEBUG off（selfcheck 無効）→ .104 の marking 完全性は未計測**。
7. **入力/タイミングは乖離源でない再確認**: 再計算 per-port model は forward と同一集合（onAdvanceFrame:1204-1211）＋peer-wait barrier retry は state-neutral（main.cpp:2033-2068・synchronize_input 失敗は step 前 return・"Never advance with a guessed input"）＋fi.frameNumber=_framesSimulated++ は host 診断のみ（step() は buttons/buttons2 のみ注入・ps2_runtime.cpp:6564-6570）。
8. **re-sim 再 save で乖離が compound する経路**: 309 duplicate checksum 行＝re-sim 中に onSaveGameState 再呼出・ring slot を re-sim state で上書き → re-sim state 自体に gap（unmarked write）があれば ring に乖離 state が保持され後続 rollback も乖離 base を参照。

**本命仮説（推測と明記）**: **KI-42 battle-window dirty marking gap** — battle 中の unmarked write が delta save を抜け、restore が base  era stale 値を保持 → 該当ページのみ乖離。**ミラー入替形態＝ping-pong/ダブルバッファの phase index ページが stale 化**のシグネチャ（seat ごとに異なる rollback base／staleness 窓（base 以来 N-1 frame 以下・N=60 で最大 59 frame）→ phase 不一致 → バッファ内容入替）。onset の run 毎可変（9494 vs 12614）＋onset 後 100% 永続＋非描画（BSS 内部）と整合。.114 収束＋selfcheck PASS 対 .104 乖離＋untested は「marking gap が host/timing 依存」の可能性と整合（**未確定**）。

**決定打テスト（autonomous sampling として実行可・提案）**: **DELTA=0 bisect run**（ggpo_session.cpp:884-887 bisect mode: full save 毎 frame・delta/mark 非依存）— env `PS2X_GGPO_DELTA=0` のみ変更・他は IR1 同一条件（N=60・target 14000・ObsChecksum＋INPUT_LOG＋SCENE_TRACE・dump/DEBUG/SeatLog/capture なし）→ **乖離消失（rate~1.0）＝KI-42 marking gap 確定／乖離残留＝delta marking 単一原因でない**。harness `docs/ai/tmp/bisect_delta0_104.ps1`（GPU transient retry×1 同形式）。**IR1b 完了後起動**（runner 直列・1 本同時禁止）。次段: .104 DEBUG=1 selfcheck（diffPages 直接証拠・per-frame cerr heavy 摂動）→ KI-42 write-trace（VEH・writer 同定・最重）。

**Ghidra symbol 化: 見送り（判断記録）** — BSS グローバルは通常無名・headless 解析の工数が cheap でない・IR1b/.114 ゲート作業を圧迫しない条件（ユーザー指示）を満たさない → 保留。

### IR1b onset bracket run（2026-12-16 17:37-17:43・**収束 run・onset 未捕獲**）＋DELTA=0 bisect 起動

**IR1b 結果（ir1b_104_b1・exit 0・343s≈IR1・bracket dumps 7×2・entry-gate MATCH 5505 hash 0x15adf9999b186a51 ✓）**:
- **checksum: 8493/8496 一致（99.96%）** — mismatch は最終3フレーム（abs 13998-14000・終了直後）のみ・**persistent 乖離なし**（IR1 の onset 9494 が再現しない）。
- **dumps: 9400/9500/9600 IDENTICAL・12500 DIFF 20B first=0x30A590（IR1 marker swap offset・signature ページ群 0x30A/0x316/0x35D/0x35F-0x360）・12600/12650/12700 IDENTICAL** → 12500 の 20B は **rollback 再計算過渡 state**（12600 で再収束・persistent ではない）。
- **dump 摂動の発見（方法論的に重要）**: IR1b（early dumps 9400-9600 = IR1 onset の 94-106 frame 前・32MB×2 I/O burst）は収束、IR1（early dumps なし）は 9494 で乖離 → **dump I/O が軌道割当を shift し得る**（または双安定抽選の運）。計測行為そのものが被計測系を摂動する。
- offset drift: dump_abs − session_frame = 5543-5745（一定 5505でない）→ dump counter と checksum counter は単純並進でない（rollback 再計算影響の推測・onset 換算は entry-gate 5505 anchor・IR1 整合）。

**bracket protocol 判定**: onset は両 window 外（persistent onset 自体なし）→ **known/unknown 記録**・**follow-up bracket run はスキップ（理由記録）**: (1) dump 摂動で再収束の高確率、(2) checksum-only は field data なく snap-vs-grow 未解決のまま、(3) **DELTA=0 bisect が決定打**（優先）。**Known**: onset ∈ {9494 (IR1), 12614 (gate×4)}・field data は IR1 のみ（12600+・~360B ミラー入替・6 BSS ページ）・12500 過渡 20B（収束 run 内の rollback signature）。**Unknown**: field-level onset dynamics（snap vs grow）・dump 摂動→軌道 shift の機構・最終3フレーム差の存続性（終了直後で増幅観測前に run 終了）。

**DELTA=0 bisect 起動（17:52・pid 456・~8分・log scratch/bisect_d0_104_run.log）**: `bisect_delta0_104.ps1`（PARSE OK）— PS2X_GGPO_DELTA=0（full save 毎 frame・marking 非依存・ggpo_session.cpp:884 bisect mode）・N=60・target 14000・**dumps なし**（最小摂動・IR1 同 pacing 設計）・ObsChecksum+INPUT_LOG+SCENE_TRACE+CHARSELECT_SYNC。**判定**: 乖離消失（rate~1.0）= KI-42 marking gap 確定／乖離残留 = delta marking 単一原因でない。**交絡注記**: DELTA=0 は save コスト +~12%/frame（pacing shift）→ 収束は「marking 修正」と「pacing が race window を外した」の区別が不可；乖離なら marking 単一原因でないことは明確。no-dumps 設計により IR1b（early dumps→収束）対 bisect（no dumps→?）で dump 摂動仮説も間接確認可能。

**運用修正（2026-12-16 ~18:00）**: relay live profiles.json（`\\192.168.2.114\Build\relay\profiles.json`）末尾に trailing comma（strict JSON 無効 — c2a-gate-flipir114 が最後のエントリとして挿入された際に混入）→ `docs/ai/tmp/fix_relay_profiles.py` で修正（comma 除去＋runTimeoutMinutes 75→150＋書き込み前 json 検証＋BOM 保存）。repo 正典側も timeout 同步引き上げ（commit `2852eab`）。relay は再起動不要（ホットリロード — add_judge_profile_114.ps1 の実績：挿入→直後の投入成功）。

### DELTA=0 bisect run 結果（2026-12-16 17:48-17:56・**乖離残留 → KI-42 marking gap は単一原因として否定**）

**Run**: bisect_d0_a1・exit 0・wall 471s（IR1 343s 対 +37% = full save コスト）・N=60・target 14000・**delta-save gate OFF 確認（両 seat）**・entry-gate MATCH 5505 hash 0x15adf9999b186a51 ✓。

**判定（bisect_onset.py）**: **867/8496 frame mismatch（rate 0.8980）— 乖離は消失しない**。first diff session 7109 = **abs 12614（gate n10 run の first_div 7109 と完全一致）**。構造: transient 単一 frame 7 件（12614/12647/12651/12677/12780 等 = rollback 再計算過渡・再収束）＋ **persistent tail session 7642-8495 = abs 13147-14000（854 frame 100% mismatch）**。

**KI-42 仮説ステータス**: **単一原因として反証** — full save 毎 frame（marking 非依存）でも乖離残留 → 乖離源は delta ページ marking だけでは無い。**新本命仮説: saveStateRemainder / restoreStateExceptRdram の coverage gap**（サブシステム状態が未保存／未復元 → rollback 後 stale → 両 save mode で乖離 — bisect DELTA=0 ＋ gate DELTA=ON 両乖離と整合）＝レビュー継続対象。

**natural onset の発見**: session 7109（abs 12614）first diff が N=10（gate/r2 arm）と N=60 DELTA=0（bisect）の両方で再現 → **決定論的トリガ**（random race ではなくゲームイベント／入力ストリームの特定 frame — 戦闘 5505-13180 中段・ラウンド遷移候補）。IR1（SeatLog＋late dump）onset 9494 は摂動値・IR1b（early dump）収束は摂動抑制。**無摂動 natural onset ≈ 12614（transient）／13147（persistent・bisect）**。

**2 bracket run（bracket2）起動**: user プロトコル max-2 run 枠（IR1b=1 枠目）の 2 枠目 — bisect が特定した **natural onset を bracket**: dump {12600, 12614, 13000, 13100, 13150, 13200, 13300}（7×2=448MB=IR1 級 I/O）・**DELTA=0**（clean field 同定: marking 交絡なし・rdram 乖離＝logic/remainder gap）・**SeatLog なし**（無摂動・bisect 条件）・early dump なし（IR1b 教訓）・N=60・target 14000・ObsChecksum＋INPUT_LOG＋SCENE_TRACE。IR1 dump（12600/12614・DELTA=ON 摂動・ミラー入替 signature）との直接比較可能。

### saveStateRemainder / restoreStateExceptRdram coverage レビュー（2026-12-16 ~18:05・**remainder gap 仮説は格下げ**）

**確認済コード事実（ps2_runtime.cpp:6067-6403 読取）**:
1. **save↔restore 対称・完全**: remainder 15 セクション全性に corresponding restore 存在 — scratchpad／iopRam（#2a clear＋size-check skip＝dead mirror no-op）／gsVram（GPU clear・CPU assign・P1 設計）／GS regs／VIF0/1／DMA×10／eeTimers×4（count/mode/compare/hold/clockRemainder）／TLB／ioRegisters／VU0/1 code+data／codeRegions（SMC）／RNG＋CPU（R5900Context）／guest heap（async callback stack floor/top＋blocks 含む）／transient（GIF・VIF0/1 pending・completedDmacCauses・path3Masked/Fifo・vif1PendingPath2・stalledDrainChannel・gifArbiterQueue）／RPC+SIF+audio host state／VU0/1 interpreter（decode cache 無効化＋再構築）／IOP subsystem（フル）／EE scheduler。**coverage 欠落は発見されず → 「remainder gap」仮説は downgraded**。
2. **GPU バックエンド VRAM は rollback 対象外**（pcsx2gs authoritative・mirror clear）— display-only・state 乖離源でない（既知 limitation: rollback 後 visual artifact 残り得る）。
3. loadState（6215-6225）: rdram memcpy＋resetRdramDirtyTracking＋restoreStateExceptRdram ✓。saveStateDelta（6451）／loadStateDelta（6479）も同一 remainder ペアを呼ぶ ✓（delta/full 両 mode で remainder 同一）。

**bisect 反証後の乖離源候補**（DELTA=0 でも乖離残留・remainder 完全）:
- **(a) GGPO 再計算／prediction ロジック層**（guest save/restore 外): 再計算が original sim と不同 state を生成、または seat 間の confirmed input 集合の差異。
- **(b) struct 外 state**（深層監査要・推測レベル）: async callback キュー本体（floor/top address のみ保存）、VU/EE recompiler cache metadata 等。
- **(c) 決定論的ゲームイベント × rollback 相互作用**: onset session 7109（abs 12614）の robust 再現（N=10/N=60・DELTA on/off 横断）→ 決定論的トリガ候補。**scene-trace は 5505 以降 enum 変化なし**（bisect log 0/4627/5505 の3行・enum=2 継続）→ ラウンド遷移は戦闘内部イベント（scene 遷移ではない）。bisect persistent tail 13147（戦闘終端 13180 の33 frame 前）は match 終盤候補。
- **bracket2 run（DELTA=0・natural onset bracket・late dump・SeatLog なし）が field-level data の経験的決定打**（実行中・~18:08 JST 完了見込み）。

### bracket2 run 結果（2026-12-16 17:58-18:05・**signature 安定＋save-mode 独立確定・onset は仍 varies**）

**Run**: bracket2_104_b1・exit 0・wall 408s・N=60・DELTA=0・target 14000・dumps {12600,12614,13000,13100,13150,13200,13300}・SeatLog なし・entry-gate MATCH 5505 hash 0x15adf9999b186a51 ✓・delta_gate OFF ✓。注: checksum は session 8330（abs 13835）まで — target 比 165 frame 短（＝**戦闘終了**: scene enum2→enum1 @13834・runner は戦闘終了で exit — 並行作業2a 詳細参照・早期終了バグではない）。

**onset（bracket2_onset.py）**: first diff **session 4644 = abs 10149・100% persistent（3687/3687・単一 run）** — transient 段階なし（bisect と対照: transient 7109＋persistent 7642）。**onset は仍 run 毎可変**: IR1 3989（9494）／bracket2 4644（10149）／bisect＋gate-n10 7109（12614）→ **「決定論的トリガ」仮説は撤回 — 確率的 onset（multi-attractor）＋乖離後 100% 永続が正しいモデル**。

**dump diff（bracket2_diff.py）— 決定的**: **全 7 frame が同一 signature で DIFF**: bytes=354-372・first=**0x3099F8（全 frame 同一）**・pages4k=6（0x309000-0x30AFFF/0x316000-0x316FFF/0x35D000-0x35DFFF/0x35F000-0x360FFF・13300 のみ +0x364000-0x364FFF）— **IR1 signature と完全一致**（first 0x3099F8・~354-372B・6 ページ）。

**判定**:
1. **乖離 signature は安定／ラッチ**: 354-372B 変動＝カウンタ逓増・first offset/ページ一定（500+ frame 跨ぎ）→ 乖離は早期に安定 state へラッチ（IR1「ラッチ安定要素」と整合）。
2. **save-mode 独立確定**: bracket2（DELTA=0）signature＝IR1（DELTA=ON）signature → **乖離は delta marking artifact でない**（KI-42 再反証）→ ゲームロジック／rollback 層の real state divergence。
3. **ミラー入替機構候補が強化**: signature＝IR1 ミラー入替（ペア構造体 0x309A1C↔0x30A5B4 等）＋seat-pair flip（n10_1/n10_3 完全入替）＋入力レコードバッファスロット入替（0x35FC9C 群）整合 → **再計算時の入力適用／ポート mapping race 候補**（seat が逆順の player data を保持）→ 次レビュー対象（ggpo_session.cpp 再計算／入力パス）。
4. **bracket protocol 閉鎖**: 2 run 使用（IR1b＋bracket2）・両方とも onset が dump window 外（IR1b 収束／bracket2 onset 10149 は初回 dump 12600 より前）→ **onset 直前の snap vs grow = unknown 記録**・bracket run 追加なし（プロトコル準拠）。field-level data は IR1 詳細解析（12600+・ラッチ state）が最良。

**Known**: signature（0x3099F8・~360B・6 BSS ページ・ミラー入替構造）・100% 永続・save-mode 独立・onset 可変（session 3989/4644/7109）・ラッチ安定。**Unknown**: onset 直前 field-level dynamics（snap vs grow）・exact trigger（どの再計算／入力 race）・早期終了（abs 13835）の原因。

**次（autonomous・run 不要）**: ggpo_session.cpp 再計算／入力適用パス レビュー（候補 (a) 機構同定）— c114_gate_flipir 結合ジョブ完了待ち（~19:15-19:45 JST）と並行。

### 再計算／入力パス レビュー（2026-12-16 ~18:10・ggpo_session.cpp・確認済事実と推測を分離）

**確認済コード事実**:
1. **forward（advanceOneFrame:584-669）と再計算（onAdvanceFrame:1181-1229）の入力 mapping は完全対称**: 2P path は `fi.buttons=inputs[0]`(P1/port0)・`fi.buttons2=inputs[1]`(P2/port1)・useButtons2=true を両側使用（629-631／1209-1211）— per-port model は item 1（2026-12-14）の意図的修正（626-628: "The historical local-seat-only single mask made the two seats' simulations diverge whenever their inputs differed"）。
2. **失敗パスは state-neutral**: add_local_input 失敗（597-601）・synchronize_input 失敗（613-617／1197-1201）・step 失敗（1222-1226）すべて step 前に return false ✓。
3. **unfilled slot default 0xFFFF（released）**: 両パス inputs[i]=0xFFFF 初期化（605-609／1190-1194）— "Released default for slots synchronize_input does not fill"。**再計算 frame で slot が unfilled なら 0xFFFF 使用 → 元 frame が非 released だった slot は再計算≠元 → 永続乖離の候補機構（推測 (i)）**。
4. **forward synchronize_input は internally rollback を誘発し得る**（592-593: "this may trigger a rollback internally, re-simulating via onAdvanceFrame"）— 標準 GGPO 挙動。再計算時 onAdvanceFrame は自前の synchronize_input（1196）＋ggpo_advance_frame（1227）。
5. add_local_input は forward のみ（594）— 再計算は local input 再提出なし（正: 過去 frame は済/確認済み）。fi.frameNumber=_framesSimulated++ は host 診断のみ（step() は buttons/buttons2 のみ）。

**推測（機構候補・未確定）**:
- **(i) 再計算 unfilled slot → 0xFFFF**: GGPO が再計算中 peer slot を unfilled のまま残すなら（network gap）、released で再計算 → 保存 state 誤 → compound → 永続。妥当性: 中（0xFFFF default の存在は unfilled 発生を示唆・再計算時の fill 挙動は未検証）。
- **(ii) 入力 prediction/confirmation timing race**: peer 確認前の prediction で seat 間 state が一時的に相違 → 臨界 frame で補正失敗 → ラッチ。妥当性: 中〜高（onset 可変＋100% 永続＋ミラー入替ラッチと整合）。**検証データ源: IR1 SeatLog（[ggpo:seat] sent/in0/in1/stepped/p2）の onset（session 3989）近傍 cross-seat 比較 — run 不要**。
- **(iii) player/slot 割当反転**: ミラー入替（seat1 P1 data@0x309A1C・seat2 反転）＝slot 割当反転。起点不明（charselect timing 不一致・onset は戦闘中段／入力 mapping 対称）。妥当性: 低〜中。

**結論**: 入力 mapping／失敗パスに欠陥なし（対称＋state-neutral）。**機構候補は GGPO 層に集中: (ii) 入力 timing race と (i) 再計算 unfilled slot** — guest save/restore ではない（remainder 完全・KI-42 反証・signature save-mode 独立と整合）。**次（run 不要）**: IR1 SeatLog onset 比較＋peer sync stats（logPeerStats・INPUT_LOG=1 log 済）解析。

**SeatLog cross-seat 比較（ir1_seatlog_cmp.py・run 不要検証・**inconclusive**）**:
- IR1 SeatLog（[ggpo:seat]・forward frames のみ・re-sim は log 外）: seat1 7676 frames [0,7935]／seat2 7676 [0,7921] — **run は戦闘終了（abs 13180・scene enum1）で終端し SeatLog は終端まで全 7676 forward frame を書込済（~820F 不足＝戦闘が target の 820F 前に終了・flush 喪失ではない — prior「tail truncation／exit flush 未書込」仮説は撤回・並行作業2b 詳細参照）**＋ **frame=_framesSimulated は re-sim 消費含む → seat 間整合 risk**（gaps: seat1 260／seat2 246）＋ frame_delay=2 で own-slot sanity 87%（sent==in0 6484/7434・sent==in1 6478/7434 — delay-2 では期待挙動・異常ではない）。
- **入力セット（in0,in1）mismatch: 6244/7434（84%）** — pre-onset 2392／post-onset 3852（98.7%）／onset window [3889,4089] 157。sample（3985-3995・onset 直近）: seat1 全 0x7fff（sent/in0/in1 同一）・seat2 全 0xffff（in0/in1 同一）— **peer slot＝own 値の見え**（seat1 in1=0x7fff=own sent・seat2 in0=0xffff=own sent・peer 入力未到達の可能性）だが **整合 risk により確定不能**（mash prediction 過渡＋整合 artifact の叠加説明も可）。
- **判定: inconclusive** — candidate (ii)（入力 timing race）は確認も反証もされず。**clean test には logical-frame 整列の入力ログ計装が必要（コード変更＝実装行為・ユーザー承認要）** → 最終報告「IR1 次期診断」推奨に記載。

### 並行作業結果（2026-12-16 18:15-18:35 JST・ユーザー指示 4 件・c114_gate_flipir 待ち・新規 run なし）

**作業1 — peer sync stats／INPUT_LOG 解析: (i)/(ii) とも既存ログで確定不可**:
- **(i) 再計算 unfilled slot→0xFFFF**: 既存ログに再計算 frame の入力レベル記録なし（SeatLog=forward のみ／peer-stats=ネットワーク frame sync／checksum=state のみ）→ 直接検証不能。indirect: rollback 正常 depth（bracket2 load n=61・bisect depth 1-7・storm なし）→ 大規模 (i) への弱的反証（決定的ではない）。
- **(ii) 入力 prediction/confirmation race**: SeatLog cross-seat は unreliable（整合 risk 確認: 再計算消費 seat1 260／seat2 246 → 同 frame 番号＝別.logical 時点・84% mismatch は整合で膨張）。peer-stats onset 近傍（bisect 13147／bracket2 10149／IR1 9494）**3 run とも stable**: peer_frame は driverFrame を小幅一定 offset（-8/-1/+5）で追従・ping 14-185ms・send_q 1-2・recv_q 0・lag spike/queue 蓄積なし → (ii) の network level 支持証拠なし（peer-stats は frame-sync proxy で入力単位 confirmation を直接測らない → 反証も確定もでない）。
- **結論: (i)/(ii) とも既存ログで確定・反証不能 → 機構同定には新計装が必要（作業3）**。onset 近傍の clean network sync＋save-mode 独立乖離 → 乖離は network 由来（frame-sync level）でなく GGPO 内部層（再計算/save-restore）または guest ロジックを示唆。

**作業2a — bracket2 早期終了（abs 13835）＝戦闘終了【 prior「早期終了・乖離関連か・未追及」を確定・解決】**:
- scene-trace: bracket2 `enum2→enum1 @13834`（run は 13835 終端）／IR1 `enum2→enum1 @13180`／bisect enum1 なし（target 14000 到達・checksum 8496 全量）。**runner は戦闘終了（scene enum2→enum1）で exit** — 2 run が enum1 直後終端・1 run は enum1 なしで target 到達（パターン決定的。online loop 終端条件の静的同定は延期: ループ本体が main.cpp 診断コード内に深い・ログ証拠で十分）。
- 乖離は戦闘進行を変容 → **戦闘終端は run 毎可変**（IR1 13180／bracket2 13834／bisect は 14000 内で終端せず）。「165F 短」＝戦闘が 13834 で終了しただけ・早期終了バグではない。
- bracket2 timing: step max 5.27s（異常単一 step — 終端処理または stall の可能性・exit 0 clean なので不追及）。

**作業2b — SeatLog「~820F 欠落」【 prior「tail truncation／exit flush 未書込」仮説を撤回・訂正】**:
- **flush 喪失ではない**: IR1 の run は戦闘終了（13180・scene enum1）で終端し、SeatLog は終端までの全 7676 forward frame を書込済（destructor flush 正常・ggpo_session.cpp:294）。「~820F 不足」＝戦闘が target の 820 frame 前に終了した（8496-7676）だけ。
- seatlog_cmp の 84% mismatch は SeatLog 整合 risk（作業1）により依然 unreliable — (ii) 確定不能は変わらない。

**作業3 — 計装設計案 `PS2X_GGPO_INPUT_TRACE`（logical-frame 整列入力ログ・設計のみ・実装はユーザー承認後）**:
- **目的**: (i)/(ii)/(iii) の直接弁別。既存 SeatLog の 2 制約（整合 risk・forward のみ）を解消。
- **env ゲート**: `PS2X_GGPO_INPUT_TRACE=1` 独立ゲート・**既定 OFF＝ゼロオーバーヘッド**（INPUT_LOG マスターに依存しない・分割 run 用）。
- **記録項目（最小・buffered 書込 KI-46 パターン: 内存蓄積＋256/批 periodic＋destructor flush）**: `[ggpo:itrace] kind=fwd|resim lframe=N seat=S slot=0|1 btn=0xXXXX st=confirmed|predicted|unfilled` — **lframe＝logical frame（両 seat 同一空間: driverFrame/abs または ggpo_current_frame・_framesSimulated は不可）＝整合キー**。st＝confirmed/predicted/unfilled（0xFFFF default）— **注: GGPO API（ggponet.h）が slot 別 confirmed/predicted 区別を持たないなら「slot filled か 0xFFFF default か」で近似（限界として記録）**。kind=resim＝onAdvanceFrame 計装（**(i) の直接観察点**）。
- **摂動／コスト**: forward 2 行/frame/seat＋resim 行（depth×frame）— buffered cerr → <1ms/frame 見積（KI-46 buffered 無視・unbuffered 1.3s/frame が slow 機構）→ wall +~5-10%。**専用短 run（N=60・target 14000・~8 分）で十分**。
- **(i)/(ii)/(iii) 弁別**: (i) kind=resim に st=unfilled（または btn=0xFFFF かつ期待 non-released）が onset と相関 → (i) 確定。(ii) kind=fwd を**同 lframe** cross-seat 比較（整合済）: st/btn 不一致が onset と相関 → (ii) 確定。(iii) host mapping 正常（両 seat P1=inputs[0]・confirmed）なのに guest rdram dump（既存 signature ミラー入替 0x3099F8 等）が slot 入替 → 入替は guest 側（ゲームロジック）で host mapping ではない → (iii) は帰結（独立原因でない）。
- **合格条件**: seat pair 1 run `INPUT_TRACE=1`＋N=60＋target 14000＋ObsChecksum（~8 分）→ (a) resim unfilled 有無／(b) 同 lframe cross-seat 不一致（confirmation 後）／(c) onset frame の入力 st — (a)Yes→(i)・(b)Yes→(ii)・両 No＋guest 入替→(iii)/guest ロジック。
- **実装範囲（承認後）**: ggpo_session.cpp advanceOneFrame＋onAdvanceFrame 計装（~30-50 行）＋env ゲート＋buffered flush（KI-46 sibling 再利用）＋header 注記。**既定変更なし**（OFF＝挙動ゼロ変更）。編集ツリー＝scratch/vendor_unified。
- **推奨（最終報告「IR1 次期診断」判断項目用）**: **実装を推奨**（理由: 既存ログは (i)/(ii) とも確定不可 — 直接弁別の唯一の経路。低成本（1 run ~8 分＋~50 行）。env 既定 OFF＝今夜の pkg／既定への影響ゼロ）。Ghidra symbol 化は代替だが headless 工数が cheap でなく (i)/(ii) を直接弁別しない → 計装優先。**実装はユーザー承認要（実装ゲート）**。

### c114_gate_flipir 結合ジョブ結果（2026-12-16 17:51-18:17 JST・7/7 clean・**三部門 ALL PASS**）

**run と完了確認**: wrapper `c114_flipir_submit`（17:51:50 投入・precheck-114 PASS・detached pid 14764）→ remote `c114_gate_flipir`（profile `c2a-gate-flipir114`・timeout 150分・host=.114 DESKTOP-4KSUC1J・結果は .104 perf と混ぜない）。worker log `scratch/detached/c114_gate_flipir.20261216T175150.stdout.log`: **SUMMARY clean=7/7 failures=[]**・run exit 0・per-run wall 201-224s・全 seat code=0。完了は exit code 単体でなく log 末尾＋成果物の timestamp/size で確認: seat log 28 ファイル（各 ~2.9MB・17:55-18:17）＋ capture 8 ファイルを .114 SMB から `scratch/c114_flipir_logs/` へ copy-back（36 ファイル・44MB）。解析: `docs/ai/tmp/c114_flipir_analysis.py`。全 run `loopend frames=22000 inBattle=1`（target 到達・終端も戦闘継続中 — 早期終了なし。.104 の「戦闘終了で exit」は戦闘終端依存で矛盾なし）。

**Part G — #2a 決定論ゲート（judge exe = perf/c2a-iopram-clear @8d2feaa・N=10 既定・c114_c2a_g1/g2）**: **PASS**
- entry gate: 全 log（g1/g2 × seat1/2）`[entry-gate] checksum MATCH frame=5505 hash=0x15adf9999b186a51`（基準同一）✓
- cross-run checksum rate: g1 vs g2（同 seat）= **1.0000**（16496/16496・diff 0・両 seat）✓
- drift 0: checksum frame range (0,16495) 完全一致 ✓
- **save-prof iopRam = 0 us**（両 run × 両 seat）— #2a 効果の直接証拠（c1b1 exe 同条件同項目 282-298 us/save）✓
- intra-run seat1 vs seat2 = 1.0000（.114 単一軌道収束・per-port model 設計動作と整合）
- RB 2-8 event/seat・maxdepth ≤6（ring 64 budget 余裕大・load 失敗なし）

**Part F — flip 再現性 .114 検証（c1b1 exe = candidate #1 baseint build・ec82f18・N=60・c114_flip_a1/a2/a3）**: **PASS — 単一軌道収束安定・双安定なし**
- intra-run seat1 vs seat2: 3/3 run **1.0000**（baseline c1b1v114_n60_a/b と整合）
- **cross-run 同 seat 全ペア（a1/a2・a1/a3・a2/a3 × 両 seat）: 1.0000・diff 0** → .114 は単一軌道（B）を安定生成・**.104 で観測された run-to-run 双安定割当は出現しない**
- RB 5-10 event/seat・maxdepth ≤7（baseline 4-7/run と同オーダー・a1_seat1=10 は僅超・storm なし・load 失敗なし）
- → .104 の run 毎割当反転は **host 依存**（.114 は clean）— M2（host timing 感応）の説明力がさらに強まる

**Part C — IR2 CaptureFrames 隔離（c1b1 exe・N=60・capture 4500,6000,16000,20000・c114_cap_b1/b2）**: **PASS — capture 非攪乱**
- b1 vs b2（同 seat）: 1.0000 両 seat
- **capture run vs flip run（non-capture）全 6 ペア（b1/b2 × a1/a2/a3 × 両 seat）: 1.0000・diff 0** → CaptureFrames は軌道を変更しない
- PNG: 全 4 frame（f4500/f6000/f16000/f20000）**b1/b2 バイト同一**（sha256 一致）
- → **CaptureFrames は乖離源から除外**: .104 の乖離は capture 有無で発生する・しない（bisect/bracket2 は no-capture で乖離・gate は with-capture で乖離）し、.114 では capture ≡ non-capture。IR1b の「dump I/O が軌道割当を shift」は .104 双安定抽選への摂動として再解釈（capture は state 乖離源でない）

**総合判定**:
1. **#2a adoption 証拠完結**（ゲート全 PASS＋効果直接証拠 iopRam 234-298→0 us/save＋構造的決定論的中立: dead buffer・mirror 常にゼロ・restore skip は no-op・P1a gsVram 前例）→ **既定化を推奨**（ユーザー判断）。
2. **候補#1（#1・N=60）HOLD 維持** — Part F で再現性懸念は解消（.114 単一軌道安定・双安定なし）だが perf A/B は依然無効（clean 3+3 未達・N=60 clean 0/3）→ **r3 提案**（.104・N=60 clean 3+3＋GPU transient retry 内蔵）をユーザー判断へ。#2a 単体（見積り -0.234 ms/F）では目標 0.35 ms/F に対し **~0.12 ms/F 不足残**。
3. **乖離機構診断（.104 限定現象）**: .114 は全 7 run 単一軌道収束（intra 1.0000）→ ミラー入替乖離（~360B・first 0x3099F8・6 BSS ページ）は .114 で再現せず・**診断は .104 継続**。INPUT_TRACE 計装（設計案済・並行作業3）が (i)/(ii) の直接弁別経路として残る唯一の手段 → **実装を推奨**（ユーザー承認要）。Ghidra は従来どおり優先度低（工数が cheap でなく直接弁別しない）。
4. **今夜の flip pkg 無影響**: ゲートは judge exe を使用・pkg（`hokuto_online_20261216_flip`・manifest 81c6e23a）は別 build・N=10 既定は不変。
5. 乖離そのもの（再戦/リプレイ/永続化の latent リスク・entry-gate が desync 再戦を安全 abort）は **#2a/#1 の採用では解消されない** — 別トラック（判断項目3）。

---

## 2026-12-16 18:31 ユーザー決定: 判断待ち3項目すべて承認（推奨どおり）→ 実装フェーズ

**ユーザー決定（18:31）**: 3項目すべて推奨どおり承認—(1) #2a 既定化 (2) r3 実施 (3) INPUT_TRACE 計装実装。
**追加指示（19:12）**: リリース pkg にランチャーを含める（ダブルクリック .exe・追加ランタイム依存なし）。ランチャーからオンライン対戦を選択（host/join・接続先・ポート・入力遅延等）・settings.ini 保存・キャラ選択スタートのオンライン対戦をローカル2seat/.114 で検証。判断待ちにしない。

### 完了作業（実装フェーズ・18:31-19:40 JST）

1. **#2a 既定化**: vendor main ff-merge（`8d2feaa` = #2a iopRam clear）＋ decisions エントリ `docs/ai/decisions/2026-12-16-c2a-iopram-clear-default-on.md` ＋ package_online.ps1 README/zip C2a 注記（本体 repo `b941d5d` push）。
2. **INPUT_TRACE 計装**: vendor `23884a6`（93行・既定 OFF・`PS2X_GGPO_INPUT_TRACE=1`・fwd/resim × lframe × seat × slot × btn × st=filled/unfilled 近似・KI-46 sibling buffered（256/批 valve＋destructor＋main.cpp online-loop end flush）＋stub）。
3. **ソース同期**: vendor/unified 10 ファイル（4差分＋**gap 6ファイル修復**: charselect_sync.cpp/h・state_dump.cpp/h・block_diag.h・ps2_rdram_write_trace.h—d83a1a7/3001122 以降未同期 gap の解消）→ divergence check 0（`b941d5d`）。
4. **ビルド**: `c2a_itr_release_build` 投入（18:44 JST・wrapper vs_main_release_ltcg.ps1・vendor clean gate PASS HEAD 23884a6）—通知駆動待ち（保険 wakeup 20:13 JST）。unity_0_cxx.cxx 進行確認済（19:3x JST）。
5. **ビルド前保全**: canonical exe → `scratch/build_archive/ps2EntryRunner_baseint_ec82f18_6a4cb92b.exe`（SHA256 8582644B…110A9F 検証済）＋ baseint_release_build.json。
6. **harness 6点**（docs/ai/tmp/・構文検査 OK）: `itrace_104.ps1`（.104・N=60・INPUT_TRACE=1・GPU retry×1）／`itrace_analysis.py`（(i)/(ii)/(iii) 弁別）／`r3_ab_104.ps1`（tags c1b1_abr3_*・retry 内蔵・clean 判定・code≠0 非成功）／`c2a_pkg_gate114.ps1`（**.114 deploy 済**・exe 新 dir staged 前提・fault-tolerant・SUMMARY exit）／`c2a_pkg_add_profile_114.ps1`（**.114 実行済**・profile `c2a-pkg-gate114` 追加検証済）／`c2a_pkg_gate_analysis.py`（ALL PASS 判定・post-run .104）。
7. **.114 事前確認 PASS**: cpu 1%・録画なし・free 26.9GB・次回録画315分後（`check_remote_host_state.ps1`）。judge dir 確認: DLL 29＋exe＋manifest（lib/pdb/map は開発物・staging 対象外）。
8. **ランチャー（追加指示）**: `tools/launcher/Launcher.cs`（GUI: offline/online・seat host/join・direct/NAT auto・peer/port・frame delay・charselect sync・local input・settings.ini 保存（managed keys のみ・[data] 保全・BOM-less・空値で中立化）／CLI: --print-env/--launch/--no-wait/--no-save/--log-prefix＋harness 専用 flag（--input-script/--nav/--state-load-*・--online-target-frames/--connect-timeout-ms）は CLI のみ・GUI は注入しない）＋ `tools/launcher/build_launcher.ps1`（.NET Framework csc・C# 5・System.Core/Drawing/WinForms 参照・絶対パス解決）＋ `package_online.ps1` 組立統合（fresh build＋copy・README ランチャー第一手順＋CLI flag 注記・launcher 失敗 exit 5）→ **`ebd3c15` push**。
9. **転送スクリプト準備**: `docs/ai/tmp/c2a_stage114_transfer.ps1`—.114 新 dir `scratch\build\PS2Recomp_unified_release_ltcg_114_c2apkg\ps2xRuntime\Release`（DLL 29 を judge tree から＋新 exe＋新 manifest・SHA256 両側検証・judge tree 非変更・pcsx2gs.dll は launcher -GSDll 既定で .114 pcsx2gs tree から＝c114 準拠）。
10. **ビルド完了（19:25 JST）**: `c2a_itr_release_build` exit 0（18:44-19:25・41m8s・完了通知受領）— exe 60,091,392 B @ 19:24:51・sha256 `a22b727a…be0e49a`・manifest_id `aef660a63834418f`・vendor head `23884a6`（INPUT_TRACE 計装）確認・flagcheck PASS（/GL・/LTCG full・AVX2・fp:fast・structured evidence）・run-exe-gate RELEASE_OK・sidecar＋repo_copy `build-manifests/c2a_itr_release_build.json`。
11. **.114 staging 完了（19:27 JST）**: 転送スクリプト実行→新 dir へ DLL 29＋新 exe＋新 manifest・**SHA256 両側一致**（exe `A22B727A…`・manifest `5DBD9F06…`・dll mismatch 0）・judge tree 非変更。（スクリプト bug 1件修正: Hashtable に TryGetValue なし→index 参照・docs/ai/tmp は gitignore のため非 commit。）
12. **並行 run 投入（19:27 JST・通知駆動）**: (a) `itrace_104_run`（.104・background_build pid 15308）— INPUT_TRACE 弁別 run（N=60・target 14000・ObsChecksum・GPU transient retry×1）。(b) `c2a_pkg_gate114`（.114・run-only・isolation・detached stdout `scratch/detached/c2a_pkg_gate114.20261216T192733.*.log`・precheck-114 PASS・queued→accepted）— #2a ゲート再検証（g1/g2・N=10 既定・22000F・entry hash 基準照合）。前提: mash スクリプト .114→.104 コピー済（vs2p_mash_p1/p2.txt・6261/6245 B）＋asset .104 存在確認（46,911,950 B）。保険 wakeup 1本（20:28 JST・wku_27e6530a0001HnqykwEF3oNQ4g）＋ ntfy Priority 3 通知済。

### INPUT_TRACE 弁別結果（2026-12-16 19:30 JST・itrace_104_a1・完了）

**Run**: .104・N=60・target 14000・INPUT_TRACE=1・ObsChecksum・CHARSELECT_SYNC・SCENE_TRACE（`docs/ai/tmp/itrace_104.ps1`・4m11s）。フロー: 初回 entry-gate **MATCH frame=5505 hash=0x15adf9999b186a51**（基準一致）→ 戦闘 → 試合終了 → charselect 復帰 → **2 度目 entry-gate frame=11522 checksum MISMATCH → abort**（両 seat code=2・wall 252s・transient=False・GPU retry 非発火）。乖離顕在化点は再エントリゲート（既知 .104 乖離現象クラスと整合）。

**トレース範囲**: seat1/2 各 fwd=10,164 行＋resim=76 行・state-checksum は lframe 1-5082（session 空間 ≈ 絶対 5505-10586・session 終了で計装も終端）。Onset: **lframe=1454**（≈絶対 6958）で初回 MISMATCH・diffs 3628/3628（onset 以降 100% 永続）。

**弁別判定（`docs/ai/tmp/itrace_analysis.py`・NEAR=±100）**:
- **(i) SUPPORTED** — resim が onset 近傍で unfilled slot を消費: seat1 resim unfilled=60/76（near onset 6）＋resim-vs-fwd btn mismatch=38（near onset 4）／seat2 resim unfilled=2/76（near onset 2）＋mismatch=38（near onset 3）。sample: lframe 1383-1385 slot=1 fwd=0x7fff(filled) vs resim=0xffff(unfilled)（seat1）・lframe 1368-1369 slot=0 fwd=0xffff vs resim=0x7fff（seat2）— 同一 (lframe,slot) で fwd/resim 不一致。
- **(ii) 収束信号なし** — cross-seat fwd same-(lframe,slot) mismatch: pre=69/2706（2.5%）・onset window=209/402（52.0%）・post=7056/7056（100%・onset 後 seat 完全乖離は期待挙動）。window rate が overall（72.2%）より高くない → 収束なし。
- **(iii)** — (i) に信号ありのため residual 判定不要。
- **結論**: 乖離機構候補 **(i) rollback re-sim が unfilled 入力 slot（0xFFFF）を消費し fwd と異なる mask になる経路を支持**。caveat: near-onset mismatch 行は少量（7 行）・seat1/seat2 の resim unfilled 比率非対称（60/76 vs 2/76）・overall resim-vs-fwd mismatch 38/76（50%）は host 側信号として強い。st=filled/unfilled は近似（0xFFFF は genuine released と兼用・同一 lframe fwd 行で cross-check 済み）。確認 run（再発散時）は任意。
- **成果物**: `scratch/itrace_104_a1_seat{1,2}_{out,err}.log`（err 各 ~1.65MB・out 各 18.7KB・19:30:44）。

### relay job-runner 障害と修正（2026-12-16 19:27-19:36 JST・gate ジョブ投入時）

**事象**: `c2a_pkg_gate114` の relay ジョブが 3 回連続（19:27/19:32/19:34）即失敗（state=failed detail=runner-error・run.log に launch 行のみ）。診断用 side channel（catch で JobDir\error.log へ例外追記・job-runner.ps1 バックアップ `job-runner.ps1.bak-20261216-pre-errlog` 後 patch）で例外特定: **`IOException: 別のプロセスで使用されているため build.log にアクセスできません`**（Log 行42 ← run starting 行343）。
**原因**: job 開始直後の job-runner 書き込みバースト（job accepted → run-only accepted → run starting）と **.104 側モニタ（background_build_remote）の初回 build.log delta 読み（SMB）** の衝突。3/3 決定論的（モニタ初回 poll が毎回ジョブ開始とアライン）。c114（17:51）はたまたま回避。
**修正**: .114 `C:\Build\relay\job-runner.ps1` の `Log`/`LogTo` に transient sharing-violation retry（10 attempt × 300ms・最終 attempt は従来どおり throw）＋ catch の error.log side channel 追加。ローカル作業コピー `docs/ai/tmp/job_runner_114_current.ps1`（gitignore）・書き戻し SHA256 検証済。job-runner.ps1 の Kilo_Commons 正典コピーは不在（.114 ローカルのみ）→ 修正は .114 実体＋ローカル tmp 作業コピーのみ。
**検証**: 再投入（submit4・19:36:15）で「run starting」通過・state=running・gate harness 実行確認（c114_pkg_g1 開始）。

### #2a ゲート再検証結果（2026-12-16 19:43 JST・c2a_pkg_gate114・**ALL PASS**）

**Job**: .114・run-only・新 exe（`aef660a63834418f`・vendor `23884a6`）staged dir `..._114_c2apkg`・g1/g2（N=10 既定・22000F・ObsChecksum・SAVE_PROFILE・CHARSELECT_SYNC・SCENE_TRACE）— g1 DONE code=0・219s（19:36:15-19:39:55）／g2 DONE code=0・210s（19:39:55-19:43:25）／**SUMMARY clean=2/2 failures=[]**／milestone state=done runExit=0（submit4・retry 版 job-runner 経由）。
**解析**（`docs/ai/tmp/c2a_pkg_gate_analysis.py`・**exit 0**・seat ログ 8 ファイル `scratch/c114_pkg_gate_logs/` へコピーバック済）:
- entry-gate: 全 4 ログ **MATCH @5505 hash=15adf9999b186a51**（基準一致）
- checksum: ck=16496・range (0,16495) 全ログ一致
- **cross-run same-seat（g1 vs g2）: rate=1.0000・diff 0・drift 0**（両 seat）
- **intra-run seat1 vs seat2: rate=1.0000**（両 run・.114 単一軌道収束）
- **save-prof iopRam = 0 us/save**（全ログ・#2a 効果実証・旧 234-298 us）
- rollback: rolls 1/7/10/20（低・良好軌道）
**結論**: 新 exe の #2a 決定論ゲート **PASS** — pkg 更新前提充足（ユーザー決定 2026-12-16 項目1: ゲート再確認→pkg 更新）。flip pkg（`hokuto_online_20261216_flip`）非破壊維持・新 pkg = `hokuto_online_20261216_flip_c2a`（組立中・19:4x 投入）。

### ランチャー検証＋pkg 確定（2026-12-16 19:47-19:53 JST）

**初回（lv_104_run・FAILED 見かけ→診断）**: 両 seat exit=0・62s・entry-gate MATCH @5505 だが seat1 チェック3項目 fail。診断: (a) `[gs-backend] mode=gpu` は **stdout 側**（OUT log 71行）なのにチェックは stderr のみ参照—検証スクリプト側の問題；(b) **Launcher CLI リダイレクト bug**: StreamWriter（AutoFlush=false）が末尾バッファをフラッシュせず終了しログ切り捨て（全サイズ 1024 の倍数: 2048/5120/18432B・seat1 err は "session started" で切断→battle entry/loop end 消失）；(c) `add_local_input failed rc=4` は gate ログにも大量存在の既存 benign 挙動。entry hash=0x7f38bb94d0e6ff61 ≠ 基準 0x15adf9999b186a51 は **.104 run 毎当選 phenomenon と整合**（両 seat MATCH＝session 整合 ✓・.114 単一軌道＝基準・既知）。
**修正**: `tools/launcher/Launcher.cs` リダイレクト StreamWriter **AutoFlush=true**（行単位フラッシュ・観察事実をコメント明記）→ build5（exit 0）→ pkg 上書き（22,528 B @19:49:41）。検証スクリプトはチェックを**両ストリーム検索**（out+err・seat2 の battle entry/loop end 追加）に改修。
**再実行（lv_104_run2・ALL PASS・exit 0・58s）**: 両 seat **entry-gate MATCH @5505**・**battle entry frame=5505 session established**・**loop end frames=9000 inBattle=1**・[gs-backend] mode=gpu (explicit)・launcher exit=0×2・settings.ini seat1 保存（session.mode=online/seat=1/port=25500/peer=127.0.0.1:25501/frame_delay=2/nat.mode=off/charselect.sync=1・[data] hk_b/require_hk_b 保全・BOM-less・run 前 ini=pkg デフォルト確認）。証拠: `scratch/lv_104_logs/`（4 ファイル・seat1 err 完全 5,340B）。** limitation**: GUI クリック経路は headless 検証不可（CLI が同一 BuildEnv/Ini.Write コードを通る）。
**pkg 確定**: lv ログ pkg から退避（kilo-safe-remove→ゴミ箱）・ini デフォルト復元・**zip 再作成**（`docs/ai/tmp/rezip_flip_c2a.ps1`）→ `hokuto_online_20261216_flip_c2a.zip` 1071.3 MB **SHA256=9660BD4DB674B9F225EC3CAC4778C6EDF40467FCF4FE3670969D667D2D4A033B**（修正前ランチャー込の D8FDBA37…C44F を supersede）。ランチャー検証＝ユーザー決定 2026-12-16 19:12 追加指示 **完了**。

### 残工程（通知駆動・19:55 JST 更新）

gate ✓・itrace ✓（機構 (i) SUPPORTED）・pkg 組立 ✓・ランチャー検証 ✓（ALL PASS・上）→ **r3 投入**（`docs/ai/tmp/r3_ab_104.ps1`・N=10 vs N=60・同一 exe（23884a6 系）・clean 3+3・GPU transient retry×1・.104）→ r3 結果解析（#1 perf 判定資料）→ 記録/整合チェック/commit/push/**最終報告**（今夜使う pkg＝`hokuto_online_20261216_flip_c2a` zip SHA256 9660BD4D… を明示・判断待ち推奨: #1 既定化は r3 結果後のユーザー再判断・乖離機構 (i) は別トラック未解決維持）。

**既知不整合（報告のみ・承認要）**: current-task.tsv 行17（g3-determinism）stale／AGENTS.md blocker 文言が古い。

### 候補#1 カウンタ実測判定（2026-12-16 20:56 ユーザー決定: 判定方法＝カウンタ実測・wall A/B 実施なし）

**ユーザー決定（20:56）**: 候補#1（full base 間隔延長 N=10→60）の判定方法を **full base 保存回数 × 1回あたりコストのカウンタ実測** に変更。理由: r3 失敗 arm（n60_1/n10_2/n60_2）が **frame ~15904 付近の peer-wait 嵐（rc=4 連発）→ 900s timeout kill・code=2**（desync abort ではない）で、同一条件でもペーシング崩壊 run が混ざるため長 run wall A/B では性能判定が不安定。**長 run wall A/B の追加実施はしない**。r3 残り arm（n10_3/n60_3）は実行中の変更なし（完走分を記録として使用）。**既定化はユーザー再判断**（自己判断しない）。

**peer-wait 崩壊は候補#1 と無関係（ユーザー決定＋実測検証）**: storm は N=10 でも発生 — rc=4 count（seat1 err）: **n10_2=1157** vs n60_1=1039／n60_2=1070（両 N arm で同オーダー）。根本修正（乖離機構 (i)＝rollback resim が unfilled slot を消費・SUPPORTED 済）は**別トラック未解決維持・本指示では着手しない**。

**データソース（すべて .104・性能判定は .104 のみ）**:
- N=10 現行 exe（manifest `aef660a63834418f`・vendor `23884a6` = C1+#1 code+#2a・INPUT_TRACE off）: r3 clean arm `c1b1_abr3_n10_1`（SAVE_PROFILE=1・22000F・両 seat code=0・[ggpo:cfg] base_interval=10 ring_slots=64）。
- N=10/N=60 旧 exe（manifest `6a4cb92b9ad8723b`・vendor `ec82f18` = #1 code・pre-#2a）: gate `c1b1_gate_n10`/`c1b1_gate_n60`（clean code=0・22000F・SAVE_PROFILE=1・[ggpo:cfg] 10/64・60/128 検証）。
- **計装出典**: `ggpo_session.cpp` `printTimingSummary()`（`[ggpo:timing]`・clean exit 時のみ flush・ggpo_session.cpp:1304-1325）＋ `ps2FrameProf::dumpSaveProfile()`（`[save-prof]`・PS2X_SAVE_PROFILE=1 ゲート・ggpo_session.cpp:1323-1324）。
- load 裏付け: `ir1_104_a1`/`ir1b_104_b1`（N=60・clean・14000F・load avg 22,758/23,556us — gate n60 の 22,009us と同オーダー）。
- **カウントの exe 非依存 cross-check**: gate n10（旧）saveFull 1677/1669・saveDelta 15105/15110 vs r3 n10_1（新）1687/1671・15158/15176 — run-to-run 振幅内（INPUT_TRACE 既定 OFF＝save パスに計装なし・#2a は per-save コストのみでカウント不変）。よって gate n60 のカウント（275/16530）は現行 exe にも適用可能。
- 解析: `docs/ai/tmp/c1_counter_eval.py`（read-only・gitignored・throwaway・実行 <1分）。正規化＝session **16,496 frames**（22000 abs − 5505 entry・checksum unique frame 数と整合）。

**実測カウンタ（seat1/seat2・[save-prof] + [ggpo:timing]）**:

| run | exe | N/ring | saveFull n×avg_us | saveDelta n×avg_us | save 合計 us | us/F | load n×avg_us | us/F | checksum avg |
|---|---|---|---|---|---|---|---|---|---|
| r3_n10_s1 | 新(#2a) | 10/64 | 1687×3997 | 15158×879 | 20,066,821 | 1216.5 | 94×6656 | 37.9 | 2413 |
| r3_n10_s2 | 新(#2a) | 10/64 | 1671×4001 | 15176×873 | 19,934,319 | 1208.4 | 87×6114 | 32.2 | 2415 |
| gate_n10_s1 | 旧(pre#2a) | 10/64 | 1677×4012 | 15105×1028 | 22,256,064 | 1349.2 | 64×6966 | 27.0 | 2342 |
| gate_n10_s2 | 旧(pre#2a) | 10/64 | 1669×4046 | 15110×1035 | 22,391,624 | 1357.4 | 75×6662 | 30.3 | 2331 |
| gate_n60_s1 | 旧(pre#2a) | 60/128 | **275**×4432 | 16530×1031 | 18,261,230 | 1107.0 | 81×22009 | 108.1 | 2306 |
| gate_n60_s2 | 旧(pre#2a) | 60/128 | **275**×4411 | 16523×1022 | 18,099,531 | 1097.2 | 82×21791 | 108.3 | 2314 |

- **#2a 現行 exe 反映確認**: remainder sections **iopRam=0**（r3 n10_1・旧 gate は 230-233us）。checksum avg 2306-2415us＝**N 非依存**（A/B で相殺・判定外）。
- **full base 保存回数（実測カウント・理論値ではない）: N=10 ≈ 1669-1687 → N=60 = 275**（seat 両方 275・理論値 1651→275 と整合）。

**計算（カウント × 1回あたりコスト → ms/frame・session 16,496F 正規化）**:
- **save 側削減**: [A] 同一 exe（gate・pre-#2a・自己一貫）: **0.242（s1）/ 0.260（s2）ms/F**（22,256,064→18,261,230 / 22,391,624→18,099,531 us）。[B] 現行スタック（N=60 カウント × r3 現行 per-save コスト 3997/879us）: **0.269（s1）/ 0.267（s2）ms/F**。
- **load 側増加**（gate 同一 exe・chain ≤9→≤59・per-load N 起因増 +15,043us）: 実測 RB 数 basis **0.081（s1）/ 0.078（s2）ms/F**・equal-RB-count basis **0.058/0.069 ms/F**（load n 64/75 vs 81/82 は RB 動力学＝run 依存）。
- **正味 = 0.161〜0.211 ms/frame**（A/B basis × seat1/2 の 4 組合せ全域）vs **目標不足分 0.12 ms/F**（ユーザー計算: 採用済み C1 ~0.95 + #2a ~0.23 = ~1.18・目標 ~1.3）→ **COVERS（margin +0.041〜+0.091・+34%〜+76%）**。
- **保守性注記**: load 側数値は pre-#2a basis（delta apply が iopRam restore ~230us を含む→現行 exe は empty skip）→ N=60 の load ペナルティは**過大計上可能性**が高く・正味は **#1 に対して保守的**（過小評価）。

**判定と推奨（既定化＝ユーザー再判断・自己判断しない）**:
- **候補#1 の既定化を推奨** — 根拠: (1) カウンタ実測正味効果 **0.16-0.21 ms/F が不足分 0.12 を margin 付きでカバー**（上記・出典明記済）(2) 決定論ゲート通過済（gate Round 1: 軌道集合 {A,B} 不変・load 失敗ゼロ・entry gate MATCH・RB depth budget 余裕・.114 flip 再現性 PASS 単一軌道安定）(3) **env 不在時 N=10 bit-identical** の安全網（[ggpo:cfg] 起動ログで効き検証可・flip ゲート基準の再現性が構造的に保証）。
- **前提・リスク（ユーザー判断時に併記）**: (a) **メモリ増 +~0.4GB/instance**（N=60 ring 128: full ~2 + delta ~126 ≒ ~1.0GB/instance・2 seat で +~0.8GB・N=10 ring 64 の ~0.6GB 比）— 配布先機のメモリ判断要 (b) **wall A/B 未確認**（clean 3+3 未達・N=60 clean は現行 exe で 0 — 判定は方法変更によりカウンタ実測を basis とする）(c) pacing 感応の seat 割当脆弱性は N=60 が**露出**する既存問題（軌道集合不変・N=10 でも run-to-run 双安定存在・desync リスクは別トラック）。
- 既定化の実装（`kGgpoBaseInterval` 既定変更または pkg/launcher 側 env 設定）は**ユーザーの明示的実装開始指示後に**着手（実装ゲート）。

**r3 状態（本記録時点 21:05 JST）**: n10_1 CLEAN（440s・記録済）／n60_1・n10_2・n60_2 FAILED（peer-wait 嵐→900s timeout kill・code=2・上記）／**n10_3 実行中（900s timeout 圏・err log 増加確認）→ n60_3 未開始**。残り arm は変更なし（指示遵守・完了分は記録として使用）。**n60_3 が clean 完走した場合は同一 exe（現行）N=60 の直接 save-prof カウントを本節へ追記**（hybrid の直接確認）。wall A/B 追加はしない（指示遵守）。

### r3 A/B 完了結果（2026-12-16 21:16 JST 通知受領・exit 1・**clean_total=1/6・N=60 clean 0/3**）

**全 arm 結果**（r3_ab_104.ps1・同一 exe 23884a6・SAVE_PROFILE=1・INPUT_LOG=1・TimeoutMs 900s・GPU transient retry×1・19:53-21:16・83分）:

| arm | N | wall | status | 終端分類 |
|---|---|---|---|---|
| n10_1 | 既定 | 440s | **CLEAN** | code 0/0・timing flush ✓（カウンタは候補#1 カウンタ実測判定節＝判定 basis） |
| n60_1 | 60 | 906s | FAILED | SEAT_NONZERO_EXIT seat1=2 seat2=2・peer-wait 嵐（rc=4 seat1=1039）→ 900s timeout kill |
| n10_2 | 既定 | 905s | FAILED | 同上・rc=4 seat1=1157 |
| n60_2 | 60 | 905s | FAILED | 同上・rc=4 seat1=1070 |
| n10_3 | 既定 | 905s | FAILED | 同上・rc=4 seat1=1114 |
| n60_3 | 60 | 924s | FAILED | 同上・rc=4 seat1=1069・err 末尾=rc=4 連発（frame 13290 付近） |

- **GPU transient signature 全 arm なし**（retry 非発火・"valid recorded failure, no retry"）→ r2 の GPU window/WGL transient は今回 Factors ではない。
- **peer-wait 嵐は N 非依存（#1 無関係・ユーザー決定 20:56 の記録＋全 arm 実測）**: rc=4 count（seat1）N=10 arm 1114/1157・N=60 arm 1039/1069/1070 — 同オーダー。code=2 = 900s timeout kill（desync abort でも GPU fatal でもない）。
- **N=60 clean 0/3 → 同一 exe N=60 直接カウンタ計測は不可能**（n60_3 FAILED・追記不可）。候補#1 の判定は **カウンタ実測 basis のまま**（前節・ユーザー決定 20:56 の方法変更どおり: 正味 0.161-0.211ms/F ≥ 不足 0.12 → COVERS）。長 run wall-clock time（実時間）A/B は判定 basis にしない（同一ユーザー決定・追加 run なし）。
- **完了確認**（終了コード単体ではない）: exit 1（harness 設計どおり failures present）＋ log 末尾 SUMMARY/RESULT（clean_total=1/6）＋ seat ログ成果物 timestamp/size（n10_3 @21:01:16・n60_3 @21:16:21・err 各 ~1.54-1.56MB）の三者一致。通知 21:16:41 検知・遅延配信 → **ack 不要**（通知で結果受領）。
- .104 runner は空き（r3 完了）→ 後続の .104 カウンタ run / ビルドの直列制約は解消（build は Strata/RAM 確認のうえ起動）。

### remainder delta化: 機構設計案（2026-12-16 21:35 JST・scope は計測待ち・実装は compile check 後）

**ユーザー決定（21:10）**: remainder delta化検証（item 1-6・背景: 現行 ~2.24GB/instance 実測・ring ~0.6GB の主因 = delta エントリ ~7.5MB の remainder 部分 ~6.75MB が毎 frame 丸ごとコピー・候補#1 既定化より先に検証）。**計装 probe 実装済**: `PS2X_REMAINDER_PROF=<N>`（先頭 N save を計測: セクション別 byte size + 前 save shadow 比較の変化 byte 数・env 既定 OFF = 割当/比較なし = 既定挙動 bit-identical・valve 256 save 毎 + FINAL dump・vendor 3 ファイル +631・**差分最小限確認済**・compile check `remprof_compile_1` 実行中・pid 7572）。**.114 計測準備済**（docs/ai/tmp・gitignored）: `remprof_meas114.ps1`（harness・m1/m2・target 14000・REMAINDER_PROF=3000・SAVE_PROFILE/INPUT_LOG なし・c2a_pkg_gate114 パターン）／`remprof_add_profile_114.ps1`（profile `remprof-meas114`・runOnly・30分）／`remprof_analysis.py`（block 別 MB/変化量 table + static/volatile 分類 + delta 化余地 + ring メモリ推算）／`check114_state.ps1`（.114 事前確認: 稼働ジョブ・ディスク/内存・エンコーダ・exe tree — 並行使用方針の「使用前確認」用）。

**構造確認済事実（コード読取・出典）**:
- delta エントリ = rdram dirty pages（~0.75MB・183p×4KB・save-prof dirtyPages_avg）+ **always-full remainder**（~6.75MB）: `saveStateDelta`（ps2_runtime.cpp:6409-6456）= dirty page 収集（bitmap consume）+ `saveStateRemainder`（:6067-6213・15 section・kRem* 計装）／`loadStateDelta`（:6458-6480）= page 適用 + `restoreStateExceptRdram`（full）。
- remainder コスト主因 = **iopSubsystem 680us/save**（現行 exe・r3 n10_1 [save-prof]・90%）= `IopStateSnapshot` capture（`IopEmulator::captureState` iop_emulator.cpp:929-981 + moduleManager・memory/kernel/cdvd/rpc/intrman/timrman/ioman/imports/modules/pending）。**large 連続ブロック**: memory.ram 2MB（IOP 実行毎変動予測）+ **memory.owned 2MB**（ownership bitmap・alloc/free 時のみ変化予測）+ **spu2.ram 2MB**（vector<uint16_t>・オーディオストリーム）+ **cdvd.metadataSectors**（pair<uint32_t,array<uint8_t,2048>>・boot 後 static 予測）+ sio2 fifoIn/Out・cards image + scratch 1KB／vu code+data 4KB×4（boot 後 static 予測）／scratchpad 16KB。structured section（gsRegs/eeTimers/tlb/ioRegisters/codeRegions/rngCpuHeap/transient/rpcSifAudio/vuInterpreter/scheduler/iop.kernel/cdvdNodes/modules/importsIoman/rpcIntrMisc）は合計小（~0.5MB 級・estimate）。
- ring = slot->state **GameState オブジェクト**（GGPO buffer/len は 8-byte handle のみ・ggpo_session.cpp:1115-1117）→ メモリ = slot 数 × エントリ size（N=10 ring64 / N=60 ring128・ggpoStateRingSlotsFor）。
- `restoreStateExceptRdram` は section 毎 size-check skip パターン済（iopRam #2a／gsVram P1a 前例・:6231-6239）→ load 側「非保存」表現は既存パターン上乗せ。
- capture は live→snapshot コピー（ram/owned/spu2 各 2MB 等）→ **save 時間削減には capture 側 skip が必須**（capture 後 discard は時間削減Effectなし・メモリのみ削減）。

**機構設計（プロトタイプ・env `PS2X_REMAINDER_DELTA=1` 既定 OFF・probe 形式）**:
1. **GameState delta 出力フィールド** `uint64_t remDeltaMask`（bit=block inherit: 本エントリ非保存・load は該当 restore skip）。0=全 copy（既定 bit-identical）。PS2_GAME_STATE_FIELDS 除外（save OUTPUT・rdramDeltaEncoded 前例・ggpo_hash_coverage_check 整合）。state_dump codec は変更しない（新フィールドは既定値・charselect 転送非影響）。
2. **save 側（capture filter）**: scope block は captureState がコピーを skip（ps2xIOP API: `captureState(out, skipMask)` 連鎖 — IopMemory/IopEmulator/IopSubsystem）+ slot 側 block を clear/swap（stale 内容解放 = メモリ削減）+ mask bit 設定。slot 再利用時の stale は masked のため読まれない（chain/guard/base 照合は実値と base slot 保存値のみ参照）。
3. **load 側**: `loadStateDelta`/`restoreStateExceptRdram` が mask bit の block の restore を skip（chain 帰納: base full → delta 順適用・inherit = 現値保持 = 前 frame 値 ✓・base へ chain 再起は onLoadGameState の既存経路）。
4. **scope 判定と resim 安全性（設計分析・不採用案の記録含む）**:
   - **採用予定: source-side dirty flag（owned 等・mutation site 少数の block）**: IopMemory 側で mutation（alloc/free）時に flag 設定 → save: clean=skip・dirty=copy+flag clear（消費）。**flag は snapshot 一部（restore 追従）→ re-sim は flag(t) を復元し save 判定が決定論的 ✓ resim-safe**。リスク = mutation site 見落し（KI-42 同類・rdram bitmap は battle-window marking 完全性未検証が既知）→ **gate（OFF vs ON cross-run 全点一致）で実証 + コード監査（m_owned 全 write site grep）を完了条件に含める**。
   - **不採用: 無条件 inherit**（scope=計測窓 changed_frames=0 block のみ・比較なし）— 窓後半変化で silent corruption（gate は窓内 catch・窓外は制御外）→ source flag 優先。
   - **不採用: global shadow 比較 skip**（前 save の値と比較）— re-sim(t) の shadow が forward S(t+1) となり oscillating block で誤 skip する経路（S(t)_resim==S(t+1)_fwd かつ S(t-1)≠）→ 採用しない。slot(t-1) 基準比較は resim-safe だが skip 後 slot が空で baseline 欠如（alternating copy 悪化）→ 不採用。
   - **guard（live vs base slot 保存値 memcmp・phase 2 検討）**: 2MB memcmp ≈ 0.05-0.15ms/block/save = 削減対象コピーとほぼ同コスト → **目的を達成しないため v1 では採用しない**（source flag で代替）。
5. **scope（計測待ち確定）**: 計測 run（REMAINDER_PROF=3000・.114・m1/m2）で changed_frames=0 かつ MB 大きい block を確定（予測: owned 2MB・metadataSectors・vu code/data 16KB・cards・scratch）→ 各 block の mutation site 監査 → scope 確定。volatile 予測 block（ram/spu2.ram・毎 frame 変化）は scope 外（copy 維持）。structured section は v1 scope 外（合計 MB 小・mutation 監査困難・always capture）。
6. **load 側効果**: mask skip は restore コストも削減（chain 適用每 remainder 復元が skip 対象分だけ縮む）→ 候補#1 の load 側増加（+0.058-0.081ms/F）を**相殺する方向**（N=60 chain が長いほど効く・併用時の正味改善に寄与見込み）。

**検証計画（ユーザー決定 21:10 item 3-6）**:
- **gate（.114・決定論）**: probe OFF vs ON cross-run 全点一致（rate 1.0・drift 0・entry hash 0x15adf9999b186a51 基準一致）—.104 は双安定で cross-run 無意味 → **.114（収束・単一軌道）必須**。判定 exe = .104 Release LTCG build → .114 staging（c2a_pkg_gate114 前例・judge tree 非変更）。
- **counter（.104・perf 判定 .104 のみ）**: N=10/N=60 × OFF/ON の [save-prof]/[ggpo:timing]（SAVE_PROFILE=1・clean run のみ flush）→ save 側削減・load 側増加/削減・正味 ms/frame を不足分 0.12ms/F（C1 ~0.95+#2a ~0.23=~1.18・目標 ~1.3）と比較。**長 run wall-clock time（実時間）A/B は判定 basis にしない**（ユーザー決定）。
- **メモリ実測（item 5）**: delta エントリ size（remainder 計測値 + dirty・probe 値 basis）・ring 合計（slots × entry・N=10/60 両方）・プロセス実測（harness 側 Get-Process polling・WorkingSet/Private・現行 ~2.24GB/instance との比較）。
- **候補#1 への影響（item 6）**: remainder delta化単独の正味 vs 0.12 不足・#1 併用時のメモリ増（N=60 ring128 × delta化後 entry）を報告。**既定化はユーザー再判断（自己判断しない）**。

**build/実験順序（直列待ちなし・.114 並行方針 2026-12-16）**: compile check（remprof_compile_1・通知駆動）→ pass: vendor commit（保全=23884a6・差分3ファイル）→ .114 事前確認（check114_state.ps1 稼働ジョブ・空き容量 + 自動 host gate・同一性=sync manifest vendor HEAD）→ **.114 judge build（unified-release-ltcg-judge-114・full /LTCG ~40分・dedicated buildDir・通知駆動）**→ 並行で計測 harness/profile deploy（SMB）→ .114 計測 run（remprof-meas114・m1/m2・~10分）→ 解析（remprof_analysis.py）→ **scope 確定 + プロトタイプ実装**（flag/監査含む・vendor commit round2）→ **.104 Release LTCG build（round2・probe+prototype・~40分・通知駆動）**→ .104 exe を .114 staging → **.114 gate（OFF vs ON）∥ .104 counter run（N=10/60 × OFF/ON）**→ メモリ実測 → 記録・整合チェック・commit/push・**最終報告**（完了数／総数・wall-clock time（実時間）表記・判断待ち推奨＋理由）。

### remainder delta化: 計測結果（2026-12-16 22:26 JST・計測 run 完走・scope 確定入力）

**build 完了（.114 judge・remprof_judge_build）**: exit 0・wall-clock time（実時間）39m36s・exe **60,109,312B @ 22:19:25 JST**（probe 分 +19,456B）→ .104 copy-back・manifest vendor HEAD **5e81cc4** dirty=false。

**計測 run 完走（remprof_meas_run・profile remprof-meas114・host=.114・非perf 検証）**: `SUMMARY clean=2/2 failures=[]`・m1 wall_s=127／m2 wall_s=151・run exit 0・22:21:26-22:26:04 JST。seat err ログ copy-back `scratch/remprof_114_logs/`（m1/m2 seat1/2・各 ~600KB）。

**breakdown 結果（`python docs/ai/tmp/remprof_analysis.py`・m1＝m2 完全一致＝再現性確認・entry-gate MATCH frame=5505 hash 基準一致）**:
- **remainder 合計 6.307 MB**（FINAL・probe window 3000 save 完走）。
- **volatile（毎 frame 変化・copy 維持・scope 外）= 4.000 MB**: iop.ram 2.000 MB（chg_avg 3,300・chg_max 256,723・changed_frames 2999/3000）＋ iop.spu2.ram 2.000 MB（chg_avg 2,087・chg_max 114,019・2975/3000）。→ 予測どおり毎 frame 変動・差分化不可。
- **static（changed_frames=0/3000・delta skip 可）= 2.071 MB**: **iop.owned 2.000 MB**（ownership bitmap・alloc/free 時のみ変化予測＝予測的中）＋ scratchpad/vu0Code/vu0Data/vu1Code/vu1Data（各 0.016 MB）＋ iop.cdvd.metadataSectors 0.016／iop.scratch 0.001＋ iop.sio2.card0/1.image・gsVram・iopRam（0）。
- **structured section（coarse signature・v1 scope 外）**: vuInterpreter 0.134 MB（chg 17/3000）／codeRegions 0.062（0/3000）／iop.cdvdNodes 0.017（0/3000）／scheduler 0.011（2991/3000・volatile だが小）／gsRegs・eeTimers・rngCpuHeap・ioRegisters・iop.rpcIntrMisc・rpcSifAudio 等 小計 ~0.5 MB 級。
- **delta entry 推定**: 現行 ~7.057 MB（remainder 6.307 + dirty ~0.75）→ **static skip 後 ~4.986 MB（~2.07 MB/entry 削減）**。
- **ring メモリ推定**: N10（64 slots）~0.44 GB → static-skipped ~0.31 GB（**~0.13 GB 削減**）／N60（128 slots）~0.88 GB → ~0.62 GB（**~0.26 GB 削減**）※bases＋overhead 非込みの推算のみ。

**scope 確定（item 5・計測 basis）**: **主対象 = iop.owned（2MB・static・changed_frames=0/3000）**。その他 static block（metadataSectors/vu code/data/cards/scratch）は小計 <0.1 MB（効果薄・mutation 監査コスト see）。volatile（iop.ram/iop.spu2.ram）は copy 維持（scope 外）。structured section は v1 scope 外（合計小・mutation 監査困難）。→ **source-side dirty flag（IopMemory m_owned 全 write site 監査必須・KI-42 同類の見落しチェック）で owned 2MB を skip** がスコープ本命。無条件 inherit は窓外変化で silent corruption リスク（design §4 不採用・維持）。

**候補#3（メモリ削減）への示唆**: ring は **~0.44-0.88 GB**（N=10/60・delta entry ~7MB basis）＝プロセス ~2.24GB の大半ではない（候補#3 の key open question「ring slot あたり実効メモリ コード32MB vs 実測~8MB」は delta entry basis で解消方向）。remainder delta化で ring ~0.13-0.26 GB 削減見込み。詳細 `docs/ai/reference/memory-reduction-investigation.md`。

**次手順（再開時・本中断明け）**: iop.owned の **mutation site 監査**（m_owned 全 write site grep）→ scope 確定 → プロトタイプ実装（`PS2X_REMAINDER_DELTA=1`・capture filter + remDeltaMask + source dirty flag・env 既定 OFF・vendor commit round2）→ .104 Release LTCG build round2 → .104 exe を .114 staging → **.114 gate（OFF vs ON cross-run 全点一致）∥ .104 counter run（N=10/60・perf 判定 .104 のみ）** → メモリ実測 → 記録・整合チェック・commit/push・最終報告。**既定化はユーザー再判断（自己判断しない）**。

## Verification

- **c114_gate_flipir 結合ジョブ完了確認（2026-12-16 18:17-18:19 JST）**: `remote_run_terminal slug=c114_gate_flipir profile=c2a-gate-flipir114 state=done buildExit=0 runExit=0 exit=0`（worker log 末尾）＋ `SUMMARY clean=7/7 failures=[]`（detached stdout・elapsed 25m25s・17:51:55-18:17:20）＋ 成果物確認: seat log 28（各 ~2.9MB・17:55-18:17）・capture PNG 8・copy-back `scratch/c114_flipir_logs/`（36 ファイル・44,415,790B）。
- **結果解析**: `python docs/ai/tmp/c114_flipir_analysis.py`（~18:25 JST・<1分）— 三部門 PASS: entry hash 基準一致 14/14 log（0x15adf9999b186a51 @5505）／全 cross-run・intra・capture 比較 rate=1.0000（diff 0/16496）／drift 0（frame range (0,16495) 一致）／save-prof iopRam 0us（judge g1/g2）vs 282-298us（c1b1 flip/cap）／PNG b1・b2 全 4 frame バイト同一（sha256）。
- **正典整合チェック**: `python tools/analysis/agents_pointer_check.py` → `checked=42・archive_bound_refs=0・result=OK`（2026-12-16 ~18:25 JST）。
- **ランチャーコンパイル（2026-12-16 19:2x-19:4x JST）**: `background_build start c2a_launcher_build3/4 -Command "pwsh -NoProfile -File tools/launcher/build_launcher.ps1"` → **exit:0**・`scratch/launcher/HokutoLauncher.exe`（22 KB・.NET Framework csc v4.0.30319・C# 5）。初回失敗2件を修正: (a) csc への相対スラッシュパス CS1504（ディレクトリ部脱落→絶対パス解決に修正）(b) Form サブクラス内 `Size`/`Point` の CS0118/CS0246（`Form.Size` プロパティバインド＋Drawing 未 using→`DSize`/`DPoint` エイリアスに修正）。修正後再コンパイル検証済。
- **ランチャーセルフテスト（build4 exe・19:4x JST）**: `--print-env` offline = GS 6行のみ／online seat1 = +GGPO_MODE=online・SCHED_DETERMINISTIC=1・SEAT=1・PORT=25500・FRAME_DELAY=2・CHARSELECT_SYNC=1・PEER=127.0.0.1:25501、seat2（--port 25501）→ PEER=127.0.0.1:25500（port ペアリング正）／usage（--print-env・--launch なし）= exit 2／`--launch --no-save`（ファイル欠落 dir）= "launcher error: missing required file" exit 2。env 変数名は `tools/run/online_seat_launch.ps1`＋`ps2_settings.cpp` の PS2X_* 一覧と全数突合（欠落・誤名なし）。exit code は `Start-Process -Wait -PassThru` 方式で検証（**GUI サブシステム exe は `&` 呼びで待たれない・$LASTEXITCODE 未設定**—ソースコメント＋pkg README に注記済）。
- **package_online.ps1 構文（19:3x JST）**: `[System.Management.Automation.Language.Parser]::ParseFile` → **syntax OK**（ランチャー統合編集後・5箇所編集: DESCRIPTION/組立ステップ exit 5/README Run 節/README CLI 注記/zip 注記）。
- **候補#1 カウンタ実測判定（2026-12-16 20:56 ユーザー決定・方法変更）**: `python docs/ai/tmp/c1_counter_eval.py`（read-only・~21:05 JST・<1分・gitignored throwaway）— 既存 .104 ログのみ使用（r3 n10_1 clean 現行 exe＋gate n10/n60 clean 旧 exe＋IR1/IR1b load 裏付け・**新規 run なし・wall A/B 追加なし**）: full base 保存回数 **1687→275（実測カウント）**・save 側削減 **0.242〜0.269 ms/F**・load 側増加 **0.058〜0.081 ms/F**・**正味 0.161〜0.211 ms/F ≥ 不足分 0.12 → COVERS（margin +0.041〜+0.091）**。保守性: load 側 pre-#2a basis（過大計上→正味は保守的）。**判定: 既定化を推奨**（前提: メモリ +~0.4GB/instance・wall A/B 未確認・pacing 脆弱性は既存露出）→ **既定化はユーザー再判断**。peer-wait 嵐は #1 無関係（N=10 でも発生: rc=4 seat1 n10_2=1157／n60_1=1039／n60_2=1070）。保全コミット: 作業前 HEAD `b5f2159`（push 済・tracked clean 確認済）。

## candidate #1 (N=60) trade-off 静的解析（2026-12-17 深夜監視モード項目3・コード証拠付き・run 待ち並行作業）

**3a. N=60 (base_interval=60) gameplay implications**:
- **入力遅延/prediction: 影響なし（根拠明記）**: frameDelay（local input delay）は別 knob（`ggpo_session.h:48-50`・default 2・`ggpo_set_frame_delay` 経由・design §12.4）。base_interval (N) は §14.1-E rolling-base **save interval**（N フレーム毎 full saveState・間は delta・`ggpo_session.cpp:95-113`・`PS2X_GGPO_BASE_INTERVAL` clamp [1,240] default 10）。GGPO prediction frames（`num_prediction_frames`・`sync.cpp:41`）は library 内部。N は frameDelay/prediction を設定しない → **N=60 で入力遅延/prediction は不変**。
- **rollback 深度上限: 安全（未到達・根拠明記）**: retention budget = slots-N+2 = 128-60+2 = **70**（N=60・`ggpo_session.cpp:116-121`・`ggpo_session.h:183-187`）。GGPO rollback window ~10-13 frames（`ggpo_session.h:184-185`）。depth ~10 << budget 70 → **load 失敗上限に到達しない**。
- **restore chain 最悪 spike: ~38-41ms（~2.3-2.5 frame @60fps）**: 最悪 chain = N-1 = **59 deltas/load**（`ggpo_session.cpp:102-103`「up to N-1 deltas per load」・`onLoadGameState` chain 復元 :1147-1169 base load + deltas B+1..T）。実測 load max（`[ggpo:timing] load`・seat1 err log）: n60_off=**38.1ms** / n60_on=**41.3ms** vs n10_off=**11.5ms**（~0.7 frame）→ N=60 最悪 spike は N=10 の **~3.3-3.6 倍**。load は低頻度（loadN=190/16496 frames ≈ 1/87 frames）→ **spike は偶発（deep rollback 時）・毎 frame ではない**。
- **trade-off まとめ**: N=60 は full-save cost を amortize（save 側削減・candidate #1 benefit: saveTot ~925us/F vs N=10 ~1205-1212us/F）するが、代償として (i) restore chain 延伸（最悪 ~38-41ms spike・N=10 比 3.3-3.6x）(ii) ring 拡大（メモリ +0.47GB・3b）。入力遅延/prediction/rollback 深度上限は不変。

**3b. メモリ +0.47GB（N=60 ring128 peakWS ~2.25GB vs N=10 ring64 ~1.78GB）内訳**:
- **ring_slots=128 は N=60 で必須（retention safety）**: formula `ggpoStateRingSlotsFor = (N<=30) ? 64 : 2N+8`（`ggpo_session.cpp:122-125`）→ N=60 = 2*60+8 = **128**。retention: rollback depth >= slots-N+2 で load 失敗（`ggpo_session.cpp:116-121`）。**ring 64 + N=60 → budget=64-60+2=6 < window 10-13 → load 失敗リスク**；ring 128 → budget=70 安全。
- **ring 最小維持で base_interval 延長: 不可**: ring は N から純導出（`_ringSlots = ggpoStateRingSlotsFor(_baseInterval)`・`ggpo_session.cpp:348`・`ggpo_session.h:200`・**独立 knob 無し**）。N>30 は 2N+8 必須（retention safety）。
- **+0.47GB 内訳**: 各 StateSlot は GameState 保持（rdram buffer 永続・full base=PS2_RAM_SIZE 32MB・delta=rdramDeltaEncoded・`ggpo_session.cpp:1030`・`ggpo_session.h:177-194`）。ring 64→128（slot 2 倍）→ WorkingSet +0.47GB。full base は ring の 1/N（残り大多為 delta）。slot あたり実効 resident は full/delta 比率＋touch ページ依存（**厳密値未計測**）。
- **remainder delta の resident メモリ影響: negligible（実測）**: ポーリング n60_on 2.28GB ≈ n60_off 2.25GB（ノイズ範囲）→ remainder delta（iop.owned ~2MB skip・delta entry 内）**resident WorkingSet を削減しない**（slot buffer 永続 32MB・delta entry skip は buffer を縮めない）。task file line 622 の ~0.26GB ring 削減推算は理論値（delta entry basis）で **WorkingSet には実測されず**。remainder delta の benefit は save/load time 側（resident メモリではない）。
- **メモリ増抑え構成案（現行コード内・数値付き制約）**: **N=30（ring 64）** — formula は N<=30 で ring=64。制約: ring=64（N=10 と同 slot 数）→ WorkingSet は N=10 ~1.78GB 近傍と期待（**厳密値未計測**）／retention budget=64-30+2=**36**（window 10-13 に対し安全・margin ~23-26）／save amortization=full 30 フレーム毎（N=60 の 60 フレーム毎より弱い → save 削減は N=10〜N=60 中間・**未計測**）／restore chain 最悪=29 deltas（spike は N=10 11.5ms〜N=60 38-41ms 中間・**未計測**）。**trade-off: メモリ抑え（ring 64）だが candidate #1 の save amortization benefit 減弱**。ring formula（2N+8）は hardcode・custom ring（例 N=60 ring 80 budget 22）はコード変更要（runner/vendor・今回は非実施）。
- **注**: +0.47GB は N=60 の ring 拡大純増（retention safety 必須）。remainder delta はこれを軽減しない（ring slot 数不変）。

## delta-alone 補完＋load variance 反復結果（2026-12-17 深夜監視モード項目1-2・`rmd_repeat_r2`）

**run**: `rmd_repeat_r2`（3 arms・exit 1・clean_total=1/3・elapsed 22分12秒・新 exe=canonical release tree=vendor dc20313・harness 同条件）。完了検証: ログ末尾＋成果物（日時/サイズ）＋exit（終了コードのみではない）。

**arm 結果**:
- `n10_on_r2`（N=10・delta ON・delta-alone 補完）: **FAILED・起動時クラッシュ** — SEAT_NONZERO_EXIT seat1/2=**-1073741819（0xC0000005 access violation）・wall_s=28・err log 0 bytes・out log 872 bytes** に `GLFW: Failed to create helper window: 現在のプロセスが Window Manager オブジェクトのハンドルのシステム許容範囲をすべて使用しました`（Win32 65544）→ `Failed to initialize GLFW` → crash。**環境的（desktop heap／Window Manager ハンドル枯渇・一時的）＝コードバグではない**（exe 不変・初回 n60_on=remainder delta ON は clean 完走・arm 2 n60_off_r2 が回復後健全実行）。**前回 n10_on（timeout・~15180/22000・peer-wait/desync）と異なる failure モード**: 今回＝起動時 0 frame クラッシュ。「再実行1回だけ」遵守で再実行せず。
- `n60_off_r2`（N=60・delta OFF・load variance sample2）: **CLEAN**（399s・seat code=0・err ~2.95MB）。
- `n60_on_r2`（N=60・delta ON・load variance sample2）: **FAILED・timeout** — SEAT_NONZERO_EXIT seat1/2=2・wall_s=904・[ggpo:peer-stats] frame~13305 で `send_q 増加 8→16・recv_q=0・ping_ms=233`＝**peer-wait 嵐／send キュー堆積 stall**（~13305/22000・900s cap・timing 未 flush→counter 不在）。前回 n10_on timeout と同型の既知不安定。

**評価（`python docs/ai/tmp/rmd_repeat_eval.py`・throwaway・FRAMES=16496・shortfall 0.12ms/F）**:
- **#1-alone（N=60 OFF・candidate #1）2 サンプル平均**: sample1（元 n60_off）seat-avg **+0.102**・sample2（n60_off_r2）seat-avg **+0.058** → **2-sample avg +0.080 ms/F vs shortfall 0.12 → BELOW（margin -0.040）**。previous 推定 0.161-0.211（line 638・旧 exe）より低い（round2 exe + load variance）。
- **combined（N=60 ON）1 サンプル**: seat-avg **+0.200 ms/F → COVERS（margin +0.080）**。r2 timeout のため **1 サンプルのみ**（2-sample 平均不可）。
- **delta-alone（N=10 OFF vs ON）: 不完全**（n10_on 元 timeout + r2 起動 crash・有効 counter 0）。

**load variance（劇的・反復で確認）**: 同一 N=60 OFF 構成で **loadN 190（元）vs 57（r2）・loadTot 215.2 vs 84.7 us/F（seat1）**。save 側も variance（saveTot 927.3 元 vs 1091.7 r2 us/F・saveFull avg 4356 vs 4996）。→ **単run net は unreliable**（load 側が rollback/load 数で大きくvary・save 側も run 間で変動）。previous 0.161-0.211 は load 増加低側（0.058-0.081・sample2 の load_chg 0.055-0.063 に近接）だが save 削減高側（0.242-0.269）＝sample1 の save（高）＋sample2 の load（低）の組み合わせで、単一run では再現せず。

**ON arm 不安定 pattern（観察・非決定）**: OFF arm 3/3 clean（n10_off・n60_off・n60_off_r2）／ON arm 1/4 clean（n60_on clean・n10_on timeout・n60_on_r2 timeout・n10_on_r2 crash）。remainder delta ON が peer-wait/desync 不安定と相関するかは **サンプル小で非決定**（timeout は既知の peer-wait 嵐・crash は環境的 GLFW）。default 判断材料として記録（断定しない）。

**結論（項目1-2）**: delta-alone 不完全（crash/timeout・再実行指示遵守で追加しない）／#1-alone（N=60 OFF）2-sample avg +0.080＝**BELOW shortfall**／combined（N=60 ON）1 sample +0.200＝COVERS だが r2 timeout・load variance 大きい。**既定化判断材料は不均一（delta-alone 欠・combined 1 sample・variance 大）・自己判断で既定化しない**。

## 追加検証結果（2026-12-17 深夜監視モード続行・`rmd_addl_104`・4-arm）

**run**: `rmd_addl_104`（4 arms・exit 1・clean_total=1/4・elapsed 52分48秒・新 exe=canonical release tree=vendor dc20313・harness 同条件・各 arm 1回・再リトライなし）。順序 n30_off→n60_on→n30_on→n10_on（ユーザー指示；OFF1＋ON3 で厳密交互配置は不可能なため OFF anchor 先頭）。事前確認 PASS（残留プロセスなし・ハンドル正常・GLFW 枯渇兆候なし・arm 1 は battle entry frame 5505 到達で健全確認）。完了検証: ログ末尾＋seat ログ日時／サイズ＋ポーラー CSV（終了コードのみではない）。

**arm 結果**:
- `c1b1_rmd3_n30_off`（N=30・delta OFF）: **CLEAN**（453s・seat1/2 code=0・end 03:11:18）。
- `c1b1_rmd3_n60_on`（N=60・delta ON）: **FAILED timeout**（906s・SEAT_NONZERO_EXIT seat1=2 seat2=2・900s cap）。
- `c1b1_rmd3_n30_on`（N=30・delta ON）: **FAILED timeout**（905s・seat1=2 seat2=2）。
- `c1b1_rmd3_n10_on`（N=10・delta ON）: **FAILED timeout**（905s・seat1=2 seat2=2）。
- timeout は valid failure（ユーザー指示）。環境的 crash（GLFW）は clean 率分母から分離—今次は環境的 crash なし（ON 3 arm いずれも timeout）。

**counter（FRAMES=16496・shortfall 0.12・`rmd_addl_eval.py`）**:
- baseline n10_off（既存・cross-session caveat 付）: save 1205.0/1212.7 us/F・loadN 53/48。
- **N=30 単独（N=30 OFF）: +0.064 ms/F（1 サンプル・per-seat +0.061/+0.067）→BELOW shortfall（margin -0.056）**。新規取得。
- #1-alone（N=60 OFF）: 2 サンプル avg +0.080・range +0.058..+0.102→BELOW（margin -0.062..-0.018）（変更不要）。
- combined（N=60 ON）: 1 サンプル +0.200→COVERS（margin +0.080）。rmd3_n60_on は timeout・NO COUNTER DATA（2 サンプル目不可）。
- delta-alone（N=10）: rmd3_n10_on timeout・NO COUNTER DATA→**依然不完全**。
- N=30+delta（N=30 ON）: rmd3_n30_on timeout・NO COUNTER DATA→**評価不能**。
- → 今次の新規 counter は N=30 単独のみ。ON 3 arm は全 timeout・counter 欠（timing 未 flush）。

**メモリ peakWS（`rmd_addl_mem_eval.py`・ポーラー CSV・timeout arm も kill までサンプリング故 valid）**:
- **n30_off（CLEAN）: peakWS=1.778 GB（ring64）→N=30 は peakWS を N=10 近傍（~1.78GB）に保持・N=60 の +0.47GB（2.235GB）を回避**。ユーザー質問（N=30 がメモリ近傍に収まるか）への回答: **はい**。
- n60_on（TO）: 2.235 GB（ring128・N=60 ~2.25 一貫）。n30_on（TO）: 1.786 GB。n10_on（TO）: 1.786 GB（N=10 baseline）。
- remainder delta ON は常駐メモリに変化なし（n30_on 1.786≈n30_off 1.778・n60_on 2.235≈past N=60 2.25）。

**ON arm timeout 分析（peer-wait signature・記録のみ・因果断定しない）**:
- **stall frame ~13302-13304（ON 3 arm とも一貫）**。previous r2 n60_on_r2 も ~13305→**同型・再発（r2/r3 で 4 instance）**。stall frame は N 依存でない（N=60/30/10 とも ~13304）。
- signature: **send_q 蓄積（14→16 / 5→7）・recv_q=0・peer_frame が local 先行**＝前回（send_q 8→16・recv_q=0・ping_ms 233）と同型。ping_ms は arm 間で作動（n60_on=21/n10_on=320/n30_on=918）→ping 高低は一貫しない。
- **[ggpo] add_local_input failed rc=4: ON arm（TO）1017-1125 回 vs n30_off（CLEAN）110 回（~10x spike）**。previous n60_on_r2（TO）1095→一貫。ただし clean run でも発生（110）→timeout 固有マーカーではない。
- **~13305 に game event なし**（scene-trace は 5505 battle entry のみ・round/KO 迁移なし＝戦闘中）。**clean arm（n30_off）は同一 frame 13300-13302 を normal 通過（send_q=1・ping_ms=15）**→13305 が本質的に問題ではなく **ON arm 固有の停止**。
- restore chain spike: [ggpo:rollback] 活動は可視（n60_on loaded=8012 depth=7）だが **[ggpo:timing] 未 flush（timeout）→load spike 計測不能**。stall と restore 活動の時間関係はログから判定不能（明記）。desync/abort 明示行なし。

**通算 ON/OFF pattern（r1/r2/r3・7 ON + 4 OFF）**:
- **OFF arm 4/4 clean**（n10_off・n60_off・n60_off_r2・n30_off）。
- **ON arm 1/7 clean**（r1 n60_on clean のみ・5 timeout（r1 n10_on ~15180・r2 n60_on_r2 ~13305・r3 n60_on/n30_on/n10_on ~13304）＋1 crash（r2 n10_on_r2 GLFW 環境的））。
- ON timeout は ~13304-13305 に集簇（4 instance）。この ON/OFF 乖離は前回観察（OFF 3/3・ON 1/4）より大きい→**remainder delta ON と不安定との関連への懸念增大（サンプル小・因果は断定しない）**。

**結論（既定化判断材料）**:
- **N=30 単独（メモリ抑制代替）: +0.064 BELOW shortfall・peakWS 1.778GB≈N=10（+0.47GB 回避）**。メモリ安全だが性能不足。
- **combined（N=60 ON）: +0.200 COVERS・ただし clean サンプル 1（r1）のみ・今次 n60_on は timeout**。ON arm 1/7 clean。
- **delta-alone: 不完全（3 attempt: timeout/crash/timeout）**。N=30+delta: 評価不能（timeout）。
- **推奨: ON（remainder delta / combined）は現時点で既定化しない**。理由: ON arm が系統的に不安定（1/7 clean・stall ~13304 集簇・add_local_input rc=4 spike）で、唯一 COVERS する構成（combined）の clean サンプルが 1 のみ。不安定な構成の既定化はリスク高い。**N=30 単独はメモリ安全だが BELOW shortfall で単独では目標未達**。
  - （**後続 Task 1-3 切り分けで精査**・下方「stall 原因切り分け」節参照: stall は **delta 起因でない**（夕方 r3 A/B delta 無し exe でも同一 stall＋対照 run で ON 先頭 CLEAN＋静的解析で機構なし）。ON/OFF pattern は順序・環境の交絡。「ON 既定化しない」推奨は維持だが理由は「不安定（delta 起因）」から「**無益（delta-alone ≈ 0）**」へ迁移。pre-existing stall 脆弱性は全 online 構成に影響し個別調査要。）
- 既定化（ON / N=30 / N=60 / いずれも）は**ユーザー判断**。自己判断で既定化しない。
- ON を検討する場合: ~13304 stall の原因（remainder delta 相互作用 / peer-wait 感受性 / その他）を先に切り分け・不安定解消を前提に再評価（提案であって自己決定ではない）。

## stall 原因切り分け: 横断整理＋remainder delta 静的確認（2026-12-17 深夜監視モード続行 Task 1-2）

**背景**: rmd_addl_104 の「ON 既定化しない」推奨は「ON arm 不安定＝remainder delta 起因」を前提としていた。ユーザーが交絡を指摘: (a) 2026-12-16 夕方 r3 A/B（remainder delta 導入前・exe 23884a6）で初回 n10_1 のみ CLEAN・残 5 arm が peer-wait 嵐 timeout（rc=4 1039-1157・stall ~frame 13290）＝**delta OFF でも同型 signature**。(b) rmd_addl_104 は OFF 先頭（CLEAN）→後続 ON 3 arm 全 timeout の配置で、ON 起因と「arm 順序・連続 run による環境ドリフト」が分離できない。r2 も OFF→ON 順。本節は Task 1（既存ログ横断）＋ Task 2（delta 静的確認）の切り分け結果。

### Task 1: 既存ログ横断整理（`docs/ai/tmp/rmd_stall_analysis.py`・17 arm・4 バッチ・READ-ONLY）

**横断表**（順序はバッチ内実行順・rc4=seat1/seat2「add_local_input failed」回数・stallF=最後 peer-stats frame）:

| batch | ord | arm | N | delta | exe | 結果 | stallF | rc4 s1/s2 |
|---|---|---|---|---|---|---|---|---|
| r3AB-evening | 1 | abr3_n10_1 | 10 | OFF(無) | 23884a6 | CLEAN | 21999 | 76/87 |
| r3AB-evening | 2 | abr3_n60_1 | 60 | OFF(無) | 23884a6 | TIMEOUT | 15704 | 1039/920 |
| r3AB-evening | 3 | abr3_n10_2 | 10 | OFF(無) | 23884a6 | TIMEOUT | 13304 | 1157/1041 |
| r3AB-evening | 4 | abr3_n60_2 | 60 | OFF(無) | 23884a6 | TIMEOUT | 13304 | 1070/1177 |
| r3AB-evening | 5 | abr3_n10_3 | 10 | OFF(無) | 23884a6 | TIMEOUT | 13004 | 1114/1025 |
| r3AB-evening | 6 | abr3_n60_3 | 60 | OFF(無) | 23884a6 | TIMEOUT | 13004 | 1069/1102 |
| rmd-r1 | 1 | rmd_n10_off | 10 | OFF | dc20313 | CLEAN | 21999 | 33/63 |
| rmd-r1 | 2 | rmd_n10_on | 10 | ON | dc20313 | TIMEOUT | 15104 | 1018/1012 |
| rmd-r1 | 3 | rmd_n60_off | 60 | OFF | dc20313 | CLEAN | 21999 | 655/602 |
| rmd-r1 | 4 | rmd_n60_on | 60 | ON | dc20313 | CLEAN | 21999 | 140/139 |
| rmd-r2 | 1 | rmd_n10_on_r2 | 10 | ON | dc20313 | CRASH | - | 0/0 |
| rmd-r2 | 2 | rmd_n60_off_r2 | 60 | OFF | dc20313 | CLEAN | 21999 | 81/53 |
| rmd-r2 | 3 | rmd_n60_on_r2 | 60 | ON | dc20313 | TIMEOUT | 13304 | 1095/1152 |
| rmd-r3addl | 1 | rmd3_n30_off | 30 | OFF | dc20313 | CLEAN | 21999 | 110/114 |
| rmd-r3addl | 2 | rmd3_n60_on | 60 | ON | dc20313 | TIMEOUT | 13304 | 1017/1170 |
| rmd-r3addl | 3 | rmd3_n30_on | 30 | ON | dc20313 | TIMEOUT | 13304 | 1084/1137 |
| rmd-r3addl | 4 | rmd3_n10_on | 10 | ON | dc20313 | TIMEOUT | 13304 | 1125/1029 |

**excluded 環境的 crash**: rmd-r2 n10_on_r2（GLFW window-handle 枯渇 0xC0000005・0 frame・rc4=0）は環境的クラッシュ＝peer-wait stall と別系統（clean 率分母から分離・stall 分析対象外）。

**key findings**:
- **stall は delta 非依存**: 夕方 r3 A/B（exe 23884a6・**delta コード存在前**）で 5/6 arm が同一 signature（rc=4 1039-1177・stall frame 13004-15704・send_q max16・recv_q=0・depth-7 rollback storm ~250 回）。初回 n10_1 のみ CLEAN。→「delta ON が stall を起こす」への**強い反証**。
- **stall frame 集簇 13000-15700**（全バッチ・delta 有無関係）: 13004/13304（最多）/15104/15704→共通脆弱性領域。単一決定論 frame ではなく帯。
- **rc=4 ∝ rollback storm**: timeout 1017-1177／clean 33-655（n60_off clean=655＝中間・rc=4 は N/rollback 活動に比例し単独決定因子でない）。**rc=4 = GGPO_ERRORCODE_PREDICTION_THRESHOLD**（ggponet.h:99）＝GGPO pacing/rollback 状態の症状（ggpo_session.cpp:609-614 add_local_input・delta 非関与）。
- **send_q onset=5506（battle entry+1）は全 arm 共通＝識別子にならない**（clean も timeout も 5506 で開始）。識別は stall 時 send_q=16 継続＋recv_q=0＋rc=4 storm＋21999 未達。
- **遅延 seat は変動**（arm により seat1 or seat2・例: r3addl n60_on seat2 local_behind=61／n30_on seat1 local_behind=50）→一貫した片側遅延ではなく**相互 peer-wait デッドロック**。
- **clean N=60 は load spike 38-53ms ありながら完走**（rmd_n60_off load max 38146us・n60_on 41253us・n60_off_r2 53829us）→restore chain spike 単体では stall せず。
- **「初回 arm CLEAN」pattern**: 夕方 r3 A/B（arm1 clean・arm2-6 TO）＋ r3addl（arm1 clean・arm2-4 TO）の 2 バッチで確認。ただし r1（pos1,3,4 clean・pos2 TO）＋ r2（crash,clean,TO）は mixed→**純粋な順序決定論ではなく間欠的**。

**theory 評価（反証含む）**:
- **ON 起因説: 反証**。夕方 r3 A/B（delta 無し exe 23884a6）が同一 stall（5/6 TO）。かつ r1 n60_on（ON・pos4）は CLEAN。→delta は stall の原因でない。
- **順序・環境ドリフト説: 部分的支持だが完全でない**。「初回 arm CLEAN」pattern（2 バッチ）＋stall frame 集簇（13000-15700）は順序／環境寄与を示唆。ただし r1/r2 mixed 結果（バッチ中位 clean）は純粋な順序決定論を反証→**間欠的**。
- **最良説明: stall は pre-existing かつ intermittent な GGPO peer-wait/pacing 脆弱性**（rollback storm＋peer デッドロック・frame ~13000-15700）である。**delta 非依存・N 非依存**（rc=4 が N=10/N=60 とも同オーダー）、環境要因（連続 run・負荷）で悪化の可能性。rmd バッチ内の ON/OFF 相関は**順序・環境による交絡**。

### Task 2: remainder delta 静的確認（コード証拠・vendor dc20313）

- **m_owned mutation site カバー完備**: write8/write16/write32（iop_memory.h:83-119: RAM 書き込みで m_owned[phys]=1＋m_ownedDirty=true）＋ alloc/fill（iop_memory.cpp:377-378/609-612）＋ reset（:52-53）。**全 write site が flag 設定**（直接 grep 範囲・KI-42 風の見落しなし）。restore 時 flag 追従（:121 m_ownedDirty=in.ownedDirty）。→ stale owned による desync なし。
- **skipOwned inherit＋resim-safe**（iop_memory.cpp:65-121）: capture は clean 時（skipOwned && !m_ownedDirty）copy skip（out.owned clear）／restore は skipOwned 時 live bitmap 継承（copy しない・empty 検査で fixed-size bitmap への empty 割当回避）。**flag は snapshot 一部**（:68 save・:121 restore）→re-sim が同一 skip 決定を再現＝決定論的。
- **remDeltaMask inherit chain 健全**（ps2_runtime.cpp:6842-6851）: base/full entry は owned 保持（rollback chain anchor）／delta entry のみ skip（rdramDeltaEncoded gate・saveState clears・saveStateDelta sets）／**mask は常に代入（full/base=0）→ring slot 再利用で stale mask 持ち越しなし**（:6849-6850）／OFF は mask 0 維持（bit-identical）。load は mask bit0 で skipOwned（:6957）。→ base anchor→delta inherit の chain が正しく、masked block が stale slotを読まない。
- **ON 時遅延/desync/peer-wait を起こす機構なし**: delta は owned bitmap の save/restore（IopMemory/ps2_runtime）のみ触り、input/GGPO pacing 非関与。delta ON は clean 時 owned copy skip→neutral or faster（遅延機構なし）。peer-wait（rc=4 storm・send_q/recv_q）は GGPO input/pacing 症状（pre-existing・delta 有無関係）。
- **結論: remainder delta に ON 時遅延/desync/peer-wait を起こす機構は無い**（flag カバー完備・resim-safe・pacing 非関与）。夕方 r3 A/B（delta 無し exe で同一 stall）と合わせ **stall は delta 起因でないと確定**。
- **効率的観察（stall 機構ではない・修正案のみ・今回はコード修正しない）**: dirty flag は **RAM 書き込み毎に設定**（write8/16/32 が m_owned[phys]=1＋flag true・bitmap 実変化 0→1 のみではない）→skip は save 間隔内に RAM 書き込みゼロの時のみ発火。IOP が RAM active なら skip 発火希少→delta ON の owned copy 削減効果は限定（実測「delta ON 常駐メモリ変化なし」n30_on 1.786≈n30_off 1.778・ring128/64 と整合）。**修正案（実装しない）**: flag を実 bitmap 遷移（0→1 への変化）時のみ設定、または content-version tracking（resim-safe 維持・flag は snapshot 一部）。これで skip 発火が増え削減効果の実現見込み。

### 既定化判断への含意

- 「ON 既定化しない」推奨の前提（ON 不安定＝delta 起因）は**崩れた**——stall は delta 起因でない（pre-existing 脆弱性・夕方 r3 A/B が反証）。
- ただし **pre-existing な peer-wait stall 脆弱性**が全 online 構成に影響（intermittent・frame ~13000-15700）→これは**別問題（online 同期頑健性）**として個別調査/修正要。delta 既定化と無関係。
- remainder delta の性能.case（combined +0.200 COVERS）は依然 1 サンプルのみ。delta-alone は未計測（Task 3 順序入替対照 run で補完試行中）。
- 既定化（ON/N=30/N=60/いずれも）は**ユーザー判断のまま**。本分析は「不安定＝delta 起因」を反ON論拠から除外するが、pre-existing stall 脆弱性＋性能サンプル薄さは判断材料として残る。

## stall 原因切り分け: 順序入替対照 run 結果＋総合結論（2026-12-17 深夜監視モード続行 Task 3）

**対照 run**: `rmd_ctl_104`（順序入替: Arm A=n10_on delta ON 先頭→Arm B=n10_off delta OFF 後続・N=10 両 arm・cap 600s（<900s・clean 実績 440-453s に対して ≥147s（≥32%）margin・stall は deadlock で any cap 内完走不能）・各 arm 1 回再リトライなし・exit 0・elapsed 16分45秒・exe=canonical release tree=vendor dc20313・harness 同条件）。事前確認 PASS（残留プロセス 0・GLFW 枯渇兆候なし・cpu_avg 16%・free 9016MB・Strata 非停止）。目的: ON 起因と順序・環境ドリフトの分離。**判定基準は事前固定（後付け変更なし）**。完了検証: ログ末尾＋seat ログ日時/サイズ＋counter flush（終了コードのみではない）。

**arm 結果**:
- Arm A `c1b1_rmd4_n10_on`（N=10・delta ON・先頭）: **CLEAN**（430s・seat1/2 code=0・end 04:20:39・counter flush ✓・cfg interval=10 ring=64・saveTot 1234.8/1233.5 us/F・loadN 54/53・loadTot 23.5/20.6 us/F）。
- Arm B `c1b1_rmd4_n10_off`（N=10・delta OFF・後続）: **CLEAN**（573s・seat1/2 code=0・end 04:30:14・counter flush ✓・cfg interval=10 ring=64・saveTot 1197.0/1199.6 us/F・loadN 158/140・loadTot 56.6/57.5 us/F）。
- clean_total=2/2。wall A/B（430 vs 573s）は判定 basis 外（ユーザー決定: counter のみ・wall は peer-wait 不安定で unreliable）。

**事前固定判定基準の適用**: **both clean → 「intermittent, not a deterministic ON bug」（間欠的・決定論的 ON バグでない）**。**delta ON（Arm A・先頭）が CLEAN 完走 → ON 起因説は決定的に反証**（ON が stall 原因なら Arm A が stall するはず・しなかった）。

**delta-alone counter（A clean → 取得・`docs/ai/tmp/rmd_ctl_eval.py`・FRAMES=16496・shortfall 0.12）**:
- **same-session（primary・cross-session drift 回避）: B(OFF baseline) vs A(ON treatment) net ≈ 0**（seat-avg **-0.001 ms/F**・range -0.005..+0.003・per-seat save_red -0.038/-0.034・load_chg -0.033/-0.037）。
- cross-session ref: baseline n10_off(r1) vs A(ON) net -0.027 ms/F（range -0.032..-0.022）。
- → **remainder delta ON は N=10 で測定可能な性能 benefit を提供しない（net ≈ 0・variance 内）**。Task 2 静的所見と整合（dirty flag が RAM 書き込み毎に設定→skip 発火希少→owned 2MB copy 削減が実現しない）。
- load variance 支配的: A(ON) loadN=54 vs B(OFF) loadN=158（rollback 数差・delta 効果でない・loadN が run 間で激変既知）。saveTot A(ON) 1234 > B(OFF) 1197（ON の save がやや高い＝skip 非発火＋variance・delta 削減の逆）。
- **Sample 1・load variance caveat。単 run 値は確定値ではない。**

### 総合結論（Task 1-3 集成）

1. **stall は remainder delta ON 起因でない（三重反証）**: (a) 夕方 r3 A/B（exe 23884a6・delta コード前）5/6 arm 同一 signature（rc=4 1039-1177・stall 13004-15704）／(b) 対照 run で ON 先頭 CLEAN（430s）／(c) 静的解析で delta に stall 機構なし（flag カバー完備・resim-safe・pacing 非関与）＋ rc=4=GGPO_ERRORCODE_PREDICTION_THRESHOLD（既存 pacing 症状）。
2. **stall は pre-existing かつ intermittent な GGPO peer-wait/pacing 脆弱性**（rollback storm＋相互 peer デッドロック・frame ~13000-15700・N 非依存・delta 非依存・環境/順序依存で間欠発現）。rmd バッチ内 ON/OFF 相関は順序・環境の交絡（「初回 arm CLEAN」pattern・r1/r2 mixed）。判定: both clean→intermittent, not deterministic ON bug。
3. **remainder delta ON は測定可能な benefit 提供しない**（delta-alone same-session ≈ 0・N=10）。combined（N=60 ON）+0.200 vs #1-alone（N=60 OFF）+0.080 の差 +0.120 は load variance/noise の可能性大（単 sample・delta-alone ≈ 0）。
4. **0.12 shortfall を reliable に cover する構成は無い**: #1-alone +0.080 BELOW（2 sample）／N=30 +0.064 BELOW（1）／delta-alone ≈ 0／combined +0.200（1 sample・noise 可能性）。
5. **pre-existing stall 脆弱性は全 online 構成に影響**（ON/OFF  both）→ 別問題（online 同期頑健性）として個別調査/修正要。delta 既定化と無関係。
   - （**2026-12-17 訂正・詳細 `2026-12-17-stall-vulnerability-investigation.md`**: 上文の「rollback storm＋相互 deadlock」性格付けは訂正された — deadlock/storm **ではない**（rollback depth 7 正常・frame 前進・peer-wait barrier は "peer caught up" で回復）。正確には **wall budget を枯渇させる持続的 pacing oscillation（limit cycle）**: rc=4（prediction threshold・peer が 8 frame 超先行）＋barrier（sleep45ms 再試行）反復 → 実効 ~14.7fps（clean ~48.5fps 比）→ 目標 22000 frame 未到達で 900s launcher kill（exit 2 = launch_runner timeout kill・`launch_runner.ps1:148-166`）。runner は TIMESYNC pacing を log のみで未処理（`ggpo_session.cpp:281-283`）。transport は loopback 127.0.0.1（network 非関与・send_q/recv_q は peer 進行速度問題）。**個別調査完了・修正候補提案済（計装 E 先行推奨・TIMESYNC pacing A・fail-fast D・ユーザー判断待ち）**。）

### 既定化判断への含意＋推奨

- 「ON 既定化しない」推奨の元の前提（ON 不安定＝delta 起因）は**反証された**。ただし **ON は benefit も提供しない（delta-alone ≈ 0）→ ON を既定化しても性能利得なし**。推奨の理由は「不安定」から「無益」へ迁移。
- shortfall は別の性能アプローチ要。**設計済み spu2.ram 省略 probe（~0.2ms/save 見込み・IRQ 計装前提・未実装）**は代替方向として位置づける（remainder delta は無益・spu2.ram 省略は別削減源・volatile だが save 丸ごと省略で ~0.2ms/save 見込み・IRQ 計装でオーディオ整合維持前提）。**朝の判断材料・実装しない**（ユーザー指示）。
- 既定化（ON/N=30/N=60/いずれも）は**ユーザー判断のまま**。自己判断で既定化しない。
- 推奨: **remainder delta ON を現時点で既定化しない**（理由: benefit 測定不可 delta-alone ≈ 0＋shortfall を cover しない。不安定は delta 起因でないが pre-existing stall 脆弱性が全構成に存在し個別調査要）。性能必要なら spu2.ram 省略 probe（設計済み・未実装）を朝の判断材料として検討。

## 補足 — probe 数値整合確認（2026-12-18・既存ログのみ・新規 run なし・判断材料更新のみ）

- **出典**: `scratch/probe_stepdeep_104_p1_e_off_a1_seat1_err.log`（battle 窓・e_off・12:1x JST）: `[save-prof] saveFull n=1664 avg_us=4403 | saveDelta n=15052 avg_us=955 dirty_avg_us=136 remainder_avg_us=819 dirtyPages_avg=183`／remainder sections = `iopSubsystem=738` us/save 支配（他 vuInterpreter 28・codeRegions 13・scheduler 12・vuCodeData 6・rpcSifAudio 5 ほか小計）／`[step-prof] dispatch n=246203012・iopFlush n=8986695 avg_us=0`（1/61 sampling）。
- **per-frame save amortize**: saveFull は saveDelta 比 ≈ 1/9 frame（1664/15052）→ 4403/9 ≈ 489us/frame＋saveDelta 955us/frame ≈ **save 合計 ≈ 1.44ms/frame ≈ 6.249ms baseline の 23%**。
- **整合判定（棄却）**: 「step 6.249ms/frame の未分解 ~4.3ms ≈ save 成分」仮説は **probe 数値で棄却**: saveFull 4.4ms は per-event（~1/9 frame amortize）であり per-frame ではない。per-frame save ≈ 1.44ms のみ。未分解 ~4.3ms の主因は guest 実行 hot path（dispatch 0x25xxxx-0x29xxxx・top15/top3=29.4%）＋RPC audio 等であって save ではない。
- **候補#1／N=30**: #1-alone +0.080／N=30 +0.064 = shortfall 0.12 を BELOW（cover 不能・既存記録どおり整合）。combined +0.200 は 1 sample・noise 可能性大（不変）。
- **spu2.ram 省略 probe（~0.2ms/save・設計済み未実装・IRQ 計装前提）と owned 2MB skip（static・changed_frames=0/3000）の桁整合**: iopSubsystem 738us / ~6-8MB copy ≈ 0.1ms/MB → 2MB block ≈ 0.2ms/save で両候補とも同桁。**両者実現でも単独では shortfall 0.12 を reliably cover しない可能性**（0.2ms は上限見込み・IRQ 計装コスト控除前）→ 朝の判断材料・実装しない（ユーザー指示）。**シングルにしか効かない案は主候補にしない**（ユーザー指示: 両候補とも online save 成分であり online 経路で効くため主候補適格だが、 tonight の主線は field 級 y／semantic state）。
- **probe 膨張注記**: probe run の step 絶対値は計装膨張 ~5-6%（dispatch 0.4%＋RPC 0.5%＋dirty 4.8%）を含む。baseline = judgment build 6.249ms。分解比率・分布形状・RPC sizing は影響なし。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
