# 素のパフォーマンス調査（シングル uncapped 実測／内訳分解／再コンパイルコード質／ノートPC級目標）

**Status**: 進行中（deep decomposition 完了: run7 step 内訳＋run8b dirty A/B 測定・C2 却下/C3 却下。C1 完了: probe→決定論ゲート PASS（Build 2 flush 機構 mask=31・flip ゲート全3本＋cross-run 16496/16496 完全一致）→性能 A/B wall 0.95±0.16ms/F→既定 ON adopted（decisions/2026-12-16-c1-adoption-default-on.md）。P1a drift 0 検証 PASS（adoption 条件3・2026-12-16）。不足分 ~0.35ms は task 2026-12-16-perf-shortfall-candidates で追尾）
**Date**: 2026-12-15
**Next Action**: 不足分候補は task 2026-12-16-perf-shortfall-candidates へ移管（ユーザー判断待ち: 既定化／候補実装順序）。NAT 外部接続: 今夜テストはキャンセル済・接続方式決定済（ホールパンチ STUN＋MQTT RoomId 交換・UPnP はフォールバックのみ・backlog(3)）・実装はゲート待ち（時期ユーザー判断）。本タスクの C1/C2/C3/C4 処遇は記録済（C1 adopted/C2 却下/C3 却下/C4 低優先）

## 意図 / 背景

ユーザーが5項目計画の後に「そもそものパフォーマンス調査」を依頼（2026-12-15）。背景・理想: 現在の対戦中 steady は ~12.6-13.8ms/frame（72-79fps 級）で60fps予算内。内訳 step ~5-8ms／save ~2.1ms／checksum ~2.7ms（checksum は遅延化で ~0 に削減済・item2 検証 bbcc266 → 現行推定 ~10-11ms/frame・**item2 v3 実測で解消: end-to-end steady ~9.6ms/frame・以下「item2 測定結果」参照**）。**ユーザー意向（2026-12-15 補足で確定）: 実質目標 = ノートPC級のシングルコア性能でも 60fps 維持**。NAT 外部接続テストの相手 = ノートPC（速度改善が必須）。.104 計測の余裕率から不足分を定量化＋必要削減量と候補を優先順位付きで提示。外部テスト実施時期はユーザーのタイミング待ち。

原則: **まず調査と測定まで。大きな最適化の実装は結果を見てから判断。** 小さく安全な改善は実施してよいが、決定論（checksum 一致・drift 0）を壊さないことを確認。

**条件（ユーザー 2026-12-15）**:
- 変更前に現状態をコミット保全、対象ファイルだけ明示ステージ、変更対象の差分が必要分のみで正しいことを確認。
- commit と push 同時、**ソースを絶対に含める**。除外はゲームデータ（ISO・抽出アセット等）とビルド生成物のみ。
- Strata 停止しない。使用中ツリーへのテスト生成しない（docs/ai tmp・scratch のみ）。
- 判定は Release LTCG、dev exe 性能比較禁止。run は判定に必要な長さだけ。
- 対象外: 実機コントローラ対戦確認、配布パッケージ、`HokutoConvert - コピー`（~35GB）削除、NAT 外部接続テスト。
- **ビルド分離（補足 07:01）**: 調査・計測用ビルドは** dedicated 出力先（別フォルダ・別 slug）**。Release LTCG 判定用 exe・既存の正常ビルド成果物を上書き・置換しない。計測用変更（observer・env gate・実験的最適化）は**判定用ビルドへ混入させない**。採用決定した変更のみ検証 PASS のうえで通常経路へ入れる。判定用と調査用のどれかを記録し **manifest に対応付けて区別**。
- 測定 run は**競合しないタイミング**（local ps2EntryRunner.exe 同時1本・item2 検証 run と直列化）。待ち時間は読み取り中心の準備のみ。

## 調査結果 / 変更内容

### 準備（読み取り中心・2026-12-15）: 測定方式確認（grep/code 読み・変更なし）

**GS backend 現況（重要・旧 baseline 部分的 stale）**: 現行既定は **GPU pcsx2gs**（`initializeRasterBackend`: GPU pcsx2gs default / CPU only explicit / GPU 失敗時 fatal・launcher_win32.cpp:245-246 が PS2X_GS_BACKEND=pcsx2＋PS2X_GS_AUTHORITATIVE=1 設定）。pcsx2gs は別 DLL 成果物（`scratch/build/pcsx2gs/Release/pcsx2gs.dll`）。`docs/ai/reference/ps2-performance-baseline.md`（2026-11-28〜）は旧 FPS 線（CPU GS raster 時代・diag82-101・旧 scratch/vendor ツリー）→ CPU raster 記述は stale だが、手法（env variant・窓別 `ps2_perf_window_report`・perf/gsstats 解析）は生存。

**item1 シングル uncapped**: host frame limit の lever = `PS2X_HOST_TARGET_FPS`（ps2_runtime.cpp:1189-1195・**未設定なら無制限**＝uncapped host 可达・launcher は fpsLimit から設定 launcher_win32.cpp:242）。guest 側 VBlank pacing = `kVBlankPeriod=16667us`（EeScheduler.cpp:359・scheduler・uncapped で guest pacing も外すかの設計は測定時に確定）。**シングル = GGPO なし** → save/checksum 無し（GGPO rollback 専用・ggpo_session.cpp）。測定 = シングル uncapped を走らせ、対戦・同期込みの数値と**分けて**記録。条件（build・区間・env・観測有無）明記、観測は対象を汚染しない（env-gated or 終端一括 flush・KI-46 checksum/SeatLog バッファ化と同.pattern）。

**item2 内訳分解**: step の分解（guest 実行／GS 描画／IOP／スケジューラ overhead／save/checksum）。既存計装（env-gated・**判定 exe で使用可・新 build 不要**）: `PS2X_FRAME_HISTO`（frame histogram・main.cpp:1487）、`PS2X_GS_STATS`（gs_cpu_backend.cpp:37・**CPU backend 経路**・GPU pcsx2gs 側の計測は別確認）、save/checksum timing（ggpo_session.cpp:891-892・GGPO オンライン専用・シングルでは無効）。step の guest/IOP/scheduler 分解は新 observer が必要になる可能性 → **調査用 build（分離出力＋manifest）** 要・判定 build 混入禁止。

