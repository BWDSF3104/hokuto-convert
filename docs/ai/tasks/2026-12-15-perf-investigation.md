# 素のパフォーマンス調査（シングル uncapped 実測／内訳分解／再コンパイルコード質／ノートPC級目標）

**Status**: 進行中
**Date**: 2026-12-15
**Next Action**: item1+item3 完了。item3: per-transfer checkpointDue(8)（advanceEeTimers=IPU/serviceIpuDma/GIF/EE timer ループ）+ per-write ps2MarkRdramDirty 常にON（single mode では pure overhead・PS2X_RDRAM_DIRTY=0 候補）+ read dirty なし。改善候補は item2/profiling 定量化待ち（checkpointDue granularity=決定論リスク）。次: item2 内訳（deep は調査用 build 要）/ item4 分析。run 直列。

## 意図 / 背景

ユーザーが5項目計画の後に「そもそものパフォーマンス調査」を依頼（2026-12-15）。背景・理想: 現在の対戦中 steady は ~12.6-13.8ms/frame（72-79fps 級）で60fps予算内。内訳 step ~5-8ms／save ~2.1ms／checksum ~2.7ms（checksum は遅延化で ~2.2ms 削減見込み・item2 検証進行中）。ユーザー意向: 元のシングル速度を考えると本来もう少しパフォーマンスが出てもいいはず、ノートPCでも実行可能なレベルが理想。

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
- single mode 無入力 → attract/menu/demo 面（実バトル未到達。heavy 面に demo battle 含む可能性はあるが battle 固有シングル性能は未測定・battle 固有比較には input automation 要）。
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

### 次工程（測定 run）
item1 完了（single uncapped avg 293fps／heavy 121-200fps）＋item3 完了（上記 — dispatch/memory/dirty tracking overhead 候補）。次: item2（内訳分解: 判定 exe＋既存 gate FRAME_HISTO/GS_STATS/save-checksum timing で basic 内訳可；**deep guest/IOP/scheduler 分解は新 observer → 調査用 build（dedicated 出力＋manifest・判定 build 非混入）要** — item3 候補を見てから必要性判断）／item4（ノートPC級目標: item1/2/3 結果使用の分析）。run は直列（local runner 同時 1 本）。改善候補（single dirty tracking OFF 等）は定量化＋決定論検証後に実装判断。

## Verification

（記入）

## 完了時 Memory Bank 操作

- [ ] `current-task.tsv` の参照行を削除
- [ ] 解決した `known-issues/` ファイルを `known-issues/archive/` へ `mv`（該当する場合）
- [ ] `backlog.md` の完了項目を削除（該当する場合）
