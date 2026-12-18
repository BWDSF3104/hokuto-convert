# ロールバック要件検証＋ゲームデータ配置整理の調査・設計（保留2件・実行検証はbuild3完了後）

**Status**: 進行中（B データ実経路確定: ゲームは data/hk_b.bin 読取・4副本 content 同一・削除/移動未実施；A1 測定には実装が先（周期 gating＋検出遅延注入 observer 未実装・判定 exe 照合済 canonical dc20313 gate RELEASE_OK）；A3 offline 集計完了（depth 7 優位 74.8%/doomed 92.9%・depth×step バースト .104 ~50ms が 16.67ms 超過・LAN/外部＋実 wall 時間は observer build 待ち）；A2 待ち；settings.ini [data] 実装待ち）
**Date**: 2026-12-15
**Backlog**: P2 GGPO残課題(1)(4)／保留項目関連
**Next Action**: A1 周期 checksum: 実装→測定（プロトコル事前固定済・rollback task A1 節「短 run 測定成立性精査」）；A2 mid-run save-load 待ち；A3: LAN/外部 depth＋実バースト wall は observer build（調査用）要・offline 集計は完了済；B 統合＋settings.ini [data] 実装（設計確認後・削除/移動は安全スクリプト経由）

## 意図 / 背景

ユーザー依頼（2026-12-15・並行作業2）: 保留2件の「調査・設計部分」を先に進める。実行検証（run/測定/build）は [nat] LTCG build3 完了後（build中のCPU競合回避）。調査・設計・記録のみ（本ターン build/run なし）。

- **A. ロールバック要件検証**: (1) 本番desync検出（対策候補＝数frameに1回のchecksum照合・約2.7ms/frameを10frameに1回なら平均約0.27ms/frame）→ 間隔推奨＋理由＋測定計画。(2) save範囲の完全性棚卸し（KI-42監査の続き）＋検証計画「save→数百frame→load→同一入力再実行→checksum一致」対戦複数局面。(3) rollback性能余裕＝深度別再実行時間の測定計画＋ノートPC級割り引き。(4) 外部環境: NAT＝ノートPC相手（実施時期ユーザー待ち）・実機コントローラはユーザータイミング待ち・**NAT仲介サーバ低額VPS推奨は不採用（繰り返さない）**。
- **B. ゲームデータ配置整理**: データパス解決実態の特定＋記録。一本化先・settings.iniデータパス項目（環境変数＞設定ファイル＞既定値）・データ不在時エラー表示・ノートPC持ち出し構成（exe＋DLL＋設定＋データ一式）の設計案。削除・移動は設計確認後・安全スクリプト経由（ゴミ箱行き）。配布パッケージ作成は対象外。

実装・既定挙動変更・削除/移動はいずれも測定結果／設計確認後のユーザー判断。

## 調査結果 / 変更内容

### A1. 本番 desync 検出（コード読解）

**結論: 純生産モード（checksum遅延化・全consumer OFF）では desync 検出ゼロ。乖離は対戦画面のズレ/stall としてのみ顕在化し、エラー・ログなし。**

証拠（コード読解・2026-12-15）:
- `ggpo_session.cpp:877-881`: `needChecksum = _synctestMode || ggpoDebugEnabled() || ggpoChecksumLogEnabled()`。純生産（いずれも未設定）→ hash skip・`*checksum=0`。
- `ggpo_session.cpp:866-876` コメント（確認済）: GGPOコアは normal（非synctest）モードで per-frame checksum を読まない・wire送信もしない。
- `sync.cpp:211`: `_callbacks.save_game_state(&state->buf, &state->cbuf, &state->checksum, state->frame)` — FrameInfoへ保存のみ。
- `backends/synctest.cpp:117-150`: **唯一のconsumer** — predicted-vs-actual検証（同一frame再実行・checksum比較・不一致で `RaiseSyncError`:143/146-148）。synctestモード専用。
- runner側consumerは全てenv-gated: `ggpoChecksumLogEnabled`（`PS2X_ONLINE_OBS_CHECKSUM=1`・cross-seat fingerprint `[ggpo:state-checksum]` log・KI-46修正でバッファ化＝per-frame cerr 880-950ms/frameを解消）／`ggpoDebugEnabled`／`_synctestMode`。
- 設計 `ggpo-rollback-design.md §7.6`（:273-275）: desync検出＝毎フレーム状態ハッシュlog＋ズレ報告・不一致時に入力列/状態を再現可能保存（`tests/rollback/` 回帰素材）。`§8.2:292`: 「状態ハッシュは診断・desync検出用途として定期送信を検討」（未実装）。