**item3 再コンパイルコード質**: generated code（`ps2_recompiled_functions_part_*.cpp`）＋ dispatch 機構の**読み取り検査**（build 不要）。baseline §3.4 手掛かり: `kGuestDispatchCycles=8`（8 guest cycle ごとに scheduler checkpoint 要求）、`dispatchGuestBranch`（未登録 target→dormant）、IOP は EE thread で batch 駆動（`kIopBatchEeCycles=2048`）→ IOP RPC 混入で EE thread 延伸。関数単位呼び出し overhead／メモリアクセスチェック／不要同期・待ちが検査対象。

**item4 ノートPC級目標**: 分析（item1/2 結果使用）。予備見積り: .104 steady 12.6-13.8ms vs 60fps 予算 16.67ms（headroom ~3-4ms・すでに予算近傍）。シングルコア半分（2x 遅）→ CPU 側作業 25.2-27.6ms（~36-40fps）→ **60fps 維持不可**。~35-40%+ 削減が必要。注意: GPU GS（pcsx2gs）は GPU bound → CPU シングルコア半減は主に guest 実行/IOP/scheduler/save/checksum（CPU 側）に影響、GS 描画影響は小（分解要）。正確な数値と優先順位付き候補は item1/2 測定後。

**判定用 vs 調査用 build の分離（補足遵守）**:
- 判定用 build: Release LTCG（`tools/build/vs_main_release_ltcg.ps1` → `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`）。現行 `chkdefer_release_build` がこれを生成中（item2 検証・上書き禁止）。
- 調査用 build: dedicated 出力先（別 slug/build dir）＋ manifest で区別。**現時点では不要**（計測は判定 exe＋既存 env gate・読み取り中心で可）；新 observer/計装/実験最適化が必要になったら調査用 build（分離）＋ manifest 記録。
- manifest 機構は特定済（準備・2026-12-15）: `tools/build/source_manifest.py`（build 後実行・exe が必要）が (a) exe 隣 sidecar `<exeDir>/ps2EntryRunner.manifest.json`（run gate が読取）＋ (b) repo copy `build-manifests/<slug>.json`（hash のみ・commit 安全）を出力。記録内容: git branch/HEAD/dirty+diff hash、generated aggregate sha256、third_party aggregate sha256、ELF sha256、build config（flags/PS2X options・CMakeCache）、機械的 flag チェック（/GL /LTCG arch:AVX2 fp:fast）、exe sha256/size/mtime。`tools/build/verified_release_exes.json`＝検証済み release exe allowlist（pre-manifest exe エントリ・現行は .114 製 Release LTCG 1 件のみ・sha256 0CDFD063…／size 59958272・local copy scratch/b114_exe/）。`tools/build/compare_manifests.py`＝manifest 比較。**判定用 vs 調査用の区別**: 判定＝Release LTCG（`vs_main_release_ltcg.ps1` → `PS2Recomp_unified_release_ltcg` ツリー）＋その slug manifest／調査＝dedicated slug＋dedicated 出力ツリー＋自 manifest。slug・出力ディレクトリ・manifest（flags＋exe hash）で判別可能にする。`build-manifests/` ディレクトリは未生成（source_manifest.py 初回実行で作成・exe 隣 sidecar も build 時生成）。run header は `tools/run/run_log_header.ps1`。

**測定場所**: **.104 local Release LTCG 確定（ユーザー決定 2026-12-15・受領 07:59 UTC）**。理由: 既存 steady 基準（12.6-13.8ms/frame・.104 local 実測）と同じ機・同じ条件で直接比較し改善幅を判定するため。旧規則「FPS 調査→.114 remote（local runner 禁止）」は旧 FPS 線（決着済み）・R004 文脈の規則で、今回の新規調査はユーザー決定により `.104` local が例外（AGENTS.md 規則文言は実態に合わせて整理済・`docs/ai/decisions/2026-12-15-perf-investigation-location-dot104.md`・本調査限定）。local runner 同時 1 本・他の run と直列化。

### item1 測定結果（シングル uncapped・2026-12-15・判定 exe）

**run**: `single_speed_run.ps1`（user directive 2026-12-13 template）＋判定 exe（`PS2Recomp_unified_release_ltcg` Release LTCG checksum 遅延化 build・60067328B・default dev exe を `-ExePath` 上書きし dev 性能比較回避）。single mode（GGPO/online env 全 clear）／uncapped（PS2X_HOST_TARGET_FPS 未設定）／`PS2X_FRAME_TIMING=1` THROTTLE_MS=1000（集計 ~0.5% cost）／GPU GS（pcsx2 AUTHORITATIVE=1・2026-12-11 GPU 既定決定遵守）／SCHED_DETERMINISTIC=1／ISO 引数（`scratch/extracted/SLPM_666.60`）／window 150s／exit=0／profile `scratch/perf_item1_single_uncapped_profile.log`。

**結果**: windows=145／below60=1／below30=1／min_rate=2.0/s（boot 初 window）／**avg_rate=293.1/s**／last_vblank=43072。rate 系列: fast 面 500+/s（boot/遷移面）、heavy 面 121-200/s。

**解釈**: シングル uncapped は 60fps を大きく超過（avg 293fps=3.4ms/frame 級）。heavy 面 121-200fps=5-8.3ms/frame は online step 内訳（5-8ms）と整合。online 72-79fps（12.6-13.8ms）= step（5-8ms）＋save（2.1ms）＋checksum（2.7ms）＋sync。→ **素のシングル速度は bottleneck でなく、online の減速は GGPO overhead（save/checksum/sync）側**。item2（checksum 遅延化・検証済 bbcc266）で checksum 2.7ms→~0 済。

**caveat／限界**:
- single mode 無入力 → attract/menu/demo 面（実バトル未到達。heavy 面に demo battle 含む可能性はあるが battle 固有シングル性能は未測定・battle 固有比較には input automation 要）。**【前提訂正・ユーザー 2026-12-19 17:49 JST: 「実バトル未到達」の留保は誤り — デモ区間はバトルとして扱う。本 item1 の heavy 面 121-200fps=5-8.3ms/frame（デモ battle 含む）をバトル性能として参照可。詳細照合: task 2026-12-18-dispatch-optimization-investigation「GGPO なし／あり 速度差の照合」節】**
- guest pacing（kVBlankPeriod=16667us）は 60fps hard cap でなく uncapped で 293fps 到達 — 「uncapped で guest pacing も外すか」問い: 実測 uncapped は既に全速（pacing は 60 制限ではない）。
- 測定 exe = 判定 exe（checksum 遅延化 build・config-file 変更なし）。config-file は no-op 既定で性能無関係。
- build 混入なし（判定 exe＋既存 FRAME_TIMING gate・新 observer 勿・調査用 build 不要）。

