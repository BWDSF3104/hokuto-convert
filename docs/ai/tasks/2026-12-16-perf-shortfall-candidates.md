# 性能不足分候補の実装: pre計測→full base間隔延長先頭→remainder差分化（効果/リスク順に1つずつ＋A/B・flip後 steady 0.95ms/F に対し目標 ~1.3ms 不足 ~0.35ms）

**Status**: 進行中（A/B 無効原因調査完了: candidate #1 非関与を証拠で確定（gate run N=60 code=0 完走・失敗は N=10/N=60 両方・exit code=2 源泉は GPU fatal quick_exit(2)/desync abort _Exit(2) の既存機構・slow run は launcher 600s timeout 一致）＋harness exit code 検査対策済（vs2p_fight_run.ps1 non-zero throw・全 caller covered）＋flip pkg 無影響（hokuto_online_20261216_flip・既定 N=10・PS2X_GGPO_BASE_INTERVAL 設定なし）確認 → adoption HOLD 維持）
**Date**: 2026-12-16
**Next Action**: A/B 再投入（clean run 3+3 確保・harness exit code 検査済・slow run/timeout monitor・runner 空き次第）→ clean run 揃うまで perf 判定出さない → .104/.114 軌道分離差の追加調査（CaptureFrames A/B・flip 再現性は 2 軌道が出る .104 側構成で再検証）→ 反転機構診断（静的）→ Adoption 判断（ユーザー判断待ち・自己判断で flip/既定化しない）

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

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
