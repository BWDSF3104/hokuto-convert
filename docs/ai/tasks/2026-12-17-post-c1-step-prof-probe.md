# post-C1 step分解再プロファイリング probe（内訳・IOP gate sizing・guestホットパス特定・dirty分布同梱）

**Status**: 進行中（後続4項目 Task3 記録済: 性能残 bound 感度＋per-phase 分割優先順位 bullet — battle window 16,495 frame・dispatch+idle point 4.83-4.85ms/F・range [3.61,5.31]・share [57.7%,85.0%]・dominant 結論は全 range で堅牢・分割優先順位 P1=dispatch vs idle／P2=transfer+GS battle split／P3=iopFlush ns／P4=vifgif sub-split＋GS read/write・旧 12.7K dispatch/frame は分母 15500 基準→再計算 11.9K/frame に訂正）
**Date**: 2026-12-17
**Next Action**: ユーザー判断待ち: per-phase probe の実施可否（優先順位 P1=dispatch vs idle 記録済・probe 実施は別判断）と性能残 bound（~0.35ms shortfall）の追跡。本タスクでは probe 実施・build・既定化 はしない（記録のみ）。semantic 側後続4項目（Task1/2/4）は semantic task・mapping 補足 14w 参照。

## 意図 / 背景

ユーザー承認（2026-12-17 10:38 JST）: post-C1 step 分解再プロファイリング probe 実施（`reference/approach-native-rethink-design.md` §12 の最初 probe）。目的: (1) step 6.249ms/frame の post-C1 内訳 (2) IOP gate 候補 sizing（0.45-1.8ms/frame 見込みの検証 = iopFlush コスト＋battle RPC トラフィック）(3) guest ホットパスの特定 (4) depth 3（step≤3.67ms）／depth 7（step≤1.58ms）到達に必要な削減量との対応。条件（ユーザー指定）: .104 Phase 1 タイミング測定と重ねない（**Phase 1 完了済・充足**）／.114 Phase 2 を妨げない（**.114 P2 完了・確保失敗済・充足**。probe は .104 のみ）／計装は env ゲート既定 OFF／ゲストコード改変はソース管理条件準拠 — **本次の追加はすべて runner/runtime 層（hand-written）で生成 guest コード（parts/register_functions）不変**（旧禁止「生成済み guest コード変更」の論点上問題が発生しない・解除範囲は未決定のまま）／方針転換は未承認 → **probe と sizing までで止め、採用判断はユーザーへ返す**／ドキュメント整合チェック＋報告に完了件数/総数。

**実施タイミングと条件（ユーザー依頼の記録）**: build/run は **P2 .104 再実行（stallph_p2_104・10:36:06 起動・実行中）完了待ち** — .104 runner 直列（local runner 同時 1 本）＋ exe ロック（実行中 exe の再 build 不可）＋ Phase 1 タイミング測定との非重ね（P1 完了済）。probe run 条件: **.104・battle 窓**（asset 4400 vs2p・target 22000・loopback 2seat）／env = `PS2X_STEP_DEEP=1`（新・本 probe）＋ `PS2X_FRAME_PROF=1`（VIF/GIF＋GS caller ns）＋ `PS2X_SAVE_PROFILE=1`（既存 step-prof/save-prof）＋ `PS2X_ONLINE_INPUT_LOG=1`＋ delta ON N=10＋ **E OFF**（pure step timing・stall-diag 非使用）＋ EK OFF／clean 確保（cap ~3・doomed/stall 時 も probe data は中断点まで有効・記録）／**perf 判定は .104 のみ**（.114 は ~2x 速度差＋stall 非再現で生産 baseline と比較不能 — P2 .114 観察 12/12 CLEAN @~200s 参照）。順序: P2 判定 → **probe（build＋run＋解析）→ P3 起動**（ユーザー承認が原計画「probe は Phase 1-4 後」を差し替え・probe ~1h で P3 遅延は限定的・.104 runner 直列）。

## 調査結果 / 変更内容

### 既存計装棚卸し（2026-12-17・実物照合）