### item3 検査結果（再コンパイルコード質 — 読み取り・2026-12-15・build/run 勿）

**対象**: dispatch 機構＋generated code（17 ファ ~99MB・A tree `src/runner/generated` ＝ C tree `runner_sources/generated` 同期・gitignore のため glob/grep スキップ→bash 確認）＋memory macro＋dirty tracking。

**per-transfer/per-instruction overhead**:
- **per function 間転送**（`dispatchGuestBranch`・2104 回/part_000）: env gate 4 検査（ps2BlockDiag/callback_stack_diag/entry_trace/watch_call — いずれも magic static cached bool・getenv 初回のみ・低コスト）＋`checkpointDue(kGuestDispatchCycles=8)`。
- **checkpointDue**（per dispatch=8／per backwards edge `eeCheckpointDue`=32・682 回/part_000）: `advanceGuestCycles`→**`advanceEeTimers`（IPU advance＋serviceIpuDma＋GIF status レジスタ map lookup＋EE timer ループ（per-timer clock scaling div/mod・small elapsed で ticks==0→skip 多））**＋IOP batch（`m_iopPendingEeCycles`・>=2048 で flushIopCycles→advanceIopEeCycles）＋atomic load 4-6（checkpointPending/stopRequested/nextDeadlineCycle/eeCycle vs sliceEnd）＋reschedule 検査（hasReadyAtOrAbovePriority）＋renewTimeSlice。
- **per guest 命令**: `ctx->pc = <addr>` store（PC tracking）。**per function entry**: `switch (ctx->pc)` dispatch（再進入）。

**メモリアクセクス（READ32/WRITE32 macro）**: 条件 `isSpecialAddress(addr)`（HW レジスタ等→slow path `runtime->Load/Store`・通常 RAM→fast path）。
- **read**（FAST_READ32）: `addr & PS2_RAM_MASK`＋`Ps2FastRangeIsContiguous`（単一比較）＋memcpy・**dirty tracking なし**。
- **write**（FAST_WRITE32）: mask＋contiguity＋**`ps2MarkRdramDirty`（per-write dirty tracking）**＋memcpy。＋`ps2TraceGuestWrite` hook（cached bool 2・default no-op）。
- **ps2MarkRdramDirty は既定常に ON**（ps2_memory.h:88・comment「PS2X_RDRAM_DIRTY=0 disables marking (A/B overhead measurement); tracking is otherwise always on」）。4KB page/1 byte（8192 entry）・saveStateDelta（GGPO rollback）が dirty page のみ copy＋clear。

**改善候補（item2/profiling 定量化待ち・実装しない）**:
- **single mode dirty tracking**: single（GGPO save/rollback 無し）では dirty bitmap 消費なし＝pure overhead。item1 single 測定（293fps）は dirty tracking ON で実施済。`PS2X_RDRAM_DIRTY=0` で single の per-write marking 除去可（rollback 消費なし→安全・ただし single 既定を OFF にするかの設計判断）。
- **checkpointDue granularity（8 cycle）/ advanceEeTimers cost**: per-transfer で IPU/GIF/EE timer 処理。`kGuestDispatchCycles=8` は決定論 safe point 設計（ps2_runtime.cpp:2266「Every inter-function transfer is also a deterministic EE safe point」）→ 変更は決定論リスクあり。advanceEeTimers の skip 最適化（pending IPU/GIF/timer 無し時）は候補。
- `Ps2IsSpecialAddress` 実装未検証（低コスト range 検査と想定）。

**item1/item4 との関係**: item1 heavy 面 5-8.3ms は上記 per-transfer/per-write overhead 込み。online 72-79fps の加算分は GGPO save/checksum/sync（item1 解釈）。ノートPC級（item4）の CPU bound 改善には上記 per-operation overhead の比率定量化（item2 内訳/profiling）が要る。

### item2 測定結果（online 内訳分解・本番 baseline・2026-12-15・判定 exe・build 不要）

**run**: 判定 exe（Release LTCG bbcc266 checksum 遅延化 build・60067328B・dev exe 性能比較回避）＋ 2seat ループバック（正典 online_seat_launch・GPU pcsx2gs AUTHORITATIVE=1・SCHED_DETERMINISTIC=1・firewall/release-exe gate 通過）＋ StateLoadAt 4400（asset_4400.bin・cold boot skip・csync 実証 71s）＋ target 8000（battle 6501-8000 ~1500 frame）＋ TimeoutMs 300000。**v3（本番 baseline・FRAME_HISTO=1・ObsChecksum OFF・PhaseTiming なし）wall_s=86・seat1/seat2 exit 0・`[online] loop end frames=8000 inBattle=1` 完走**。host=.104 local。計装=FRAME_HISTO（stderr-free end-of-run・main.cpp:1483-1495・per-frame 汚染なし）＋ printTimingSummary（ungated OpTiming・ggpo_session.cpp:642/891/892/1019/1119/1192）。

**baseline（end-to-end・`[frame-histo] phase=session`・battle n=1499・seat1/seat2）**:
- **steady ~9.6ms/frame**（top8 spike 除外: seat1 9.56ms / seat2 9.68ms・**両 seat 一致**）。mode bucket 8-16ms（seat1 1027 / seat2 1084 frame・68-72%）。
- raw avg seat1 14.35ms / seat2 12.08ms — **過渡 spike で歪む**: battle entry（seat1 3.75s@6509 / seat2 0.98s@7151・session 確立 one-time 非対称）＋ 初期遷移 frame（>64ms ~10 frame・6501-7161 集中・後半 7161-8000 clean）。
- **~10-11ms 推定を確認（やや下・sync 構成が推定より小さい）**。op-level 整合: step 7.066 + save 2.052 + sync ~0.5 = ~9.6ms ✓ end-to-end steady と一致。

**内訳（printTimingSummary・本番・ObsChecksum OFF）**:
- **step avg 7066us（7.07ms・CPU 側 74%）**・n=1505・min 170/max 19559。
- **save avg 2052us（2.05ms・22%）** = saveState 2027us ＋ **checksum 15us**。
- **checksum avg 15us（min 11/max 577）— bbcc266 遅延化確認**（v2 ObsChecksum 強制同期 hash 3108us ≈ 遅延化前 2760us；本番は遅延化で 15us・~2.75ms 削減済）。
- load n=1（6559us・rollback 僅少・neutral input）。