**現状の検出能力**:
- ローカルrollback収束（save/restore欠陥・非決定論）: synctestモード限定（predicted-vs-actual）。**本番では検証なし**。
- クロスシートdesync: `[ggpo:state-checksum]` fingerprint log（`PS2X_ONLINE_OBS_CHECKSUM=1`・診断用・per-frame・buffered）。**wire送信せず・クロスシート自動比較なし**。状態ハッシュ（§12.5）は現行EEのみ（ram/ctx/sched・IOP/GSレジスタ/DMA queue/host static/VUは除外 "treated as unmeasured"）。

**対策候補＝周期checksum照合の2層設計**:
- **Layer 1（ローカルrollback収束検証・in-process・wire不要）**: 毎Nフレーム save時rdram hashを計算・保存 → rollback再生後に再計算・比較 → 非収束rollback（save/restore欠陥・非決定論）を検出（synctest式検証を生産モードで再現）。
- **Layer 2（クロスシートdesync検出・wire交換またはlog比較要）**: 毎Nフレーム hash計算＋buffered log（OBS_CHECKSUM-styleの周期版）→ オフライン/クロスシート比較 → seat間乖離を検出。wire送信はプロトコル拡張（§8.2「定期送信を検討」・未実装）。

**推奨間隔: N=10フレーム**。理由:
- (a) **コスト**: hash ~2.7ms（rdram 32MB・op-level・追加76実測 checksum op 2760us）÷10＝**平均0.27ms/frame** ≈ headroom 3-4msの7-9%（収まる。現行steady推定~10-11ms → ~10.3-11.3ms）。
- (b) **検出遅延**: 10フレーム以内＝**167ms@60fps** ≈ GGPO予測上限 `GGPO_MAX_PREDICTION_FRAMES=8`（ggponet.h:34）をわずかに上回る → 破損状態が~1予測サイクル以内に検出（伝播を限定）。
- (c) **delta-save基準間隔と整合**: `kGgpoBaseInterval=10`（10フレーム毎 full snapshot・ggpo_session.cpp:833）→ hash照合がbase frameと整合（スケジューリング効率的・便宜的だが convenient）。
- トレードオフ: N大＝コスト減・検出遅延増（破損状態が長く伝播）。代替: N=5（0.54ms・83ms検出・高コスト）／N=20-30（0.14-0.09ms・333-500ms検出・低コスト）。

**測定計画（build3完了後実行・判定Release LTCG・結果を見てから既定変更）**:
- A/B: checksum OFF（現行生産）vs 周期 N=5/10/20/30/60。
- 計測: (1) step ms/frame 償却コスト（FRAME_TIMING/FRAME_HISTO）(2) 検出遅延（人工desync注入＝save側で subsystem field 1つ破損 → RaiseSyncError/fingerprint不一致までのフレーム数）(3) CPU overhead %（(4) 決定論非退行（checksum一致・drift 0・csync mode d）。
- 道具: csync_verify harness＋ObsChecksum。新observer要なら調査用build（dedicated出力＋manifest・判定build非混入）。
- 判断: N選定（コスト/検出遅延）。Layer 2（wire交換）は別設計（クロスシート検出が必須なら）。
- **実装と既定挙動変更は測定結果を見てから判断**（ユーザー条件）。

### A1. 短 run 測定成立性精査＋判定 exe 照合＋プロトコル事前固定（2026-12-17 深夜セッション3・静的解析のみ）

**問い**: 周期 checksum 未実装の現行 exe で「短 target run ですぐ測定」して何を測れるか（decision-brief 項目2）。

**結論: 周期 N=10 のコストは per-frame 実測の償却計算でしか得られない。周期版そのものの測定（真Overhead＋検出遅延）には observer 実装が要る。brief 項目2「短 run ですぐ測定」は不正確 → 訂正済。**

**方針状態（decision 整合）**: N=10＋高速 hash（xxHash64・32MB ~1-3ms → 償却 ~0.1-0.3ms/frame）は**採用済**（ユーザー 2026-12-16・decision `2026-12-16-periodic-checksum-n10-design.md`・裁定「方針採用済み」）。**実装ゲート＝性能改善検証（C1・P1a）後＋ユーザー判断**（decision 原文: スケジュール圧迫時は実装せず判断待ちとして報告）。本節の「実装要」は実装タイミングのゲートを意味する（採用可否ではない）。

#### 1. 現行実装の事実（コード証拠）

- `onSaveGameState`（ggpo_session.cpp:903）は **save 毎（毎フレーム）rdram hash を計算**: `needChecksum = _synctestMode || ggpoDebugEnabled() || ggpoChecksumLogEnabled()`（:964-965）。hash = `ggpoSessionRdramHash64`（word-based 4-lane FNV-1a・~3ms/32MB・:50-55）。
- **周期 N gating は未実装**: 現行コードは毎フレーム hash（needChecksum）または hash せず（純生産・*checksum=0）の二択。「N フレーム毎に hash」ロジックは存在しない。
- OBS_CHECKSUM=1 → per-frame `[ggpo:state-checksum]` fingerprint log（**buffered**・KI-46 修正: valve 256 appends・:993-1002・per-frame cerr 書き込み stall は解消済）。
- `_checksumTiming` accumulator → `[ggpo:timing]` checksum avg（**op level**・wall 非依存・:979・clean exit 時のみ flush・kill 時不flush）。
- **per-save hash コスト実測済**: checksum avg 2306-2415us（r3 n10・OBS_CHECKSUM mode）/ 2760us（追加76）= ~2.3-2.7ms/frame。