- **PS2X_FRAME_PROF=1**: gVifGifNs（VIF/GIF 処理・hook 実在: ps2_vif1_interpreter.cpp:87,100,291,304＋ps2_memory.cpp:2196,2509,2536 DMA copy）＋ gGsCallerNs（gs_frontend.cpp:811）— **accumulation は実在するが dump 欠如**（cerr 出力なし・ps2_frame_prof.cpp 照合）。
- **PS2X_SAVE_PROFILE=1**: [step-prof] dispatch count＋iopFlush sampled（1/61）n/avg_us/samples＋battle 窓 delta（ps2_frame_prof.cpp:206-221）／[save-prof] saveFull/saveDelta/remainder sections/eeTimers sampled phase/eeLazyFlush（C1）— **現行 exe に既出**（P1 ログで出力確認: e_off a1 = dispatch n=248.8M・iopFlush n=9.1M avg_us=3-4・eeTimers calls=0（C1 後直接呼 0）・eeLazyFlush flush_ns=89.9M）。
- **dispatchGuestBranch**（ps2_runtime.cpp:1926）: targetPc/sourcePc/fallthroughPc/kind 利用可・gDispatchCalls counter site（:1935-1938・saveProfile gate）・ps2BlockDiag region 限定 per-page count の前例（:1945-1949）。
- **RPC chokepoint**: SifCallRpc（RPC.cpp:510・sceSifCallRpc :1192→1200 経由）— clientPtr(reg4)/rpcNum(reg5)/mode/sendBuf 読取可・SifRpcDebugEvent 基盤在るが **unhandled RPC のみ [IOP/RPC trace:unhandled] 出力**（:121-155・signature dedup ≤128）→ **handled RPC の per-call トラフィックは未出力** → 新規 counter 要。
- **dirty marking funnel**: ps2MarkRdramDirty = **単一 funnel**（include/runtime/ps2_memory.h:88 static inline・全 call site 経由: ps2_memory write8/16/32/64/128（:1052-1287）＋DMA copy（:1841,2163）＋EeScheduler（:3029,3746,4188）＋syscall/stub 群（CD/LibC/MemoryCard/SIF/FileIO/RPC/System/Runtime.h/Support.h/ps2_iop_host/ps2_runtime））→ ヒストグラム 1 site で全 marking を捕捉。
- **dump call sites**: ggpo_session.cpp:1493 dumpSaveProfile（session end）／main.cpp:1855 markSaveProfileBattleEntry（battle entry・session established）。

### probe 計装設計（最小・env ゲート `PS2X_STEP_DEEP=1` 既定 OFF・runner/runtime 層のみ・生成 guest コード不変）

1. **dispatch per-block histogram**（guest ホットパス特定）: ps2_runtime.cpp dispatch counter site 追加 — `gStepDeepDispatchHist[(targetPc-0x100000)>>2]`（0x100000-0x39B100 exact addressing・683,072 slot×4B≈2.7MB・range 外は別 count）— **battle entry snapshot → dump は battle 窓 delta top-64**（PC/count/シェア）。per-block execution time は計測しない（**frequency-based ranking —  limitation 明記**。深い per-block timing = 後続候補）。overhead 見積り ~0.1%（248M increment×~1ns）。
2. **RPC per-call counter**（IOP gate sizing）: SifCallRpc 入口に ScopedRpcNs（RAII・**全 calls 計時** — RPC は低頻度なので sampling 不要・既存 recursive_mutex 直下）＋ mutex 保護 map（key=clientPtr<<32|rpcNum → count/totalNs）— battle snapshot → dump top-32（count/avg ns/シェア）→ 「battle RPC audio 中心」仮説の検証＋rpcNum 別 sizing。
3. **dirty page 分布 histogram**（semantic scope 特定・設計 doc §12 同梱項目）: ps2MarkRdramDirty funnel 追加 — `gDirtyPageHist[offset>>12]`（8192 page×4B=32KB・per marking call）— battle snapshot → dump top-64 page（phys addr/count/シェア）＋ coverage（non-zero pages）→ 183 pages/frame の分布を semantic 領域（0x309000-0x360FFF IR1 乖離 page／0x2FC4C0 record manager／0x30bfc1 scene 等）へ写像。overhead 見積り ~0.75%（~3.8B increment×~1ns・probe 限定 — judgment run では使わない）。
4. **FRAME_PROF counter dump 補完**: dumpStepDeep が PS2X_FRAME_PROF 有効時 gVifGifNs/gGsCallerNs を出力（cumulative）→ VIF/GIF＋GS frontend コストが「accumulation のみ」から取得可能に。
5. **呼出**: dumpStepDeep() = ggpo_session.cpp:1493（dumpSaveProfile 隣・OFF 時 inert）／markStepDeepBattleEntry() = main.cpp:1855（markSaveProfileBattleEntry 隣・snapshot 2.7MB＋32KB＋map・one-shot）。