**決定論（壊さない）**: v2（ObsChecksum ON）seat1/seat2 `[ggpo:state-checksum]` **全 1500 frame 一致・rate 1.0000・drift 0**（docs/ai/tmp/item2_checksum_compare.py）。v3（本番・checksum skipped・hash は read-only で state evolution 不変 ggpo_session.cpp:874-875）clean 完走（両 seat 8000 frame・inBattle=1・exit 0・desync 無し）。csync（drift 0・checksum 一致）と整合。

**v2→v3 訂正記録**: v2（ObsChecksum ON・FRAME_HISTO なし）は checksum 3108us（ObsChecksum 強制同期 hash≈遅延化前）＋ end-to-end 欠落（FRAME_HISTO 未設定）→ **baseline 汚染**。v3（ObsChecksum OFF=本番＋FRAME_HISTO）で訂正: checksum 15us（遅延化）＋ end-to-end steady 9.6ms。v2 は cross-check 保持（step 7577/saveState 2239・決定論 1500/1500）。run1（PhaseTiming ON）は KI-46 slow-write per-frame crawl（[ggpo:phase:loop] main.cpp:2220 集約なし+[ggpo:phase:adv]・10min timeout・破棄）。

**測定条件（条件遵守・line 19）**: source=判定 exe（PS2Recomp_unified_release_ltcg・bbcc266）/ host=.104 local / build=Release LTCG・dev exe 性能比較不使用 / env=FRAME_HISTO=1＋ObsChecksum OFF（本番）＋StateLoadAt 4400＋SCHED_DETERMINISTIC=1＋GPU pcsx2gs（VSYNC=0）/ 到達区間=battle 6501-8000（~1500 frame）/ 計装=FRAME_HISTO（stderr-free end-of-run）＋printTimingSummary（ungated）。**build 混入なし・既定挙動変更なし・計測 run のみ・ソースコード変更なし**。

**限界／不確実性**: ① **CPU/GPU split 未計測**（本計測は CPU-bound 前提: GS 描画は GPU pcsx2gs 非同期・VSYNC=0・step=CPU guest 実行＋GS 提出；正確な split は deep/GS_STATS 要 — ノートPC 2x 影響がここに依存）。② **step 内部（guest/IOP/scheduler/GS 比率）未分解**（deep は調査用 build 要）。③ ノートPC「2x」は仮定。④ spike（battle entry＋遷移）は過渡的（steady は除外・raw avg は歪む）。

### item4 定量化: ノートPC級 60fps 不足分と削減候補（第一オーダー推定・2026-12-15・v3 実測で更新）

**実質目標（ユーザー確定 2026-12-15）**: ノートPC級のシングルコア性能でも 60fps 維持。NAT 外部接続テストの相手 = ノートPC（速度改善必須）。外部テスト実施時期はユーザー待ち。

**枠組み**: 60fps 予算 = 16667us/frame（main.cpp:2302 確認）。ノートPC シングルコア = .104 の 2x 遅（仮定・「ノートPC級」）→ CPU 側作業 2x；GPU GS（pcsx2gs）は GPU bound（CPU 半減影響 ~なし・task file 前提）。**ノートPC 60fps 維持 ⟺ .104 per-frame CPU 側作業 <= ~8.3ms**（2x <= 16.67ms）。

**.104 baseline（v3 実測で更新）**: online 対戦 steady は遅延化前 12.6-13.8ms（step 5-8 + save 2.1 + checksum 2.7 + sync）。item2 遅延化（checksum op 2760us→15us・検証済 bbcc266）で checksum ~2.7→~0。**item2 v3 実測: end-to-end steady ~9.6ms/frame**（両 seat 一致・op-level 推定 ~10-11ms を確認・やや下・sync 構成が推定より小さい；raw avg 12-14ms は battle-entry 過渡 spike で歪む）。内訳 step 7.07ms(74%)＋save 2.05ms(22%)＋checksum 15us(遅延化)。item1 single heavy 面 5-8.3ms は内訳 step 7.07ms と整合。

**不足分＋必要削減量（v3 実測 9.6ms で更新）**:
- **遅延化後（v3 実測 steady ~9.6ms）**: ノートPC 2x ≈ 19.2ms → **~52fps**・60fps に対し **不足 ~2.5ms**・.104 CPU 側を <= ~8.3ms に = **~1.3ms 削減 → ~14% 必要**（第一オーダー推定 17-24%[~10-11ms 起点] → v3 実測 9.6ms 起点で ~14% へ低下）。
- 遅延化前（12.6-13.8）: ノートPC 25.2-27.6ms（36-40fps）・不足 ~9-11ms・~35-40% 必要。item2 遅延化（checksum ~2.75ms 削減）が貢献 → 必要削減量 ~35-40% → ~14%（v3 実測）へ低下。
- **不確実性**: ① CPU/GPU split（basic は CPU-bound 前提・GS 描画 GPU 非同期・未検証 — deep で解消；GS 描画が一部 CPU 同期なら CPU 側 <9.6ms・ノートPC 影響 SMALLER）。② ノートPC「2x」仮定（実シングルコア性能は幅）。③ steady vs raw avg（raw avg 12-14ms は spike 歪み・steady 9.6ms を使用）。

**削減候補（online 優先順位・ユーザー決定 2026-12-15 固定・第一オーダー仮説は item2 online 基準定量化で確定）**:
- **P1 save 最適化（2.1ms・online step 最大の単一 CPU 構成要素・delta-save 経路）**: dirty page footprint 削減／lazy・incremental／冗長 save 回避。影響 最大 ~2.1ms（~20%・online 不足分の大部分を単独で覆し得る）。リスク: 中（rollback 正しさ・GGPO delta-save の基盤・部分削減が現実的）。**最優先（online 評価基準に直結）**。
- **P2 checkpointDue/advanceEeTimers（online step scheduler overhead）**: **online で効く範囲のみ** — pending IPU/GIF/timer 無し時の advanceEeTimers（IPU advance＋serviceIpuDma＋GIF lookup＋EE timer ループ）skip は online step に効き safe point 粒度に触れない。**粒度変更（kGuestDispatchCycles=8）は決定論 safe point に触れる → item2 内訳分解で online step 占める比率を測ってから checksum 一致・drift 0 検証条件とセットで判断**（ユーザー決定 2026-12-15）。影響: step CPU 側。リスク: 高（粒度変更）。
- **P3 dirty tracking overhead（online 関連）**: ps2MarkRdramDirty（per-write・既定常に ON）は online delta-save に必須 → marking overhead 自体の最適化（bitmap 更新を安く・delta-save 機能は保持）。影響: per-write 累計。リスク: 中（save/rollback 正しさ）。
- **P4 IOP batch（kIopBatchEeCycles=2048・RPC 混入で EE thread 延伸・online step）**: batch 調整。item2 ゲート。影響: step CPU 側。リスク: 中（timing/決定論）。
- **P5 ctx->pc per-instruction store**: 除去困難（dispatch/interrupt/rollback 要）。影響: per-instruction 小。低優先。