#### 2. 測れるもの / 測れないもの（切り分け）

- **今すぐ測れる（実装不要）**: 周期 N=10 の**償却コスト** = hash コスト / 10 = ~0.27ms/F。実測済 per-save hash コストから導出。gating overhead は ~0（毎フレーム modulo チェック1回）→ 償却計算 ≈ 真Overhead。**コスト見積りは完了済（run 不要）**。
- **今すぐ測れない（実装要）**:
  - **周期版そのものの真Overhead**（N 毎フレーム hash の実際の step ms/frame・FRAME_TIMING/FRAME_HISTO）→ 周期 gating observer 実装要。ただし gating overhead ~0 のためコスト見積りには償却計算で十分。
  - **検出遅延**（人工 desync 注入 → 検出までのフレーム数）→ 注入 observer 実装要（save 側で subsystem field 1 つ破損）。既存 env 無し。
  - **決定論非退行**（checksum 一致・drift 0・csync mode d）→ 周期 checksum 実装要（ON/OFF A/B）。
  - **Layer 1（ローカル rollback 収束検証）/ Layer 2（クロスシート乖離）** 機能そのもの → A1 実装未着手。
- **proxy（今すぐ可・ただし A1 と等価でない）**: 短 run＋OBS_CHECKSUM=1 → クロスシート fingerprint offline 比較で**自然**クロスシート乖離を観測。ただし自然乖離は intermittent（短 run で発生しない可能性）かつ注入ベース検出遅延ではなく発現率を測る → proxy であり A1 測定ではない。

#### 3. 判定 exe 照合（build3 記録 vs 現行 dc20313 基準 exe）

- **判定 exe = 現行 canonical Release LTCG**（`scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`・60,109,824B @ 2026-12-17 01:30:43・sidecar manifest `9ff51d83c231084f`・flagcheck PASS・**gate RELEASE_OK**（check_run_exe 実行確認）・remdelta_r2_release_build 構築・vendor dc20313）。
- **natfix build3（`natfix_ltcg_build3`・exe 60,079,104B @ 12-15 19:43・dedicated BuildDir `PS2Recomp_unified_release_ltcg_natfix`）は判定 exe でない**: [nat] 設定 no-op 検証用の旧 dedicated build・#2a/C1/dc20313  より前。
- 「build3 後」前提（build 中の CPU 競合回避）は**充足済**（build3 は 12-15 完了）。ただし A1 測定に使う exe は **現行 canonical 判定 exe（dc20313）** で natfix build3 ではない。

#### 4. プロトコル事前固定（A1 実装後・条件付き・今回は実行しない）

- **arm 構成**: checksum OFF（現行生産）vs 周期 N=10（推奨）＋ optionally N=5/20/30/60（N 選定用）。同一 exe（dc20313 canonical）で A/B。
- **target frame**: **<13000**（stall 帯 13000-15700 未満）→ stall 帯より前に完走 → timing flush → counter 取得可。battle entry ~5505-6501 → battle 窓 ~6500 frame（十分）。**target=12000 推奨**。
- **反復数**: コスト A/B n=3/arm（hash op コストは安定・variance 小）。決定論非退行 n=2/arm（checksum 一致・drift 0）。検出遅延（注入実装時）n=2/arm。
- **判定基準**:
  - **コスト上限**: 周期 N=10 step overhead ≤0.30ms/F（実測 hash 2.7ms/10=0.27＋gating margin）。FRAME_TIMING 実測 ≤ 設計見積り 0.27ms/F ±30% ならコスト合格。
  - **検出遅延の扱い**: 注入 observer 実装なら検出までのフレーム数を報告（期待 ≤N=10 frame=167ms）；未実装なら「未計測（実装依存」と明記。
  - **決定論非退行**: checksum ON/OFF 一致・drift 0・csync mode d PASS。
- **H4 イベント書き込み汚染の分離**: (a) target <13000（stall 帯未満 → oscillation 無し → H4 wall stall 無し）(b) **op-level counter（FRAME_TIMING/[ggpo:timing]）は H4 非依存**（op 時間を測り wall ではない）(c) OBS_CHECKSUM log は buffered（KI-46 修正）→ checksum log の per-frame cerr stall は解消。残る H4 源（rc4/cu/rollback イベント行・unbuffered）は target <13000 で回避。
- **道具**: csync_verify harness＋ObsChecksum。新 observer 要なら調査用 build（dedicated 出力＋manifest・判定 build 非混入）。
- **判断**: N 選定（コスト/検出遅延）。Layer 2（wire 交換）は別設計。**実装と既定挙動変更は測定結果を見てから判断**（ユーザー条件・変更なし）。