**env 設計**: 新規 master env `PS2X_STEP_DEEP=1`（stall Phase driver は設定しない → P3 等の judgment run にゼロ影響・static bool cached check＝OFF 時 inert）。既存 SAVE_PROFILE/FRAME_PROF は probe run で併設（既出ライン＋VIF/GIF/GS ns）。

**ソース管理（ユーザー条件準拠）**: 追加 file 8 = ps2_frame_prof.h/.cpp・ps2_runtime.cpp・RPC.cpp・include/runtime/ps2_memory.h・**ps2_memory.cpp**・ggpo_session.cpp・main.cpp — **すべて hand-written 層（nested repo 追跡対象）で生成 guest コード不変** → 旧禁止「生成済み guest コード変更」は論点上発火しない（解除範囲は未決定のまま・本次で先回りしない）。commit = nested repo（**local-only・上流分離維持** — ran-j/PS2Recomp へ push しない）＋ main repo docs（commit+push 同時）。main repo runner_sources mirror 同期は **ユーザー判断待ちのまま**（stale 既知・approach task §10 記録）。

**決定論影響**: env OFF 時 = 生産パス inert（計装コード存在のみ・build 後 entry-gate hash MATCH で中性確認 — probe run 自体の entry hash 0x15adf9999b186a51@5505 MATCH も neutral 証拠）。ON 時 = 観測のみ（state 不変・counter/histogram は rdram 外）。切り戻し = env _unset_ 即 inert（コード除去不要・stall 実装前例踏襲）。

**実装確定（2026-12-17・コード反映済）**: counter はすべて **plain（non-atomic）store** — dispatch hist は game thread 単一 writer、dirty hist は benign cross-thread race 許容（分布データのみ・timing 意味なし）。ps2MarkRdramDirty は既存 loop を分岐複製（`g_ps2StepDeepDirty` plain bool・g_ps2RdramDirtyTracking と同じ静的初期化 site（ps2_memory.cpp）で設定・**OFF 時は従来パスとバイト同一**）。RPC map は mutex 保護＋full-call RAII 計時（ScopedRpcNs・RPC.cpp SifCallRpc の register 読取直後・全 exit path 網羅）。battle snapshot = markStepDeepBattleEntry（main.cpp・markSaveProfileBattleEntry 隣・dispatch hist 2.7MB＋dirty 32KB＋RPC map copy・`PS2X_STEP_DEEP` 未設定時は即 return）。dump = dumpStepDeep（ggpo_session.cpp・dumpSaveProfile 隣・[step-deep] ブロック: dispatch battle-delta top-64（PC/n/share）／rpc top-32（client/rpcNum/calls/avg_ns/share）／dirty battle-delta top-64＋coverage／FRAME_PROF 有効時 vifgif_ns＋gscaller_ns）。**overhead 見積り（probe run の step 膨張）**: dispatch ~0.4%＋RPC ~0.5%＋dirty ~4.8% ≈ **~5-6%** — probe run の [step-prof] step 絶対値はこの分膨張（解析時に明記・分解比率・分布形状・RPC sizing は影響なし・絶対 baseline = judgment build 6.249ms）。env OFF = inert（1 bool load のみ・judgment run ゼロ影響）。

### 実行順序（記録）

**状態更新（2026-12-17 ~11:00 JST）**: step 1 完了（計装 8 file＋記入）。**step 2 訂正** — clean gate（source management condition 2・`vs_main_release_ltcg.ps1:36-44`・未コミット vendor diff で build 拒否）が build 前 nested commit を強制: **nested commit bf3d4ce 完了**（branch main・local-only・上流分離維持・8 files 304 insertions・status clean 確認）。**P2 .104 停止（後回し）** — ユーザー指示「native-first 優先・P2 は競合しない範囲でのみ・競合なら後回し」→ 競合確定（probe build の exe ロック）→ ~11:00 JST 停止（`background_build.ps1 stop` killed=9・全プロセス消滅・部分データ a1/a2 CLEAN fire=0）。**build 実行中**（probe_stepdeep_build・pid 2108・~11:00 JST 起動・LTCG ~15-30min・pre-build exe 60,119,552B @09:15:42・完了は bg-build-notify 通知駆動）。step 3 以降は build 完了通知待ち。