**後回し（優先度低下・記録のみ・ユーザー決定 2026-12-15）**: **single mode dirty tracking OFF（PS2X_RDRAM_DIRTY=0）** — single 限定効果。online は delta-save が dirty tracking を使うため対戦速度に直接効かない。主候補扱わず後回しとして記録。→ backlog 保留項目 (4) へ記録済（2026-12-15 補足・再開条件: シングル向け最適化に着手する時期＝ユーザー判断）。checkpoint 最適化レビュー（同補足・**2026-12-16 deep decomposition で superseded**）: advanceEeTimers skip（P2）は online 有効とされたが **run5 無効実測・revert 済**（battle で GIF FQC／cue タイマ活性により skip 条件ほぼ不成立・calls/frame 36,501 不変）；粒度変更（kGuestDispatchCycles=8）は online 速度有効とされたが **機構解析: advanceEeTimers 呼び出し回数を減らさない**（回数は guest 実行の dispatch/transfer/backwards-edge 数で決定・本定数は function 間 transfer 毎 cycle charge → timeslice/reschedule scheduling にのみ影響・guest 進行/checksum 影響不可避・batching でなく probe はユーザー方向性判断待ちに見送り）。詳細は deep decomposition 節（C1/C2/C3）参照。オンライン性能改善が最優先である点は不変。

**主要不確実性（item2 basic での解消状況・online 基準）**: ① CPU/GPU split（online 作業のうち CPU 側比率＝ノートPC で 2x になる部分）— **basic 未解消**（本計測は CPU-bound 前提: GS 描画 GPU pcsx2gs 非同期・未検証；deep/GS_STATS 要）。② 現行 online baseline の end-to-end 検証（遅延化後・online step ms/frame）— **v3 basic で解消: steady ~9.6ms/frame（両 seat 一致・checksum 15us 遅延化確認）**。③ step 分解（guest/IOP/scheduler/GS 比率）— **basic 未解消**（step 7.07ms=74% だが内部未分解；deep は調査用 build 要）。④ 候補影響の確認（どの overhead が online step を支配するか）— **一部解消**（step 74%＋save 22%=CPU 側 96% を特定；step 内部比率は未解消→deep 要）。**item2/item4 は online 基準の数値で報告（single 数値は対照のみ・ユーザー決定）**。**deep 分解は調査用 build（新 observer・dedicated 出力＋manifest・判定 build 非混入）要**。

### P1a/P2 実装・probe 測定・P2 revert 判断（2026-12-16・probe dev exe・run5・ユーザー deep 承認）

**実装（scratch vendor ツリー・commit）**: P1a=gsVram save copy スキップ（GPU pcsx2gs 時 `out.gsVram.clear()`・ps2_runtime.cpp saveStateRemainder・restore は size check で空ベクタ自動スキップ・c62ffaa）。P2=advanceEeTimers 厳密 idle-skip（fromIPU/GIF-FQC キャッシュフラグ＋IPU idle・c62ffaa）。compile error 修正 bccee1b（kOutputFifoBytes 復元・EeTimer チェックメンバ内インライン化）。probe=PS2X_SAVE_PROFILE（56def05＋battle snapshot 拡張・未コミット・判定 build 前に除去）。

**run5 測定（vs run3・同一条件・probe dev exe・StateLoadAt 4400・battle 6501-8000・両seat exit 0）**: session frame avg 11.34→11.12ms（**−0.21ms・~2%**）。**P1a 機能確認**: gsVram save copy ~400us/save→**0**・saveDelta remainder ~1.33→~1.02ms。**P2 効果ほぼなし**: eeTimers calls/frame 36,501 不変・sample 全件 work 実行（skip 率高くなく・battle で GIF FQC／cue タイマ活性→skip 条件 !fromIpu && !gifFqc && IPU idle && !cue がほぼ不成立）。**結論: P1+P2=~0.21ms（~2%）で target ~14%（~1.3ms）大幅不足**。bottleneck=step（判定 baseline 7.07ms/74%・dev 9.2ms/83%）。

**P2 revert 判断 → revert（除去）・根拠**: ① 効果ほぼなし（run5 実測）。② 無効な複雑さ（フラグ2＋refreshEeIdleSkipFlags＋writeIORegister/completeDmacChannel/processPendingTransfers 3箇所 maintenance＋skip 判定）。③ 決定論リスク（flag maintenance 取りこぼしで skip 誤発動→決定論割れ・run5 は checksum drift gate 未検証）。④ revert は advanceEeTimers を P2 前挙動へ戻すのみ（skip 除去・安全）。**P1a は保持**（gsVram 排除 ~0.3ms/save・決定論 checksum drift 0 検証ゲート付き・判定 build で検証）。P2 除去は scratch ツリー適用済・compile 検証中。

**deep decomposition 着手（ユーザー承認 2026-12-16・深夜監視モード自律継続）**: step 7.07ms（判定）内訳を observer 最小計装で分解（end-of-run 集計 or メモリバッファ＋終端 flush・per-frame cerr 禁止・KI-46 crawl 前例回避）。候補: ①checkpoint 粒度（kGuestDispatchCycles=8・決定論 safe point 触及→検証ゲート付き）②advanceEeTimers 内部 ③dirty tracking overhead ④再コンパイルコード per-instruction store/dispatch。各候補に online 効果・決定論リスク・削減見込み付与。probe dev exe 相対比較で絞り・採用候補は Release LTCG＋既存 gate 判定（dev exe 絶対値は判定値にしない）。

### deep decomposition 測定結果（run7・clean 2-seat・2026-12-16・probe dev exe・[step-prof]）