#### 5. brief 項目2 の訂正

- 旧: 「推奨は短 target run（~13000 frame 未満）で今すぐ A/B 測定に着手」→ **不正確**。
- 訂正: **A1 周期 checksum の測定にはまず実装が要る**（周期 gating＋検出遅延注入 observer）。今すぐ可能なものは実測済 per-save コストからの償却コスト見積りの再確認のみ（完了済・run 不要）。短 run（<13000・stall 非到達）の価値は: A1 実装後の信頼できる counter 取得（stall 帯より前に完走 → timing flush）と、**A2（mid-run save-load）／A3（depth 分布）** の測定（周期 checksum 実装不要・既存ログ/exe で測れる）。

### A2. save範囲の完全性棚卸し（KI-42監査の続き）

**棚卸し（`saveStateRemainder` ps2_runtime.cpp:6054-6152＋saveState/saveStateDelta＋設計§12.1）**:

| 状態モジュール | save/load | 証拠 |
|---|---|---|
| rdram 32MB | ✓（delta dirty-page・base毎10frame） | saveState/saveStateDelta・ggpo_session.cpp:836-859 |
| scratchpad / iopRam / gsVram | ✓ | ps2_runtime.cpp:6058-6060 |
| GSレジスタ / vif0 / vif1 / dma[0..9] | ✓ | :6062-6068 |
| eeTimers[0..3] / TLB / ioRegisters | ✓ | :6070-6092 |
| VU0/VU1 code+data / codeRegions | ✓ | :6093-6109 |
| rng / cpu context | ✓ | :6111-6112 |
| guestHeap（base/end/limit/blocks/asyncCallbackStack） | ✓ | :6114-6130 |
| transient state（D3） | ✓ | captureTransientState :6133 |
| RPC / SIF / audio stub host状態 | ✓（P2-b stage1） | :6136-6138 |
| VU0/VU1 interpreter状態 | ✓（P2-b stage2） | :6141-6142 |
| IOP subsystem全状態 | ✓（P2-b stage3） | :6145-6146 |
| EE scheduler状態 | ✓ | :6148-6151 |
| **MC host状態**（g_mcCommandPending/LastCmd/LastResult/Files/Ports） | **✗ 未カバー** | KI-40・§12.8 |
| host stub dlmalloc metadata | ✗（設計どおり） | §12.1（guest可視heap保存・host割当非保存・bounded leak許容） |
| non-game state（renderer/texture LUT/音声データ/GS rasterピクセル/UI） | ✗（設計どおり） | §12.1/§5.3 |

**MC host状態（KI-40）— 解決済（§12.8 設計決定 2026-12-09）**: rollback範囲を「対戦開始〜終了」に限定（GGPO session窓＝battle scene `0x30bfc1` enum=2）。MCアクセスは窓外（boot/attract/キャラ選択）のみ＝実測9runで vblank1100以降 `[MC]` 行ゼロ → 窓内rollbackはMC操作を跨がない → **オンライン（session）rollbackにMC gap由来乖離なし**。**MC save coverage拡張はオンラインの前提条件でない**（backlog項目廃止）。残留: 未観測コンテンツ（未踏キャラ/ステージ/イベント）は差異の可能性 → desync検出（§7.6）で捕捉。**対戦中MCアクセス確認時のみ → MC coverage拡張（P2-b類major）へ戻りユーザー判断**。

**backlog stale是正（本作業内）**: P2-GGPO (4)「KI-40 MC host状態 save coverage（別.major）」は §12.8（2026-12-09）で前提項目廃止済みだが backlogに残存 → 「廃止（§12.8・オンライン前提でなく）・対戦中MCアクセス確認時のみ条件復活」へ是正済。

**検証計画（ユーザー指定形式・build3完了後実行）**:
- 「save → 数百frame進める → load → 同じ入力で再実行 → checksum一致」を対戦の複数局面で。
- 局面: 複数battle窓（異なるキャラ/ステージ/技セット）＋キャラ選択＋rematch（新規session）。
- 各局面: battle開始（frame N）でsave → N+300（数百frame）run → loadState(N) → 同一入力で N+300 再run → 状態ハッシュ/checksum比較（**一致＋drift 0 必須**）。
- 道具: 既存 saveState/loadState API＋`r011_state_hash_compare.py`＋csync harness。D3形式（mid-run・§13.2要件・P2-bでD3解消済）。
- カバー: 全状態モジュールの復元正しさ（特にP2-bサブシステム: RPC/SIF/audio/VU/IOP/scheduler）。
- MC gap: session窓内MCアクセス無を Verification（§12.8前提）。対戦中MCアクセス出現 → MC coverage拡張フラグ（ユーザー判断）。
- ゲート: 全局面 checksum一致＋drift 0。