1. （本セッション）計装実装＋task file 記入 — ~~build しない~~（訂正: clean gate が build 前 commit 強制・bf3d4ce 完了・build 起動済）。
2. P2 .104 完了通知 → 判定＋中間報告 → **build**（増分 release LTCG・background_build 正典経路・P2 完了後）→ build 成功実確認（manifest/flagcheck/run-exe-gate・exe 更新日時/サイズ）→ **nested repo commit**（ソース必須・local）。
3. **probe run**（.104・上記条件・clean 確保 cap ~3）→ 解析（内訳表＋IOP sizing＋hot path＋dirty 分布＋**depth 3/7 削減量対応**）→ sizing 報告 → **採用判断はユーザーへ返す**（方針転換は未承認・自己判断しない）。
4. probe 完了後 **P3 起動**（.104・事前固定条件表どおり・f_off timeout4 cap10 → f_on valid2 cap6・E ON VALVE_N=1 D2 OFF EK OFF）。
5. 完了時: task file 記入＋end・current-task.tsv 行削除・整合チェック・commit/push・報告（完了件数/総数）。

## Verification

（記入）

## 次測定対象と測定方法（item3・2026-12-18 既存 probe 再解析・既定化なし・実装着手なし）

- **再解析（既存 step1 core データ）**: step 6.249ms/frame は hot path（top15 関数・0x25xxxx-0x29xxxx 支配・top3=29.4%）＋RPC audio 93.17%＋save remainder iopSubsystem 738µs＋C1 eeTimers=0 まで分解済。**step 未分解 ≈4.3ms/frame は frequency-based probe では未計測の per-phase dispatch timing** に相当。
- **次に測るべき対象**: **per-phase 6.249ms 内訳の normalization（dispatch timing 計測）**＝step 未分解 ~4.3ms を dispatch／transfer／GS／IOP phase へ分解。
- **iopFlush avg_us=0 判定（2026-12-18 既存 probe ログ再解析）**: avg_us=0 は **samples が n/61 と比例して存在する run**（n=2108695 samples=34568・n=8877854 samples=145538）で観測＝**sampling miss でなく sub-µs（整数 µs 量子化・平均 <0.5µs）または sub-resolution 計測**。avg_us=1-2 の run（n=1.3M-4.7M・samples=n/61）と併せ iopFlush は ~0-2µs の低コスト機構。→ **sampling artifact ではなく sub-µs 側**（決定的 ns 解決出力は未実装・必要なら ns 分解 probe で再確認）。
- **per-phase dispatch timing probe 挿入箇所**: step/dispatch ループの phase 境界（`ps2_runtime.cpp` dispatchGuestBranch／step loop の dispatch count 蓄積箇所）＋GS flush 境界＋IOP RPC 入口（`RPC.cpp`・per-call counter 既提案）。**phase 毎 ns を蓄積し 1 回 dump**（per-frame dump ではなく集計）でオーバーヘッド最小化。
- **計装オーバーヘッド見積り**: steady clock 読み 1 回 ~20-30ns・集計方式（phase 境界数百/ frame を蓄積・dump 1 回）で **<1%**（per-frame dump なら ~3-5%・非採用）。
- **測定方法／手順**: env ゲート `PS2X_STEP_PHASE_PROF=1`（**既定 OFF**）で計装・**.104 のみ**（perf A/B は .104 限定・.114 は性能判定不使用）・決定論 scheduler・**判定 exe 非上書き**・phase 合計と step 6.249ms の整合で ~4.3ms 未分解を normalization。probe は runner/runtime 層 hand-written のみ・生成 guest コード不変。**build・既定化判断はしない**（候補選定・adoption はユーザー判断）。
- **per-phase 実施前検証（2026-12-18 静的照合・build/既定化なし）**: 挿入箇所＝vblank ループ（`ps2_runtime.cpp:7799` `for frame<targetVblank`）本体の phase 境界＝EE dispatch（`dispatchGuestBranch:1926` 経由 guest 命令）／DMA・GIF・VIF transfer／GS write-read／IOP RPC（`RPC.cpp`）／idle-wait。**覆盖条件**: 各 dispatch/transfer 反復を exactly-one phase に帰属（重複なし）＋idle-wait 独立 phase 計上（欠落なし）＋タイミングが vblank 本体を bracket（start 初 phase 前・end 末 phase 後）。**正規化条件**: sum(phases)+idle == step 6.249ms/frame（clock 誤差内）＋dispatch count×per-dispatch avg との cross-check（既存 step-prof dispatch n と整合）。**オーバーヘッド根拠**: per-dispatch 反復 each 2 clock reads は ~30K dispatch/frame×2×10-25ns＝**0.6-1.5ms/frame（step の 10-24%）＝過大**→ **rdtsc（~10ns）＋sub-step/transfer-batch 粒度（~hundreds/frame）＋sampling（iopFlush と同 1/61）** で **<1-3%**。per-iteration 全計時は non採用。
- **dispatch×step 再照合と phase 寄与 bound（2026-12-18 既存 probe ログ・build/probe 実施/既定化なし）**: `c1b1_ab_n10_1` loop end frames=**22000**。dispatch total n=247,443,862 → **11.2K dispatch/frame**（battle 196,091,092/15500=**12.7K/frame**）。iopFlush total n=9,053,058 → **411/frame**（battle 503/frame）avg_us=1。**bound（既存証拠）**: IOP flush = 411-503 calls/frame × 0-2µs = **[0, ~1.0]ms/frame**（avg=1 で ~0.4-0.5）。residual（EE dispatch+transfer+GS+idle）= 6.249 − IOP = **[5.2, 6.25]ms/frame**。per-dispatch avg（residual 全部 dispatch と仮定）= **0.41-0.56µs**。phase 別期待寄与: **EE dispatch ∈ [~4.3, ~5.2+]ms**（未分解 ~4.3 が dispatch 支配・hot path top3=29.4%）／**transfer+GS+idle ∈ [0, ~1.9]ms**（residual−dispatch 下限）／**save ~1.44ms**（既計測・step 内か別かは正規化条件で確定）。**~4.3ms 未分解 ∈ residual [5.2,6.25]**＝per-phase probe が residual を dispatch/transfer/GS/idle へ分割すべき。正規化: sum(phases)+save+idle==6.249（clock 誤差内）＋dispatch×per-dispatch cross-check。（**superseded by 次 bullet: save は step の外・正規化は sum(phases)+idle==step**）
- **save の step 内外判定＋正規化式確定＋bound 縮小（2026-12-18 後続・既存コード／ログのみ・build/probe/既定化なし）**:
  - **save は step の外（確定）**。計測コード: `_stepTiming`／step phase（phT3→phT4・forward ggpo_session.cpp:809-813・resim :1440-1443）は `_runtime.step(fi)` のみを wrap；save counter（`gSaveFullCalls`/`gSaveDeltaCalls`・ps2_runtime.cpp:6695/7105・`PS2Runtime::saveState`/`saveStateDelta` 内）は GGPO save callback（`ggpoSession_saveState`→`onSaveGameState`・ggpo_session.cpp:310/1040-1080）で増分され、当該 callback は **`ggpo_advance_frame` 内**（advFrame phase phT4→phT5・:825／resim re-save :1455-1459）で実行 → step と save は **disjoint な計測区間**。ログ定義も整合: `[ggpo:timing]` は save/saveState/checksum/load/step を別行出力（:1487-1491）／pre 計測1 は step 6249us と saveState 1354us／save 3866us を別記／approach §1・save-redesign §1.1 は step+save≈7.47ms＋他~0.9ms≈steady 8.4ms の加算モデル。
  - **正規化式（確定）**: per-phase probe の正規化 = **sum(phases)+idle == step（6.249ms/frame・judgment baseline）**（phases = EE dispatch／transfer(DMA,GIF,VIF)／GS／IOP flush／IOP RPC／idle・runtime.step 内・vblank 本体を bracket）。**save はこの式に含めない**；save は別正規化: save_amortized_per_frame == (saveFull_n×avg_full + saveDelta_n×avg_delta)/F（≈1.21-1.44ms/F・run/build 依存）。wall 恒等式: wall/F ≈ step + save + 他(~0.9ms) ≈ steady 8.4ms。→ 旧「sum(phases)+save+idle==6.249」は **誤り（save 二重計上）・superseded**。
  - **bound 縮小（transfer+GS+idle）**: probe log frame_prof cumulative: vifgif_ns=17,564,332,000 ＋ gscaller_ns=2,425,124,400 ÷ 22000 frames = **0.909ms/frame（whole-run avg・battle split 不可））** → transfer+GS+idle の下限を 0 から **~0.9ms/frame** へ縮小（idle≥0）；上限は ~1.9ms のまま（縮小には dispatch timing 計測要）。point estimate: dispatch+idle = 6.249 − iopFlush(~0.4-0.5) − RPC(0.0368・battle_ns 570.3ms/15500) − transfer+GS(0.909) ≈ **4.85ms/frame**（avg ベース・transfer+GS の battle 変動は未定量）。caveats: frame_prof は boot 含む・gVifGif/gGsCaller は hook overhead 含む・iopFlush avg_us=1 は整数 µs 量子化（0-2µs）。