**run7（stagger 版・clean 2-seat）**: run4（seat1 WGL crash）→ run5（clean）→ run6（seat1 WGL crash 再発）→ **run7（seat 間 stagger 適用・両 seat exit 0・battle 到達 inBattle=1・frames=8000・wall_s=101）**。WGL crash（GLFW#1604「Failed to make dummy context current」→ 0xC0000005・ゲームループ前・err 0B）は既知断続問題（task 2026-12-09 I.54 同時起動競合仮説・GLFW Issue #1604 dummy context wglMakeCurrent 失敗）。**seat 間 8 秒 stagger で軽減有效**（perf_probe_run.ps1 / perf_probe_run_dirtyoff.ps1 とも `-SeatLaunchDelaySec=8` 追加・seat1 window 確立後に seat2 起動）。決定論 signal: seat1 eeTimers calls=**190,697,910 が run5 と完全一致**（guest 同一シミュレーション・P2 revert も call count 不変）。

**[step-prof] battle 窓分解（seat1・dev probe・battle 6501-8000）**:
- step avg **7831us（7.83ms・seat1）** / seat2 8354us（dev probe は判定 baseline 7.07ms より重い・instrumentation 込）。
- **advanceEeTimers（checkpoint 経由）: ~2.3ms/frame（step の ~30%）** — **36,500 回/frame** × ~64ns/call（sample 平均・内訳 IPU advance+serviceIpuDma 26ns=41%／**GIF FQC clear 17ns=27%（毎 call の m_ioRegisters.find ハッシュ引き）**／timer loop 19ns=30%）。probe overhead（per-call atomic fetch_add ~5-10ns）除く実コスト ~2.0ms/frame 級（判定 build は SAVE_PROFILE unset で counter skip・check のみ ~1-2ns）。
- **iopFlush（advanceIopEeCycles）: ~450 回/frame × 1-4us = 0.45-1.8ms/frame**（seat1 avg 1us / seat2 avg 4us・seat2 は rollback 多・rc=4 prediction threshold）。
- dispatch（dispatchGuestBranch）: **~10,200 回/frame**（count のみ・timing 未計装）。
- P1a 維持確認: remainder sections **gsVram=0**（save copy 排除維持）。saveFull n=150 avg=5260 / saveDelta n=1350 avg=1117 dirty_avg=119 remainder_avg=998。

**機構（コード照合・EeScheduler.cpp / ps2_memory.cpp）**: `checkpointDue(kGuestDispatchCycles=8)`（EeScheduler.cpp:1501・dispatch loop 毎イテレーション＋ps2_runtime.cpp:2274 inter-function transfer）→ `advanceGuestCycles`（1708・`m_eeCycle += elapsed`）→ **`advanceEeTimers(elapsed)`（1718）を毎回呼出**＋`m_iopPendingEeCycles += elapsed`（>=kIopBatchEeCycles=2048 で flushIopCycles）。よって **advanceEeTimers 呼び出し回数 = dispatch loop イテレーション回数**（battle 36,500/frame）。**advanceEeTimers の timer accumulator は `clockRemainder` を精密保持（ps2_memory.cpp:488-493）→ 総 tick は総サイクルのみで決定・分割数に依らない**（batching しても tick 総量不変・精密性ロストなし）。

**candidate 評価（online 効果・決定論リスク・削減見込み付与）**:
- **C1 checkpoint 粒度 / advanceEeTimers batching**（~2.3ms・~30%・最大候補）:
  - online 効果: **ある — 最大 lever**（ただし削減は上限・下記削減見込み参照）。
  - 決定論リスク: **中〜高**。timer accumulator 精密（総 tick 不変）・rollback drift 0 は任意の固定 split で成立・両 seat 同一 exe で整合。ただし **割り込み検出粒度が batch 粒度まで粗化**（ISR が最大 batch 分遅れて観測・guest ISR timing 変化）→ シミュレーション version 変化。kGuestDispatchCycles=8 は決定論 safe point 設計（ps2_runtime.cpp:2266「Every inter-function transfer is also a deterministic EE safe point」）に触れる → **検証ゲート（checksum drift 0＋gameplay 確認）必須・自己判断実装しない**。
  - 削減見込み: **~1.7ms/frame（4x batching）は上限であり実現値ではない**（ユーザー訂正 2026-12-16）。コード解析（2026-12-16）: advanceEeTimers は **per-call 固定費主体** — Ps2Ipu::advance（ps2_ipu.cpp:359）は O(1) early-return（`m_releasedBytes >= m_output.size()` なら即 return・`m_releaseCycles += eeCycles` は O(1) 加算・**eeCycles 比例作業なし**）、serviceIpuDma（ps2_memory.cpp:2039）は `m_ioRegisters[kFromIpu]` map 引き＋IPU-DMA 非活性時 early return、GIF FQC clear は map find（17ns）、timer loop は ~4 timer × O(1) 演算。**有意な eeCycles 比例費は不存在**。ただし「実作業」（serviceIpuDma の IPU output drain ループ・timer firing 処理）は **データ/イベント量比例で batching では減らない**（総量は同一・呼び出し回数だけ減る）。 よって実現削減 = **per-call overhead（map 引き＋関数呼び＋GIF find）× 呼び出し回数減**であり、正確な固定費/比例費分割は item 4 の C1 probe 計測（粒度変更あり/なし増分差分・既定値は現行と完全同一の env ゲート経路）で確定する。
- **C2 advanceEeTimers micro-opt — コード解析: 安全実装不可・却下（2026-12-16 ユーザー指示の安全性確認で判明）**:
  - **GIF FQC clear の pointer/cache 化: 安全でない**。`m_ioRegisters` は `std::unordered_map<uint32_t,uint32_t>`（ps2_memory.h:421）。`find(kGifStat)` 結果をポインタ/イテレータにキャッシュするのは **state restore で無効化**（ps2_runtime.cpp:6263 `mem.m_ioRegisters = in.ioRegisters`＝map 代入 → 全要素破棄再作成・ポインタ/参照/イテレータ all invalid）＋ **初期化で無効化**（ps2_memory.cpp:397 `m_ioRegisters.clear()`）。unordered_map は再ハッシュ（挿入）でイテレータ無効化（ポインタ/参照は再ハッシュまたぎ有効だが clear/restore で無効化）。→ naive キャッシュは state load/restore・reset・再初期化をまたいで **dangling**。対象アドレス（key 0x10003020）は安定だが **value のノード位置は不安定**。
  - 安全化 variant = init＋restore 両経路へのキャッシュ無効化フック（clear/restore 時 `m_gifStatCache=nullptr`・次回使用時再取得）。ただし restore は rollback 中の頻出経路・フックは複雑性＋無効化経路取りこぼし時の残存 dangling リスク（crash/破損）vs 削減 ~0.6ms（17ns×36,500）→ **risk/reward 不均衡**。
  - **timer loop の inactive skip ≈ P2**: ループは既に non-cue timer を skip（`continue`・ps2_memory.cpp:483-486）かつ ticks==0 を skip（`continue`・494-497）。更なる skip は P2 idle-skip と同一（run5 で無効実測済・revert 済・battle で GIF FQC/cue タイマ活性により skip 条件ほぼ不成立）。独立した価値なし。
  - **結論: C2 却下（記録のみ・実装しない）**。GIF FQC find の 17ns/call は per-call 固定費だが安全なキャッシュは map 意味論上構造的に困難。対処するなら IO レジスタ格納のより大きい refactor（本調査スコープ外・別判断）。