### A3. rollback性能余裕 測定計画（ノートPC級割り引き）

**現状（コード読解＋既存実測）**:
- rollback幅 ≈ transport frames − frame delay。`frame delay=2`（§12.4・ユーザー決定2026-12-09・local player毎）。予測上限 `GGPO_MAX_PREDICTION_FRAMES=8`（ggponet.h:34）。
- retention window ~[cur-10, cur]（ggpo_session.cpp:101/1024・rollback targetは~10frame以内）delta chain [B-N, cur] < 2N=20。
- **既存計装**: `[ggpo:rollback]`（seat/loaded frame/depth・`PS2X_ONLINE_INPUT_LOG` gate・ggpo_session.cpp:1041-1049・item1 2026-12-14 rollback-depth baseline）＋save/checksum timing（:891-892）＋FRAME_HISTO/FRAME_TIMING。
- 再実行機構: `onAdvanceFrame` がrollback中に正確1フレームを再シミュレート（ggpo_session.cpp:1154-1155・ggponet.h synchronize_input→step→ggpo_advance_frame）。**step API未実装**（§13.2）→ rollback再実行はadvance_frame callback経由のframe逐次。
- .104 baseline: online steady（遅延化前）12.6-13.8ms/frame（step 5-8＋save 2.1＋checksum 2.7＋sync）。item2遅延化後**現行推定~10-11ms/frame**（end-to-end未計測）。item1 single heavy面 5-8.3ms。

**再実行バーストモデル**: rollbackイベントで`depth`フレームを同期再シミュレート（現フレームのwall budget内）→ **バースト＝depth×step（再実行1フレーム成本・実測要）**。バースト＞16.67ms → そのフレームstall（presentation遅延・格闘ゲームの hitch）。

**測定計画（build3完了後実行・判定Release LTCG）**:
1. **深度分布**: ネットワーク条件別 `[ggpo:rollback]` depth — loopback（RTT~0→depth最小）／LAN（RTT~1-5ms→depth小）／外部・ノートPC（RTT~30-100ms→depth~4-6）。60Hz・RTT100ms≈6 transport frames → rollback幅≈6−2＝4フレーム（上限8内）。
2. **再実行時間**: rollbackイベント毎＝depth×step（advance_frame累積時間を計測・既存timingか調査用build observer）。depth 1-8 × step 5-8ms（.104）→ バースト 5-64ms。
3. **rollbackイベント頻度**: events/sec（予測誤り/late inputと相関）。
4. **ノートPC割り引き**: ノートPCシングルコア＝.104の2x遅（仮定・perf-investigation item4）→ バースト_laptop＝2×depth×step.104。**ノートPC 60fps維持 ⟺ .104 per-frame CPU側 ≤ ~8.3ms**（2x ≤ 16.67ms）。
5. **余裕評価**: バーストが予算内か？ depth=4・step_laptop=16ms → バースト64ms ＞ 16.67ms → **rollback中 stall リスク**。→ step削減（P1 save最適化等）がノートPCでのrollback平滑性の鍵。必要削減量を定量化（perf-investigation item4: 遅延化後 ~17-24%削減必要・rollbackバーストはその検証項目）。
- **perf-investigation item2との整合**: item2＝online内訳分解（CPU/GPU split＋step分解＋baseline検証・critical path）。A3＝rollback固有の depth×再実行測定（item2の補完・既存 `[ggpo:rollback]`＋timing流用）。deep分解（step内部）は調査用build（dedicated出力＋manifest・判定build非混入）要。
- 道具: 既存 `[ggpo:rollback]` depth計装＋save/checksum timing＋FRAME_HISTO。advance_frame累積時間/再実行バーストのobserverは調査用build（dedicated出力＋manifest）。
- **速度改善は必須**（外部テスト相手＝ノートPC・ユーザー確認済）。本測定で「rollbackバーストをノートPC 60fps予算に収めるためのstep削減量」を定量化する。

### A3. offline 集計結果（2026-12-17 深夜セッション3・既存ログのみ・新規 run なし）