- **残 bound 感度＋per-phase 分割優先順位（2026-12-18 後続4項目 task3・既存ログ／コードのみ・probe 実施／build／既定化なし）**:
  - **入力値（battle window=16495 frame 再計算・entry 5505（scene-trace enum=2＋`[online] battle entry frame=5505`）／loop end 22000・両 log 一致）**: dispatch battle 196,091,092（c1b1）／194,850,242（probe）→ **11.9K／11.8K per frame**（旧記録 12.7K/frame は分母 15500 基準・出典未検証＝桁は同じく 11-13K）。iopFlush battle 7,790,705（c1b1・avg_us=1）／7,724,342（probe・avg_us=0）→ **472／468 per frame**。RPC battle_ns 570,321,600 → **0.0346ms/F**。frame_prof vifgif 17,564,332,000＋gscaller 2,425,124,400 ÷22000（whole-run）→ **0.798＋0.110=0.909ms/F**（hook overhead 込・battle split 不可）。step baseline **6.249ms/F**（battle avg・post-C1・judgment・approach §1）。
  - **感度（dispatch+idle point estimate 4.83-4.85ms/F の移動量）**:
    - **iopFlush 整数 µs 量子化（支配・width 0.708ms/F）**: avg_us∈{0,1}（run 間）→ 真平均∈[0,1.5)µs → battle 貢献 **[0, 0.708]ms/F** → point estimate を最大 ∓0.7 移動。
    - **frame_prof boot 含有**: 0.909 は whole-run avg（boot 0-5505 込・cumulative counter に窓分割なし）→ battle-only が上回れば point estimate は dispatch+idle を過大（方向: 下振れ）。極端は上限 1.9 が覆う。
    - **battle split 不可**: frame_prof は **唯一** battle snapshot を持たない phase 量（dispatch hist／rpc／iopFlush は全て battle 値あり）→ 0.909 項の不確実性が point estimate に 1:1 伝播。
    - **小項**: RPC 0.035ms/F＝step の 0.55%（2 倍誤差でも ±0.035・無視可）。hook overhead 込 → 真 tgs≤0.909（point やや過大・未定量）。窓分母 15500 vs 16495（calls/frame ±6% → iopFlush bound ±0.04・量子化 width に比し無視）。
    - **range**: dispatch+idle ∈ **[3.61, 5.31]ms/F**（width 1.70・point 4.83）。**結論の堅牢性**: dispatch+idle の step シェア **[57.7%, 85.0%]** → 「dominant contributor」の ranking は全 range で成立・動くのは magnitude のみ。
  - **per-phase probe 初期分割優先順位（band width 順・挿入箇所は line 62 正典）**: **P1 = dispatch vs idle 分割**（最大 band width 1.70・両方 time 未計測・dispatch≥4.3 仮定が tgs+idle 上限 1.9 を支持 → dispatch timing は上限も同時縮小・挿入=vblank loop 本体 ps2_runtime.cpp:7799＋dispatchGuestBranch:1926・rdtsc batch）。**P2 = transfer+GS の battle split**（frame_prof counter に battle-entry snapshot 追加＝step-deep dispatch hist と同 pattern・0.909 項の boot 含有バイアス除去・新規 timing 不要で最安）。**P3 = iopFlush ns 分解**（量子化 [0,0.708] → ns・2 番目の width 項・絶対貢献は小）。**P4 = vifgif sub-split（DMA/GIF/VIF・hook 既存 ps2_vif1_interpreter.cpp:87,100,291,304＋ps2_memory.cpp:2196,2509,2536）＋GS read/write split**（bounded 項内の refinement・最下優先）。
  - **正規化（不変）**: sum(phases)+idle == step 6.249（save は別正規化 ≈1.21-1.44ms/F・wall=step+save+他≈8.4）。overhead budget <1-3%（rdtsc＋sub-step batch＋1/61 sampling・line 62）。**probe 実施／build／既定化はしない・ユーザー判断待ち**。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