- **C3 dirty tracking overhead — run8b A/B 測定済（2026-12-16）**: **dirty marking overhead ≈ 917us/frame（step dirty ON の ~12%）**。run8b（PS2X_RDRAM_DIRTY=0・slug perf_probe_run8b_dirtyoff・clean 2-seat・wall_s=90・両 seat exit 0）vs run7（ON）、seat1 clean 比較（minimal rollback・rc=4 僅少）: step avg **7831→6914us（−917us）**・save ~180us/save 減（dirty scan 119→0・saveFull 5260→4526）・frame-histo session 総 9973→8767us/frame（−1206us）。決定論: eeTimers calls=**190,697,910**／dispatch total=**74,536,542** が run7 と**完全一致** → guest シミュレーション同一（差分は dirty marking のみ）。seat2 は rollback（rc=4 prediction threshold・max spike 2.3ms）で noisy のため比較対象外。**重要な制約: dirty tracking は online delta-save に必須** — run8b は saveDelta dirtyPages_avg=0（delta save が RDRAM 欠落）→ 本番 OFF は rollback 正しさ破壊。よって **917us は単に OFF にせず「marking を安く＋delta-save 意味論維持」（P3 方針・bitmap 更新の高速化）**。online 効果: ある。決定論リスク: 中（save/rollback 正しさ — delta-save 意味論の維持必須）。**重要な区別（ユーザー訂正 2026-12-16）: 917us は dirty marking overhead の総量であり、そのまま削減見込みではない** — delta-save 意味論を維持する限り marking 自体は残るため、実現可能な削減は具体機構ごとに別途見積める（item 3 の marking 経路静的解析: ps2MarkRdramDirty／write macro 経路で意味論同一を示せる機構のみ実装）。dirty tracking の OFF 化・delta-save 弱体化は行わない。
  - **item 3 静的解析結論（2026-12-16）**: marking 経路は既に最小構成 — ps2MarkRdramDirty（ps2_memory.h:88-101・`static inline`・write macro Ps2FastWrite8/16/32/64/128 にインライン展开・call overhead なし）は gate 3条件（`!g_ps2RdramDirtyTracking || g_ps2RdramDirtyBitmap==nullptr || size==0`）＋ `offset>>12`／`(offset+size-1)>>12` ページ計算＋ `bitmap[page]=1` byte store loop（単一ページ write で 1 iteration・**~4ns/write**）。917us は **~229K RDRAM write/frame の不可避ページ marking**（4KB ページ・PS2_RAM_DIRTY_PAGE_SHIFT=12・delta-save copy 粒度と一致）。markModified（ps2_memory.cpp:2898・コード領域 modified bit 追跡）は g_ps2RdramDirtyTracking ゲート外・別経路（serviceIpuDma/write64/scratchpad DMA のみ・per-write fast macro hot path でない）なので 917us に非関与。**意味論不変の削減機構は gate 検査 micro-opt（防御的 bitmap null 検査除去 ≈1ns/write ≈0.2ms/frame）のみ**だが (a) run 間ばらつきの範囲内 (b) tracking ON 時 bitmap null なら crash (c) A/B ゲート（PS2X_RDRAM_DIRTY）触及 → risk/reward 不均衡。粒度粗化（marking 減だが delta-save 過剰 copy＝弱体化）はユーザー禁止。**有意（>0.5ms）な安全削減機構なし → 実装見送り・C3 却下（917us は delta-save 正しさの不可避コスト）・次へ進む**。
  - run8 初回（slug perf_probe_run8_dirtyoff・03:24）は firewall preflight で block — PortBase 25510 に GGPO firewall rule 無し（check_ggpo_firewall exit 3「seats must NOT launch」→ seat は log 生成前 exit 1・wall_s=3）。rule は **25500/25501 のみ**（「GGPO Runner UDP 25500-25501 Inbound」）→ PortBase 25500 へ変更し run8b 再起動（run は直列・local runner 同時1本なので reuse 安全・log prefix perf_probe_do_seat* が別）。stagger は run8b でも有効（WGL crash 無し）。
- **C4 per-instruction store/dispatch**: guest 実行の大半・削減困難（再コンパイルコード変更は禁止事項）。低優先。

**C1 機構的発見（2026-12-16・item 4 事前コード解析・probe 実装見送り理由）**: **kGuestDispatchCycles 変更は advanceEeTimers batching を実現しない**。checkpointDue の呼び出し経路: ① dispatch loop 毎 iteration（EeScheduler.cpp:1501・`checkpointDue(kGuestDispatchCycles=8)`）② inter-function transfer（ps2_runtime.cpp:2274・`checkpointDue(8)`）③ backwards edge（eeCheckpointDue・ps2_runtime.cpp:4261・default `kGeneratedCheckpointCycles=32`）④ wait loop（accountCycles・EeScheduler.cpp:3977/4021）。**advanceEeTimers 呼び出し回数 = checkpointDue/accountCycles 呼び出し回数 = guest 実行の dispatch/transfer/backwards-edge 数で決定**（kGuestDispatchCycles では制御されない）。kGuestDispatchCycles は **function 間 transfer 毎の cycle charge**（ps2_runtime.cpp:2271-2273「Every inter-function transfer is also a deterministic EE safe point」/「Backward edges use eeCheckpointDue(), this charge bounds straight-line call chains」）。変更 Effects: ① m_eeCycle 進行速度変化（checkpoint 毎 charge 8→N）→ timeslice 期限（kDefaultTimeSliceCycles=65536・EeScheduler.cpp:4188 `m_sliceEndCycle = m_eeCycle + 65536`）到達頻度変化 → reschedule/preemption 挙動変化 → **guest 進行（checksum）への影響不可避**。② advanceEeTimers 呼び出し回数は不変（batching せず）。**真の advanceEeTimers batching は呼び出し自体の遅延評価**（advanceGuestCycles で elapsed 蓄積・閾値超え時のみ advanceEeTimers 呼出）を要する別機構であり、ISR 検出粒度の決定論リスク（割り込みが batch 境界でのみ検出・guest ISR timing 変化）を伴う。**ユーザー指示「env ゲート自体が既定経路の挙動を変える形になる場合は実装せず、その理由を記録」に該当** — kGuestDispatchCycles env ゲートは既定値 8 と同一でも、probe として粒度変更を測る場合 timeslice/reschedule 変化で guest 進行が変わり「batching 効果」の単独測定不能（scheduling 効果と混在）。**よって C1 probe（kGuestDispatchCycles env 経路）は実装見送り・機構的発見を記録し方向性をユーザー判断に委ねる**: (a) 真の batching（advanceEeTimers 遅延評価・ISR timing 決定論ゲート要）か (b) 粒度変更の scheduling 効果測定（checksum 乖離前提）か (c) C1 断念か。