**データソース**: scratch/*_err.log 348 本を解析（clean/[ggpo:timing] 有: 310・doomed-killed/timing 無: 38）。rollback 行 = `[ggpo:rollback] seat=N loaded=L lastSaved=S depth=D`（per-event cerr・kill 後でも生存）。脚本: `docs/ai/tmp/a3_rollback_depth_aggregate.py`（read-only・gitignored・throwaway）。

**depth 分布（件数・最大・深度別頻度）**:
- 全体: **10,265 events・max depth 8・mean 5.89**。深度別頻度: depth1 10.8% / depth2 3.9% / depth3 2.9% / depth4 2.6% / depth5 2.4% / depth6 2.6% / **depth7 74.8%** / depth8 0.0%（1 event のみ）。
- **clean run（正常完走）**: 3,351 events・max 7・mean 4.20。depth1 28.2% / depth2 9.3% / depth3 7.1% / depth4 6.1% / depth5 5.9% / depth6 5.9% / depth7 37.5% — 比較的に分散。
- **doomed/killed run（timing 未 flush）**: 6,914 events・max 8・mean 6.71。**depth7 92.9%**（oscillation → 深い rollback が 7 で飽和）/ depth1 2.3% / その他 ≤1.3%。
- **depth 7 優位**（全体 74.8%・doomed 92.9%）= 実質上限（GGPO_MAX_PREDICTION_FRAMES=8 → depth 最大 7-8）。oscillation（doomed）では rollback が一貫して depth 7 に到達。

**.104 実測 step（[ggpo:timing] step avg・clean logs）**:
- 有効 261 本（退化 avg=0 49 本除外）。**median 7.12 ms**（p25 6.06 / p75 9.19 ms）。mean 14.55 ms は stall outlier（max 192ms・H4 書き込み stall）で歪め → **median を代表値**として採用。
- 既存 baseline「step 5-8ms（.104）」及び n30_off 実測 8.57ms と整合。
- **ノートPC 2x 割り引き: 14.25 ms**（仮定: ノートPC シングルコア＝.104 の 2x 遅・perf-investigation item4）。

**depth×step 再実行バースト見積り（代表 step=median 7.12ms）**:
- depth 1: .104 7.1ms / laptop 14.2ms（両方 <16.67ms・hitch なし）。
- depth 2: .104 14.2ms / **laptop 28.5ms（hitch）**。
- depth 4: **.104 28.5ms（hitch）** / laptop 57.0ms。
- depth 6: .104 42.8ms（hitch） / laptop 85.5ms。
- **depth 7（支配的）: .104 49.9ms（hitch） / laptop 99.8ms**。
- depth 8: .104 57.0ms（hitch） / laptop 114.0ms。

**主要発見**:
- **depth 7 バーストは .104 で既に 16.67ms frame budget を超過（~50ms）** → .104 上でも hitch（presentation 遅延）。ノートPC（~100ms）は深刻。
- .104 で hitch を回避できるのは depth ≤2 のみ；ノートPC は depth 1 のみ。**支配的な depth 7（doomed 92.9%）は必然的に hitch を生む** → A3 測定計画の懸念（「depth=4・ノートPC → バースト 64ms > 16.67ms stall リスク」）を裏付け・強化。
- **step 削減がノートPC 60fps 予算への rollback バースト収まりの鍵**（既存結論・今回定量化: depth 7・ノートPC バースト ~100ms → 16.67ms に収めるには step ≤2.4ms（16.67/7）または depth 削減）。

**未確認（ログ不足で言えない範囲・明記）**:
- **LAN/外部の rollback depth 分布**: 既存ログは全て loopback（127.0.0.1）。LAN（RTT 1-5ms）／外部ノートPC（RTT 30-100ms）の rollback 行なし → ネットワーク条件別 depth 比較不能（A3 測定計画 item1 の LAN/外部 arm は未計測）。
- **再実行バーストの実 wall 時間**: advance_frame 累積時間 observer 未実装（調査用 build 要）。depth×step は**モデル見積り**であり実測ではない。
- **バースト内の save/checksum 費用**: 再実行フレームも save 毎に onSaveGameState を呼ぶ（save 2.1ms 級・checksum は生産モードで deferred skip）→ 実バーストは depth×step より大きい可能性（モデルは step のみ・保守的＝過小推定）。
- **rollback イベント頻度（events/sec）**: 今回未集計（A3 測定計画 item3・任意）。

**判定**: depth 7 優位＋バースト budget 超過 → ノートPC での rollback 平滑化には step 削減（P1 save 最適化等）または depth 限定が要る。必要削減量の定量化: depth 7・ノートPC を 16.67ms 内に → step ≤2.4ms（.104 現行 7.12ms → ~66% 削減必要）または depth ≤1（非現実的）。**速度改善は必須**（既存結論・維持）。

### B. ゲームデータ配置整理（実態特定＋設計案）

**実態（コード読解＋実測・2026-12-15）**:

パス解決の実態（runner）:
- **ELF＝argv[1]**（`main.cpp:171-190 getExecutablePath`: argv[1]非空→使用 "Using argv boot path"。 else compile-time `PS2X_DEFAULT_BOOT_ELF`。 else throw）。launcherがELF渡す（`Settings.elf` 既定 `scratch/extracted/SLPM_666.60`・launcher.ini永続・`launcher_win32.h:80`）。
- **hostRoot＝cdRoot＝ELF親ディレクトリ**（`configureIoPathsFromElf` ps2_runtime.cpp:1511-1528: elfDirectory＝elfPath.parent_path()・hostRoot＝cdRoot＝elfDirectory・mcRoot＝elfDirectory/"mc0"）。**無条件上書き**（:1520-1525）。
- **hostRoot/cdRoot/mcRoot の環境変数/設定上書きなし**（`setIoPaths`は非空hostRootを温存するが `configureIoPathsFromElf`は常にelfDirectoryから設定 → データルートは厳密にELFパス由来）。**settings.iniにデータパス項目なし**（33keys: session/charselect/nat/input/display/graphics・[data]なし）。
- **guestデータ読取り→VFS**: `PS2Vfs::resolveHostPath`（ps2_vfs.cpp:285-310）— guest path device（Host/Cdrom/MemoryCard）→ base＝hostRoot/cdRoot/mcRoot。`PS2IopHostAdapter::translateGuestPath`（ps2_iop_host.cpp:309-314）が `PS2VfsMounts{hostRoot, cdRoot, mcRoot}` 使用。debug panel "Host root" 表示（ps2_debug_panel.cpp:1768）。
- よって: ELF `scratch/extracted/SLPM_666.60` → hostRoot＝cdRoot＝`scratch/extracted/`・ゲームデータ（hk_b.bin/hk_i.idx/data/icon/modules）はhostRoot相対で解決。mcRoot＝`scratch/extracted/mc0`（空）。

データ重複の実測（**4副本・2ではない**）:
- `scratch/extracted/hk_b.bin`（611,346,432 B・2026-11-27 02:34）
- `scratch/extracted/data/hk_b.bin`（611,346,432 B・2026-11-26 02:50）
- `scratch/dist/hokuto_online_20261211/hk_b.bin`（611,346,432 B・2026-11-27 02:34）
- `scratch/dist/hokuto_online_20261211/data/hk_b.bin`（611,346,432 B・2026-11-26 02:50）
- **合計 4×583MB ≈ 2.33GB**（ユーザーの「2箇所 ~1.17GB」は scratch/extracted のみ参照か。dist/は2026-12-11配布パッケージ試みのコピー）。
- hk_i.idx: `extracted/data_hk_i.idx`（root・6688 B）＋`extracted/data/hk_i.idx`（6688 B）。mc0/mc1空。
- **実経路確定（2026-12-16・item 6 read-only 検証・旧「未解決」を解消）**: **ゲームが読むのは `scratch/extracted/data/hk_b.bin`（data/ 副本）で、root 副本ではない**。証拠: ① **guest CD 検索ログ `\DATA\HK_B.BIN;1`**（run7 seat2 out.log:92-101 `[sceCdSearchFile] path="\DATA\HK_B.BIN;1" lsn=0x10008a size=0x24706800`）→ CDVD は cdRoot 相対解決（hostRoot＝cdRoot＝`scratch/extracted/`・line 114/117）→ `\DATA\HK_B.BIN` → `scratch/extracted/data/hk_b.bin`。② **run6 実測 atime**: `scratch/extracted/data/hk_b.bin` atime 2026-12-16 03:11:59（読取中）vs root `scratch/extracted/hk_b.bin` atime 12/14（非読取）。→ **root 副本はゲーム非読取**（旧版/backup・実経路ではない）。
- **content 同一性（SHA256・2026-12-16・item 6 read-only）**: 4 副本すべて **完全同一** `6167862D716226934B72DFA8DB8D59EC31864DFFAB8E45192861D41A5B9183CD`（各 611,346,432 B）。mtime 相異（root 11/27 02:34 vs data/ 11/26 02:50）はコピー時刻の差のみで **content 差ではない**。→ **dup 整理は content 安全**（data/hk_b.bin を残し他副本を削除しても内容不変・実経路は data/ のためroot 副本は削除候補）。ただし user 指示（item 6 read-only）により **削除・移動は行わない**（削除は設計確認後＋安全スクリプト kilo-safe-remove・ゴミ箱行き・line 130 推奨通り）。

**設計案（実装は設計確認後・削除/移動は安全スクリプト経由・ゴミ箱行き）**:

1. **一本化先**: `scratch/extracted/` を単一データルートに統一（ELF＋ゲームデータ同居・hostRoot自動導出）。冗長副本（`extracted/data/hk_b.bin`・`dist/` ツリー一式）は**実経路検証後に削除**（kilo-safe-remove・ゴミ箱行き）。dist/は配布パッケージ試み（配布パッケージ作成は対象外）→ dist/ツリーの処遇は別途確認。**推奨: まず runtime tracing（VFS log）で実経路guest pathを特定 → 実使用副本のみ残し、他を削除**。理由: root vs data/ 未解決のまま機械的に消すと、ゲームが実際に読む副本を消すリスク。

2. **settings.iniデータパス項目（環境変数＞設定ファイル＞既定値）**:
   - `[data]` セクション追加: `host_root` / `cd_root` / `mc_root`（ELFはargv/launcherのまま＝コマンドライン最優先）。
   - 優先順位: **env（`PS2X_DATA_ROOT`/`PS2X_CD_ROOT`/`PS2X_MC_ROOT`）＞ settings.ini [data] ＞ 既定（ELFディレクトリ導出）**。
   - 実装（確認後）: main.cpp LoadSettings()後 [data]＋envを読込 → `setIoPaths`でIoPaths上書き（現状hostRootはELF由来厳密 → 上書き経路追加要。configureIoPathsFromElf後の明示的override）。
   - 相対パス解決: [data]パスはproject root（CWD）基準か settings.ini位置基準か（設計判断要）。

3. **データ不在時エラー表示**:
   - 現状: ELF不在 → loadELF失敗 "Failed to open ELF file"（cerr・main.cpp:304）。ゲームデータ（hk_b.bin等）不在 → runtimeでguest読取り失敗（VFS open失敗 → guestエラー/hang・**明確な事前警告なし**）。
   - 設計: **起動時検証** — パス解決後・boot前に必須データファイル（ELF・hk_b.bin・hk_i.idx）の存在確認 → 不在時、明確なエラー（期待パス＋不足ファイル＋対処）を出してboot前に終了。runtime hangを回避。
   - 実装（確認後）: main.cpp configureIoPathsFromElf後・loadELF/run前。

4. **ノートPC持ち出し構成（exe＋DLL＋設定＋データ一式）**:
   ```
   hokuto_portable/
     ps2EntryRunner.exe        (Release LTCG判定exe)
     pcsx2gs.dll               (scratch/build/pcsx2gs/Release/・GPU GS必須・CPU GS禁止 2026-12-11決定)
     settings.ini              ([data]相対パスまたはELFディレクトリ導出)
     data/
       SLPM_666.60             (ELF)
       hk_b.bin                (583MB・実使用副本)
       hk_i.idx / data_hk_i.idx
       icon/ modules/ SYSTEM.CNF
       mc0/                    (空・メモリーカード)
   ```
   - **ELFディレクトリ導出がそのまま機能**: ELF＋データを data/ に同居・`argv=data/SLPM_666.60` 渡し → hostRoot＝cdRoot＝data/・データはdata/相対で解決。settings.ini [data]不要（明示するなら追加可）。
   - mc0/mc1: 空（メモリーカード）・portable一式に空mc0/を含める（またはrunnerが生成）。
   - **サイズ**: hk_b.bin 583MB → portable一式 ~600MB+（データはゲームデータ・著作権境界・repo/配布物に同梱しない・ユーザーローカル提供・**ユーザー自身のノートPC用途で配布パッケージではない**）。
   - コントローラマップ: runner_config/controller_map.ini（任意）。

**対象外（ユーザー確認済）**: 配布パッケージ作成。削除/移動（設計確認後・安全スクリプト経由）。NAT外部接続テスト（相手＝ノートPC・タイミングユーザー待ち）。**NAT仲介サーバ低額VPS推奨は不採用（繰り返さない）**。

## Verification

（調査・設計のみ・本ターン build/run なし＝build3とのCPU競合回避。実行検証［A1周期checksum A/B・A2 mid-run save-load・A3 rollback深度測定・B データ実経路特定→統合＋settings.ini [data]実装］は build3完了後＋設計確認後。）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）

## 消費メモリ削減の内訳実測準備（2026-12-19・計測手順のみ・採用/却下はしない）

**目的**: 削減量（resident/entry）と性能影響（ms/frame）を並列で表にする。既存の「entry 減は resident に現れず」（§1.2 注記・N=60 ON 2.28GB vs OFF 2.25GB）を分解するため、entry size 減と resident 減を別計測する。

**計測手順（config 毎・clean run・sample ≥2・.104 直列）**:
1. **resident**: runner process の private bytes/WS を run 中 N 秒間隔＋run end で記録。
2. **ring/delta size**: delta entry size × live slot count（REMAINDER_PROF 転用・entry 7.057MB → e-1+e-2+f-1 後 ~2.5-3.5MB 試算を検証）。
3. **性能影響**: step/save ms/frame（SAVE_PROFILE/probe 分解・同一条件 run の (1)(2) と併記）。
4. **config**: base／remainder delta N=10／f-1 ON／e-1（実装後）／組合せ。
5. 並列表（config × resident/entry/性能）完成後のみ採用/却下をユーザー判断（今回は手順まで）。

**Note**: f-1/e-1 は実装判断待ちのため、実装前の config（base/N=10）のみ計測可能。実装後 config は実装承認＋build 後。
