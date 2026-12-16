# 性能不足分候補の実装: pre計測→full base間隔延長先頭→remainder差分化（効果/リスク順に1つずつ＋A/B・flip後 steady 0.95ms/F に対し目標 ~1.3ms 不足 ~0.35ms）

**Status**: 進行中（候補#1 実装完了: vendor ec82f18・PS2X_GGPO_BASE_INTERVAL env 引数化（既定10・bit-identical）＋ring slot 導出（N<=30→64・N>30→2N+8・N=60→128・retention depth budget slots-N+2 解析済）
**Date**: 2026-12-16
**Next Action**: baseint_release_build 完了通知待ち→決定論ゲート（N=30/N=60: cross-run 完全一致＋drift 0＋gate 基準 0x15adf9999b186a51 一致）→性能A/B（交互反復 N=10 vs N=60＋load min/avg/max＋chain 長実測）→通過時のみ既定化判断・不合格は記録して候補#2（remainder 差分化・iopSubsystem remainder 内容分析は build 中に並行実施可）へ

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
- **build**: `baseint_release_build`（pid 14360・start ~13:55 JST・log `scratch/baseint_release_build.log`・成果物 `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`・vendor head ec82f18・manifest slug baseint_release_build・vendor clean gate PASS 前提で投入）。
- **ゲート計画**: N=30＋N=60 各1 run（vs2p・deterministic env・flip ゲート same form）→ gate hash **0x15adf9999b186a51 一致**＋cross-run 完全一致＋drift 0＋P1a drift0（gsVram=0）維持。N=10 既定は flip ゲート（c1flip_def_a/b）で再現性確認済を参照。
- **A/B 計画**: 同一 exe・**N=10×3 vs N=60×3 交互反復**（seat1+seat2・SAVE_PROFILE=1・[ggpo:cfg] で env 効き検証・saveFull 数 1651→~275 期待・load min/avg/max）→ wall＋step/save 分解比較。N=30 は N=60 がゲート不合格の場合のみ A/B。
- **memory 増（N=60・ring 128）**: delta slot 中心で +~200MB/instance 試算（full base は ring の 1/N）→ 既定化判断時に pkg 配布側への影響として記録（既定は N=10 のまま・flip はユーザー判断）。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