**判断（2026-12-16 訂正・コード変更なし・測定＋記録＋コード解析のみ）**: **C2 はコード解析で却下**（GIF FQC pointer cache 安全不正 — state restore の map 代入＋clear() 無効化・timer loop skip ≈ P2 無効）。**C1 ~1.7ms は上限**（per-call 固定費 × 呼び出し回数減；実作業はデータ/イベント量比例で減らず；advanceEeTimers は O(1)/call・eeCycles 比例作業なし — 正確な固定/比例分割は item 4 probe で確定）。**C3 917us は総量**（実現削減は機構ごとに別途見積・item 3 静的解析；marking は delta-save のため維持必須・OFF/弱体化不可）。残る実行可能性ある経路: C1 probe 検証（item 4・既定は現行値据え・env ゲート）＋C3 機構解析（item 3）＋P4 iopFlush（中リスク・定量待ち）。**候補の並び順は推奨でない**（記録規律）。

### 次工程（測定 run）
item1＋item3 完了。**item2（内訳分解）が実質目標（ノートPC級 60fps 定量化）の critical path**: ① CPU/GPU split＋step 分解（guest/IOP/scheduler/GS）の確定 ② 現行 online baseline の end-to-end 検証（遅延化後）③ 候補影響の定量化・優先順位確定。item2 basic（判定 exe＋既存 gate FRAME_HISTO/GS_STATS/save-checksum timing・online run・build 不要）で high-level 内訳；deep 分解（CPU/GPU split・step 内部）は調査用 build（新 observer・dedicated 出力＋manifest・判定 build 非混入）要。run は直列（local runner 同時 1 本）。改善実装は定量化＋決定論検証後（小さく安全なものから・**online 優先** — 評価基準 = online step ms/frame〔GGPO save/sync 含む実対戦経路〕＋ノートPC級 60fps 維持）。外部テスト（NAT・ノートPC）実施時期はユーザー待ち。

**報告形式（ユーザー決定 2026-12-15 固定）**: 報告では必ず「完了した件数／総数」＋「すべて完了したか」を表示。判断待ち・未解決事項には推奨と理由を添える。item2/item4 は online 基準の数値で報告（single 数値は対照のみ）。

## Verification

**item2（online 内訳分解・本番 baseline・v3・2026-12-15・判定 exe・build 不要・host .104 local）**:
- **run**: `background_build.ps1 start item2_breakdown_v3 -Command 'pwsh -NoProfile -File docs/ai/tmp/item2_online_breakdown_run.ps1'`（判定 exe Release LTCG bbcc266・2seat ループバック・FRAME_HISTO=1（env 継承・launch_runner additive 適用）＋ObsChecksum OFF（本番）＋StateLoadAt 4400＋target 8000・PhaseTiming なし）。**wall_s=86・seat1/seat2 exit 0・`[online] loop end frames=8000 inBattle=1` 完走**（scratch/item2_breakdown_v3.log＋item2_histo_seat{1,2}_{out,err}.log・seat1_err 4984B/seat2 別）。
- **baseline（end-to-end）**: `[frame-histo] phase=session` steady **~9.6ms/frame**（top8 spike 除外 seat1 9.56/seat2 9.68・両 seat 一致・mode bucket 8-16ms 1027/1084 frame）。raw avg 14.35/12.08ms（battle-entry 過渡 spike 3.75s/0.98ms＋初期遷移 ~10 frame >64ms で歪む・後半 7161-8000 clean）。op-level 整合 step 7.066+save 2.052+sync ~0.5=~9.6ms ✓。
- **内訳（printTimingSummary・本番）**: step 7066us（74%）＋save 2052us（saveState 2027＋**checksum 15us**）＋load n=1（6559us）。**checksum 15us=bbcc266 遅延化確認**（v2 ObsChecksum 強制同期 hash 3108us≈遅延化前 2760us → 本番 15us・~2.75ms 削減済）。
- **決定論**: v2（ObsChecksum ON）seat1/seat2 `[ggpo:state-checksum]` **1500/1500 一致・rate 1.0000・drift 0**（docs/ai/tmp/item2_checksum_compare.py）。v3（本番・checksum skipped・hash read-only で state 不変）clean 完走（desync 無し）。csync（drift 0・checksum 一致）と整合。
- **item4 再計算（v3 baseline 9.6ms）**: ノートPC 2x≈19.2ms（~52fps）・60fps 不足 ~2.5ms・.104 CPU 側 <=8.3ms = **~1.3ms 削減→~14% 必要**（第一オーダー 17-24%→v3 実測 14%）。不確実性: CPU/GPU split（basic CPU-bound 前提・未検証）＋ノートPC 2x 仮定＋steady vs raw avg。
- **deep 推奨（条件付き・2026-12-16 deep decomposition で superseded → P1a 実装保持/P2 無効 revert/C1 機構解析 probe 見送り・deep decomposition 節参照）**: P1（save delta・2.05ms）＋P2（advanceEeTimers skip・step 7.07ms 内）を先に（CPU 側 96% を直撃・決定論ゲート checksum/drift）。deep（調査用 build・CPU/GPU split＋step 内部分解）は split 精密化要るか P1+P2 が ~14% 不足時。
- **ソースコード変更なし**（計測 run のみ・docs/ai/tmp スクリプトは gitignore・build 混入なし・既定挙動変更なし）。run1（PhaseTiming）は KI-46 slow-write crawl（10min timeout）で破棄、v2（ObsChecksum ON・FRAME_HISTO なし）は baseline 汚染（checksum 3108us 強制＋end-to-end 欠落）より cross-check 保持。

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
