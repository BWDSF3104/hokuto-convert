# G3 決定論 blocker 調査（実装なし・調査＋実装計画案）

**Status**: 進行中（調査＋実装計画案は完了。後続実装は別タスクで完了済: P2-a（SaveState/reset）・P2-b（サブシステム save/restore・D3 解消）。D1/D2/D4 合格済み（drift=0/DETERMINISTIC）・D3 PASS drift=0（delta_reverify_1＋heavy build 再検証済）。D5（headless fixed-step）は 2026-12-09 ユーザー決定どおりクローズせず・完了記録未確認）
**Date**: 2026-12-08
**Next Action**: 本タスクの調査／計画案は完了（task ファイル「調査結果／実装計画案」節）。stale 訂正済: 「P2-b Stage 1 実装進行中／D3 FAIL 残留（drift=3）」は superseded — P2-b 完了・D3 PASS drift=0（ramHash A=B bit 一致・task 2026-12-09-p2b-ggpo-impl）。D5 はクローズせず維持。GGPO 本線は task 2026-12-09-ggpo-online-stage 以降で追尾。P1-a 延期・P1-b/P1-c 範囲外は不変（2026-12-09 決定）

## 意図 / 背景

ユーザー指示（2026-12-08）: G3 決定論の作業は調査から入る。実装しない。調査5項目を自律的に進め、真の判断点か調査の終わりにだけ停止（1ステップごとの指示待ちはしない）。G3 = R009 決定論性5試験（D1〜D5）全合格が GGPO 実装の前提・現状未達。FPU 丸めは実測解決済み（実機一致・FAIL=0・commit 0c807a2）。残る blocker を調査し、実装計画案（何をどの順で直すか・見積り）を提示する。実装はユーザー指示待ち。

調査範囲（実装なし・記録＋計画案まで）:
1. 壁時計由来値の guest RAM への漏れ（D2 不一致主因・run93 vs run94/95 で vblank 100 に guest RAM ズレ）。
2. `EeScheduler::run()` の host-clock vblank/alarm 依存 mapping・cycle ベース置換に必要な範囲。
3. `g_newlibRandNext`（host static・guest 可視）の所在・保存対象外確認・保存への移し方。
4. D1（同一プロセス3回）実施不能のリセット機構・SaveState/LoadState API 不在確認。
5. R009 5試験ベースライン（回せる範囲で回し・通って落ちる試験・divergence 箇所・回せない理由）。

## 調査結果

### 項目1: 壁時計由来値の guest RAM への漏れ

**コード経路（現ツリー `scratch/vendor_unified/PS2Recomp/ps2xRuntime` で確認）**:
- `Kernel/Stubs/CD.cpp:533`: `now = cdGuestVirtualClockEnabled() ? cdVirtualClockTime() : std::time(nullptr)` — CD 時刻。
- `Kernel/Stubs/MemoryCard.cpp:783`: `now = mcGuestVirtualClockEnabled() ? mcVirtualClockTime() : std::time(nullptr)` — mc 時刻。`:830` `fileTimeToTimeTMc(entry.last_write_time(...))` — file mtime。
- `Kernel/Syscalls/Helpers/Runtime.h:213`: `now = std::time(nullptr)`。`:189-196` `fileTimeToTimeT(file_time_type)` — file mtime→`system_clock`。
- `ps2_vfs.cpp:278` `std::filesystem::last_write_time(hostPath)` + `:160-166` `toTimeT(file_time_type)` — VFS mtime→`system_clock`。

**値**: `std::time(nullptr)`（host wall-clock 秒）+ file mtime（`file_time_type`→`system_clock` 変換）。guest 可視値として stub 戻り値経由で guest RAM に書き込まれる。

**virtual-clock ゲート**: `PS2X_GUEST_VIRTUAL_CLOCK` env（`CD.cpp:38`・`MemoryCard.cpp:259`・`Runtime.h:180`・`ps2_vfs.cpp:151`・IOP 側 `ps2xIOP/src/emulator/imports/iop_cdvd.cpp:52`）。有効時 `cdVirtualClockTime()`/`mcVirtualClockTime()` を使用。

**証拠（D2 不一致・run93-95・diag55）**: run93（単独）vs run94/95（同時起動・CPU 競合）: `ram`/`ctx`/`sched` が **vblank 100** で不一致・`eeCycle` は **vblank 2600** で差（16 cycle）。`ram`/`sched` が `ctx` より先に分歧（run94 vs run95: ram/sched vblank **200**・ctx **300**）。分岐時点でも `eeCycle` 一致 → **cycle 順序の揺れより先に guest RAM の内容が変わる**。主因候補は壁時計由来値の guest RAM 書き込み。比較コマンド: `python tools/analysis/r011_state_hash_compare.py scratch/r004_gen_diag55_run93_batch.log scratch/r004_gen_diag55_run94_batch.log scratch/r004_gen_diag55_run95_batch.log`。

**diag57 切り分け（同一 env 反復）**: baseline（run97/run99）・virtual-clock（run98/run100）とも `ram`/`ctx`/`sched` が vblank 100 で不一致。4 run 共通一致 field は `heapEnd` のみ。→ `PS2X_GUEST_VIRTUAL_CLOCK` は壁時計由来 guest 可視値を変えるが、**単独では決定論性を回復させない**。

### 項目2: EeScheduler host-clock 依存

**依存箇所（`Kernel/EeScheduler.cpp`・3353 行）**:
- `scheduleEvent(deadlineCycle, hostDeadline, event, seq)`（:3152-3158）: 各 event が **cycle deadline と host deadline の二重管理**（`m_deadlines.push_back(ScheduledEvent{deadlineCycle, hostDeadline, ...})`）。
- VBlank 再スケジュール: `:505-506` `scheduleEvent(m_eeCycle + kVBlankPeriodCycles, std::chrono::steady_clock::now() + kVBlankPeriod, ...)`（`kVBlankPeriod = 16667µs`・:332）。
- alarm: `:1842-1843` `scheduleEvent(m_eeCycle + tickCount*kAlarmTickCycles, steady_clock::now() + microseconds(tickCount*kAlarmTickMicroseconds), ...)`（`kAlarmTickMicroseconds = 64`・:334）。
- `processDueDeadlines()`（:2606）: 既定（非決定論）は `item.deadlineCycle <= m_eeCycle && item.hostDeadline <= pacedNow`（:2659-2660・**host-clock ゲート**）。pacingDeadline 選定も host（:2626-2634）。late-vblank 再アンカー `hostBase = (now - scheduled.hostDeadline > kVBlankPeriod) ? now : scheduled.hostDeadline`（:2709-2715・**host 速度依存分岐**）。
- `waitForEvent`（:3108-3134）: `m_eventCv.wait_until(lock, hostDeadline, ...)`（host clock・:3134）。

**cycle ベースへの置換**: `PS2X_SCHED_DETERMINISTIC=1`（`:44-52` `schedulerDeterministicEnabled()`）が cycle 基準選択（`:2613-2617` `{ return item.deadlineCycle <= m_eeCycle; }`・host ゲート除去）+ waitForEvent cycle 基準（`:3067`）に切替。**ただし単独では決定論性回復せず**（run103 baseline vs run104 scheduler-deterministic: `ram`/`ctx`/`sched` vblank100 分歧・`eeCycle` vblank2400 分歧・verdict NON_DETERMINISTIC・ identical field `heapEnd` のみ）。

**範囲・影響（cycle ベース scheduler へ置き換える場合）**: hostDeadline 管理の除去（または無視）・event 発火を `deadlineCycle <= m_eeCycle` のみに・late-vblank 再アンカー（hostBase=now）の除去・waitForEvent の host-clock `wait_until` を cycle 基準置換。`PS2X_SCHED_DETERMINISTIC` は選択・待機の cycle 基準化を一部提供するが、**壁時計 RAM 書き込み（項目1）・RNG 状態（項目3）・host static 初期化順序が残るため単独では不十分**。実装は scheduler の event 構造（ScheduledEvent の hostDeadline 字段）から host 時刻依存を撤去する範囲。

### 項目3: RNG 状態の保存対象外

**所在**: `Kernel/Stubs/LibC.cpp:1117` `static uint64_t g_newlibRandNext = 1u`（**host static・guest RAM 外**）。
- rand（:1121-1122）: newlib LCG `g_newlibRandNext = g_newlibRandNext * 6364136223846793005ull + 1ull`・戻り値 `(g_newlibRandNext >> 32) & 0x7FFFFFFFu`（bits 32..62・31bit・RAND_MAX 0x7FFFFFFF）。
- srand（:1127）: `g_newlibRandNext = getRegU32(ctx, 4)`（guest `$a0` を seed に・guest 入力由来）。

**保存対象外確認**: host static で guest RAM 外。save/load・ロールバック時に復元対象にならない。state-hash にも含まれない（RECOMPATIBILITY §6「含まない（未測定）: ... host static（`g_newlibRandNext`・DLmalloc host 状態・alarm host deadline）」）。seed が guest 由来なので単一 run 内では再現性があるが、状態復元・2 ノード同期では別領域として显式に扱う必要。

**注記（KI との対照）**: KI-20261126-02 line 5 の「rand() stub が newlib の 31bit ではなく 15bit を返す（#440）」は、現コード（bits 32..62・31bit・RAND_MAX 0x7FFFFFFF・:1114 コメント「newlib's rand(): a 64-bit LCG seeded with 1 that returns bits 32..62, so RAND_MAX is 0x7FFFFFFF」）と矛盾 → **15bit 問題は現ツリーで修正済み probable**（KI は 2026-11-26 時点の記述・要再確認）。残る问题是 **RNG state（g_newlibRandNext）の保存対象外**。

**保存対象への移し方**: `g_newlibRandNext` を host static から外し、save/load 対象の状態構造体（guest 可視状態または runtime state）へ移す。save 時に seed/state を保存・restore 時に復元。state-hash にも RNG state を組み込む（カバレッジ缺口解消）。

### 項目4: D1 reset 機構・SaveState/LoadState API 不在

**確認（grep・現ツリー）**: `SaveState`/`LoadState`/`restoreState`/`loadState`/`saveState` の実 API は **不在**。存在するのは読み取り専用/提示用の snapshot のみ:
- `EeScheduler::snapshot()`（:2271-2320）: `publishSnapshot()` が host mutex 下で生成する読み取り専用 debug 公開（`m_snapshot` を lock して返すのみ・復元機能なし）。
- GS `GS::snapshotVRAM()`（`gs/gs_frontend.cpp:365`）: 提示/debug 用 VRAM snapshot。
- debug panel snapshot（`ps2_debug_panel.cpp` 各所）: ImGui 表示用。
- `pcsx2gs::snapshot(path)`（`gs/gs_pcsx2_backend.cpp`）: frame.png 書き出し用。

**欠けているもの**: guest RAM・DLmalloc state・host static（rand state・stub 残り状態）・EE scheduler 状態を **戻す（restore）機能**。したがって:
- D1（同一プロセス内 3 回・reset）: **実施不能**（リセット機構不在）。
- D3（途中状態保存→復元→再実行）: **実施不能**（SaveState/LoadState 不在）。
- D4（保存→復元 100 回・漂移検出）: **実施不能**（同上）。

**範囲**: Phase 08 前に保存機構の自作が必要（RECOMPATIBILITY §5「この runtime 単体では実施不能」）。保存対象 = guest RAM/CPU context/EE scheduler/RNG 状態（host static→保存へ）・IOP/VU1/DMA（ggpo-rollback-design §12.1 で確定・要確定分は desync 検出で検証）。単一 GameState 構造体・<1.67ms 速度要件。

### 項目5: R009 試験ベースライン

**自動化状況**: `ps2xTest` に **determinism 試験は存在しない**。テスト一覧（`ps2xTest/src`）= code_generator / elf_analyzer / pad_input / ps2_audio_stream / ps2_float_semantics / ps2_gs / ps2_iop / ps2_memory / ps2_recompiler / ps2_runtime_expansion / ps2_runtime_interrupt / ps2_runtime_io / ps2_runtime_kernel / ps2_sif_dma / ps2_sif_rpc / ps2_vu / ps2_vu1 / r5900_decoder / test_function_table のみ。決定論/state-hash 試験なし（grep は 0xD2・SetD4 等の偶然一致のみ）。→ `ctest -R determinism` は対象なし。**R009 5試験は未自動化・手動（run + `[r011:state-hash]` 比較）で測る必要がある**。

**state-hash 計測装置**: `PS2X_STATE_HASH=<interval>`（`EeScheduler.cpp:34` `r011StateHashInterval()`・VBlankStart 末尾出力）。`unified_line_run.ps1:183` が `-Diag` 時 `PS2X_STATE_HASH=100` を設定。比較ツール `tools/analysis/r011_state_hash_compare.py`（在り）。

**試験現状（5試験）**:
- **D1**（同一初期状態＋同一入力・600フレーム・同一プロセス3回）: **実施不能** — リセット機構不在（項目4）。
- **D2**（別プロセス・別マシン・各3回）: **歴史的 NON_DETERMINISTIC・新鲜実測（逐次）DETERMINISTIC**。run93-95（旧ツリー・同時起動 CPU 競合）では `ram`/`ctx`/`sched` vblank 100 分歧・`eeCycle` 2600 分歧（項目1）。**2026-12-08 新鲜実測（現ツリー・同一マシン逐次別プロセス・`PS2X_SCHED_DETERMINISTIC=1`）では d2_a/b/c 3 run state-hash 19 field 全一致・verdict DETERMINISTIC**（下記「D2 新鲜実測」）。→ 逐次 D2 の blocker は解消済み。**競合 D2 も現ツリーで DETERMINISTIC（2026-12-08・gcd2_par・.114 パラレル 3 runner 同時・下記「競合 D2 実測」）— 分岐再現せず**。マシン間は未測。
- **D3**（保存→復元→同一入力再実行）: **実施不能** — SaveState/LoadState 不在（項目4）。
- **D4**（保存→復元100回・漂移0）: **実施不能** — 同上。
- **D5**（headless・描画音声無効・1フレーム step）: **実施不能** — headless fixed-step `step(frame_input)` 機構不在。現行は `PS2Runtime::run()`→`EeScheduler::run()` の host-clock 進行＋GS/vsync 別スレッド（ggpo-rollback-design §4.2 の simulation/presentation 分離未実装）。

**結論（確定・RECOMPATIBILITY §7A）**: §1（壁時計）・§2（scheduler host clock）・§3（RNG host static）の経路を客観的に塞がない限りロールバック対戦は成立しない。`PS2X_GUEST_VIRTUAL_CLOCK` 単独・`PS2X_SCHED_DETERMINISTIC` 単独では決定論性を回復しない。

### D2 新鲜実測（2026-12-08・d2_baseline_run・逐次・現ツリー）

**手法**: `docs/ai/tmp/d2_baseline.ps1` が `tools/analysis/r004/unified_line_run.ps1 -Line main -Diag -TargetVblank 1000 -RunName d2_a|d2_b|d2_c` を逐次実行（runner 1 本ずつ・直列）、比較は `tools/analysis/r011_state_hash_compare.py`。run93-95 手法の現ツリー（vendor_unified）版。

**env**: `unified_line_run.ps1` 共通 env（`:152-153` `PS2X_GUEST_HEAP_GUARD=0`・`PS2X_SCHED_DETERMINISTIC=1`）+ `-Diag`（`:181-184` `PS2X_CALLBACK_STACK_DIAG=1`・`PS2X_STATE_HASH=100`）。入力シナリオなし（`-Line main` は `PS2X_INPUT_SCENARIO` 非設定・`:214-217` は `-Line input` のみ）。

**完了確認**（終了コードのみならずログ末尾・成果物 mtime/size）: 3 run とも `reason=target-vblank`・vblank 1015/1038/1016・elapsed 1.6〜2.1 s・ログ末尾 `[run:main-loop-exit]`→`[run:game-join-done]`→`[run] exiting loop`・heap summary `guard=off`・crash なし。成果物 `scratch/runs/d2_a|b|c/`: log ~105.7〜106.3 KB・rdram.bin 33,554,432 B・frame.png ~351.8〜354.7 KB・meta.txt 357 B・scheduler.txt ~2.9 KB。更新日時 2026-12-08 21:08:24〜21:08:37。

**state-hash 比較結果**:
- d2_a vs d2_b: hashes 11/12・common_vblanks=11（100..1100）・identical_fields = 全 19 field（`ctx`・`eeCycle`・`heapEnd`・`parts_alarm`・`parts_cop0`・`parts_cop1`・`parts_cop2`・`parts_cpu`・`parts_deadline`・`parts_delay`・`parts_gpr128`・`parts_heapend`・`parts_pending`・`parts_ram`・`parts_ready`・`parts_sched`・`parts_vu0`・`ram`・`sched`）・**verdict=DETERMINISTIC・fields_first_diff={}**。
- d2_b vs d2_c: hashes 12/12・common_vblanks=12（100..1200）・identical_fields = 全 19 field・**verdict=DETERMINISTIC・fields_first_diff={}**。

**解釈**:
- 同一マシン・逐次・別プロセス・現ツリー・決定論 scheduler 有効 → guest 可視状態（state-hash 19 field）は vblank 100..1200 で完全一致。**逐次 D2 の blocker は解消済み**。
- 歴史的 D2 分歧（run93-95・`ram`/`ctx`/`sched` vblank 100）は**競合/CPU contention 依存**と解釈（run94/95 は同時起動）。現ツリーの逐次では再現しない。
- **未測**: 競合時（同時起動・CPU contention）の現ツリー決定論性・マシン間決定論性。state-hash カバレッジ缺口（RNG host static・壁時計値・DLmalloc host 状態・alarm host deadline は hash 外・RECOMPATIBILITY §6）は残る。
- capture 時点 pc は run 間で異なる（d2_a/c `0x1027a8`・d2_b `0x261410`）が、これは capture vblank の差（1015/1038/1016）によるもの。共通 vblank の state-hash は全一致。dma/gif 数も capture vblank 差（694/706/695）。状態分歧ではない。

### 競合 D2 実測（2026-12-08・gcd2_par・.114 パラレル・分岐再現せず）

**指示**: ユーザー判断（2026-12-08）で競合 D2 を実測。.114 上で複数 runner を同時起動して CPU 競合を作り、歴史的 run93-95（同時起動・CPU 競合）と同じ条件で状態ハッシュの分岐を再現するかを測定。.104 は runner を走らせない（指示・監視・分析のみ）。実装なし・サブエージェント不要（メインセッション自身で実施）。

**方法**:
- **.114 リレー（スケジュールタスク）経由**。SSH セッションはディスプレイ没有で raylib/GLFW クラッシュ（exit -1073741819・`Failed to determine Monitor`）するため、リレー機構（ディスプレイアクセスあり・gsfix_run1 で `DISPLAY: Device initialized 1920x1080` 確認済み）を使用した。
- profile `gcd2-contention`（runOnly + jobIsolation・runCommand = `powershell -NoProfile -File C:\Build\gcd2_launch.ps1`）を profiles.json に追加（backup `.bak-20261208-gcd2`・78 profiles）。
- `gcd2_launch.ps1`（`docs/ai/tmp/`・.114 `C:\Build\` 配置）が **3 runner を同時起動**（Start-Process・launch_ms=81）。各 instance は D2 env（`PS2X_STATE_HASH=100`・`PS2X_SCHED_DETERMINISTIC=1`・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_CALLBACK_STACK_DIAG=1`・pcsx2 GS backend・`PS2X_R013_TARGET_VBLANK=1000`・入力なし）。
- ジョブ `gcd2_par` 投入 → exit:0・runExit:0・completed（elapsed 5s）。.114 は 6 コア/6 logical・メモリ 28GB free。

**競合の証拠**（host-loop pacing が variation = 競合が実際に発生）:
- loop_tick（同一 vblank=1000）: gcd2_a=4800 / gcd2_b=1920 / gcd2_c=6600（3.4 倍の幅）。
- elapsed_s: a=2.609 / b=2.668 / c=1.552。
- → host loop は競合で速度が variation したが、guest 状態は不影响。

**state-hash 比較**（`r011_state_hash_compare.py`・3 ペア・log を local `scratch/gcd2/` へコピー）:
- a vs b: common_vblanks=10（100..1000）・全 19 field 一致・**verdict=DETERMINISTIC・fields_first_diff={}**。
- b vs c: common_vblanks=10（100..1000）・全 19 field 一致・**DETERMINISTIC**。
- a vs c: common_vblanks=10（100..1000）・全 19 field 一致・**DETERMINISTIC**。
- 完了確認: 3 run とも `reason=target-vblank`・vblank=1000・ログ末尾 `[run] exiting loop`・heap summary `guard=off`・`allocFailCount=0`・crash なし。成果物 `.114 C:\Build\jobs\gcd2_a|b|c\dump\`（meta.txt 356 B・rdram.bin 33,554,432 B・frame.png・scheduler.txt）@ 21:45。

**解釈**:
- **競合は run93-95 の分岐を再現しなかった**。3 runner 同時（81ms スpread・6 コア・~5s 競合）で、host-loop pacing は変化した（loop_tick 1920-6600・elapsed 1.55-2.67s）が、guest 状態（state-hash 19 field）は全共通 vblank（100..1000）で完全一致。
- **決定論 scheduler（`PS2X_SCHED_DETERMINISTIC=1`）が guest 状態を host-loop pacing から分離**ことを実証。競合は host 速度に影響するが、guest 可視状態（vblank 基準・cycle 基準）は不影响。
- 歴史的 run93-95 の分岐は現ツリー（決定論 scheduler 有効）では再現しない。run93-95 は異なる env（決定論 scheduler 無）または旧ツリー由来と解釈。
- **残る未測**: マシン間 D2（第二マシン）・より強い競合（6 コア超過 oversubscription）・より長い run（vblank 1000 超）。state-hash カバレッジ缺口（RNG host static・壁時計値・DLmalloc host 状態・alarm host deadline は hash 外）は残る。

**注記**:
- .114 profiles.json に `gcd2-contention` profile を残留（削除リスク回避・backup あり）。
- .114 ジョブ dir `gcd2_par` / `gcd2_a|b|c`（dump 含む・~105 MB）は証拠として残置。
- SSH 直接起動は .114 で不可（ディスプレイ没有 → GLFW クラッシュ）。リレー（スケジュールタスク）のみが runner を動作可能。

## 方針変更（2026-12-08・ユーザー決定）

- **P1-a（scheduler host-clock 撤去）は延期（中止ではない）**。決定論経路はすでに存在し、`PS2X_SCHED_DETERMINISTIC=1` で scheduler は cycle 基準・frame-counter 駆動となる。D2 は逐次・競合（.114 パラレル）とも **DETERMINISTIC と実測済み**（上記「D2 新鲜実測」「競合 D2 実測」）。
- VBlank 再スケジュールの `hostDeadline` chain（`EeScheduler.cpp:2697,2700`）は残っているが、**event の選択は cycle のみ**（`:2617` `{ return item.deadlineCycle <= m_eeCycle; }`）で行われている。`hostDeadline` の値が guest に見える状態へ実際に漏れているかは**未確認**。漏れが確認されれば P1-a を再開する。現時点では **P1-a の実装は行わない**。
- **P2-a（SaveState/LoadState API＋reset 機構）を先に実施する**（ユーザー指示）。目的: D1（同一プロセス内 3 回）と D4（保存→復元 100 回）が実施可能になること。実装は別タスク `2026-12-08-g3-impl-p2a-savestate-reset.md` で進行。
- 範囲外（今回）: P1-a（延期）・P1-b・P1-c・P2-b。GGPO 実装禁止・v1.1 per-vblank フックなし。メインセッション自身が実装（サブエージェント委任なし）。ランナーは .104 で同時 1 本・並列測定は .114（.104 は runner 非実行）。

## 実装計画案（提示・実装はユーザー指示待ち）

**前提（新鲜実測）**: 逐次 D2 と**競合 D2（.114 パラレル・3 runner 同時・81ms スpread）ともに現ツリーで DETERMINISTIC**（上記）。したがって「逐次 D2」「同一マシン競合 D2」の blocker は解消済み。残るは (a) **マシン間**決定論性（未測）、(b) **保存/復元**（D1/D3/D4）と RNG・壁時計の保存対象化、(c) headless step（D5）。競合 D2 は決定論 scheduler が host-loop pacing から guest 状態を分離実証（loop_tick 1920-6600 variation でも state-hash 一致）。

**修正順序と見積り（S/M/L・実装はユーザーの明示指示待ち）**:

1. **P1-a. scheduler host-clock 撤去（項目2・M〜L）** — `EeScheduler.cpp`（3353 行）の event 発火を cycle 基準のみに（`hostDeadline` 無視/除去・`:2659-2660` host ゲート撤去）・late-vblank `hostBase=now` 再アンカー除去（`:2709-2715`）・`waitForEvent` の host-clock `wait_until`（`:3134`）を cycle 基準化。`PS2X_SCHED_DETERMINISTIC=1` は選択・待機の cycle 基準化を一部提供するが、**競合耐性には host-clock 依存の完全撤去が必要**。影響: 競合時 D2・マシン間 D2。回帰 run 必須（核心 scheduler）。
2. **P1-b. 壁時計の仮想化（項目1・M）** — guest 可視 clock 値を全経路で仮想 clock（決定論的・cycle/vblank 基準）へルーティング: `CD.cpp:533`・`MemoryCard.cpp:783/830`・`Syscalls/Helpers/Runtime.h:213/189-196`・`ps2_vfs.cpp:278/160-166`・IOP `iop_cdvd.cpp:52`。`std::time(nullptr)` / file mtime フォールバックを除去または決定論フラグでゲート（既存 `PS2X_GUEST_VIRTUAL_CLOCK` ゲート拡張）。影響: 壁時計由来 guest RAM 書き込みの決定論化。
3. **P1-c. RNG 状態の保存対象化（項目3・S〜M）** — `g_newlibRandNext`（`LibC.cpp:1117` host static）を runtime state 構造体へ移し、save/restore 対象・state-hash 組み込み。影響: 保存/復元・2 ノード同期での RNG 再現性・state-hash カバレッジ。
4. **P2-a. SaveState/LoadState API + リセット機構（項目4・L・最大 piece）** — 単一 GameState 構造体（guest RAM / CPU context（GPR/VFPU/COP0/1/2・delay）/ EE scheduler / DLmalloc state / IOP / VU1 / DMA / RNG 状態）の save/restore + reset。復元目標 <1.67ms（ggpo-rollback-design §12.1）。既存 snapshot（`EeScheduler::snapshot()` `:2271`・GS `snapshotVRAM()`）は読み取り専用・復元機能なしのため自作が必要。影響: D1/D3/D4 の実施可否・GGPO ロールバック基盤。
5. **P2-b. headless fixed-step（項目5 / D5・L）** — simulation/presentation 分離（ggpo-rollback-design §4.2）の `step(frame_input)`（描画・音声無効・固定 step）。現行は `PS2Runtime::run()`→`EeScheduler::run()` host-clock 進行 + GS/vsync 別スレッド。影響: D5。

**検証順序**: P1-a/b/c 後 → 競合 D2・マシン間 D2 再測。P2-a 後 → D1/D3/D4。P2-b 後 → D5。R009 5試験ゲート（`docs/TEST_STRATEGY.md`）。

**注記・制約**:
- **競合 D2** は .114 パラレル（3 runner 同時・81ms スpread・6 コア）で実測済み・DETERMINISTIC（分岐再現せず）。local「runner 同時 1 本」制約は回避済み（.114 リレー経由・.104 は runner 非実行）。SSH 直接起動は .114 でディスプレイ没有のため不可（GLFW クラッシュ）・リレー（スケジュールタスク）のみ動作。
- **マシン間 D2** は第二マシン不要（現環境では未測・remote job で代替可か要検討）。
- P1（決定論強化）と P2（保存/復元）はほぼ独立だが、保存/復元の正当性は決定論状態に依存するため P1 先行が安全。並行 development も可。
- **実装はユーザーの明示的開始指示待ち**。この計画案は提示のみで実施しない。

## Verification

- **D2 新鲜実測（2026-12-08・d2_baseline_run・exit:0・elapsed 15 s）**: launcher `docs/ai/tmp/d2_baseline.ps1`（`unified_line_run.ps1 -Line main -Diag -TargetVblank 1000 -RunName d2_a|b|c` 逐次 + `r011_state_hash_compare.py`）。env: `PS2X_SCHED_DETERMINISTIC=1`・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_STATE_HASH=100`・`PS2X_CALLBACK_STACK_DIAG=1`（`unified_line_run.ps1:152-153,181-184`）。
  - 完了確認: 3 run とも `reason=target-vblank`・vblank 1015/1038/1016・ログ末尾 `[run] exiting loop`・guard=off・crash なし。成果物 `scratch/runs/d2_a|b|c/`（log ~105.7〜106.3 KB・rdram.bin 33,554,432 B・frame.png ~351.8〜354.7 KB・meta.txt 357 B）@ 2026-12-08 21:08:24〜37。
  - 判定: d2_a vs d2_b → **DETERMINISTIC**（common vblank 100..1100・19 field 全一致・`fields_first_diff={}`）・d2_b vs d2_c → **DETERMINISTIC**（common vblank 100..1200・19 field 全一致・`fields_first_diff={}`）。
  - 解釈: 逐次 D2 blocker 解消。歴史的分歧（run93-95）は競合依存と解釈。マシン間・state-hash カバレッジ缺口は未測/残存。
- **競合 D2 実測（2026-12-08・gcd2_par・.114 パラレル・exit:0・elapsed 5s）**: profile `gcd2-contention`（runOnly+jobIsolation・runCommand=`gcd2_launch.ps1`）+ `docs/ai/tmp/gcd2_launch.ps1`（3 runner 同時起動・launch_ms=81）。env: `PS2X_STATE_HASH=100`・`PS2X_SCHED_DETERMINISTIC=1`・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_CALLBACK_STACK_DIAG=1`・pcsx2 GS・target 1000。
  - 競合の証拠: loop_tick 4800/1920/6600（vblank 1000 に対し 3.4 倍 variation）・elapsed 2.609/2.668/1.552 → host-loop pacing が variation（競合発生）。
  - 判定: a vs b / b vs c / a vs c 全 **DETERMINISTIC**（common vblank 100..1000・19 field 全一致・`fields_first_diff={}`）。完了確認: `reason=target-vblank`・vblank=1000・`[run] exiting loop`・guard=off・crash なし。成果物 `.114 C:\Build\jobs\gcd2_a|b|c\dump\` @ 21:45。
  - 解釈: **競合は run93-95 分岐を再現せず**。決定論 scheduler が guest 状態を host-loop pacing から分離実証。マシン間・強い競合・長い run は未測。
- **項目1〜4 のコード grounding**: 調査結果 §§項目1-4 参照（wall-clock 経路・scheduler host-clock・RNG host static・SaveState/reset 不在をコード path・値・ゲートで特定）。
- **項目5（R009 5試験）**: D2 逐次 = DETERMINISTIC（新鲜実測・上記）。D1/D3/D4 = 実施不能（reset/SaveState/LoadState 不在・項目4）。D5 = 実施不能（headless fixed-step 不在・項目5）。Automated determinism tests 不在（`ps2xTest/src` に該当なし・`ctest -R determinism` 対象なし・手動 run + state-hash 比較で測定）。
- **実装計画案**: 提示済み（P1-a/b/c → P2-a/b・見積り S/M/L）。実装はユーザー指示待ち・未実施。

## D3/D5 状態記録・G3 判断（2026-12-09 ユーザー決定）

- **ユーザー決定: D3/D5 は維持（クローズしない）**。「P2-b なしでは実施不能」という既知のギャップとして残す。**「合格」としない**。
- **D3**（保存→復元の一致）: SaveState/LoadState は P2-a で導入済み（項目4 の旧記述「実施不能 — SaveState/LoadState 不在」は superseded）。ただし復元一致の検証には制御可能な再実行が必要で、headless `step(frame_input)` がないと実施できない → **実施不能（P2-b 要）**。
- **D5**（headless・描画音声無効・1フレーム step 検証）: headless fixed-step `step(frame_input)` 機構不在 → **実施不能（P2-b 要）**。
- **現状**: D1 PASS（3×600・drift=0）・D2 DETERMINISTIC（逐次＋競合・P2-a 後 3run 再確認済み）・D4 PASS（100×100・drift=0）。D3/D5 = 実施不能（P2-b 要）。
- **2026-12-09 11:55 ユーザー決定: GGPO 実装を進める（P2-b を含む）**。以前の「G3 を D1/D2/D4 で十分とするか P2-b 実施かは GGPO 判断と一緒に決める」は **P2-b 実施**に確定。旧「P2-b 範囲外・GGPO 実装禁止」は **superseded**。
- D3 状態（2026-12-09 更新）: D3 driver は §14.4 で実装済み（runGapTest）＋FAIL 残留（drift=3・サブシステム巻き戻し欠落・eeCycle 同一＝状態内容乖離）。行185-187 の「実施不能」は §14.4 以前の記録（here superseded）。P2-b（サブシステム save/restore）が解消対象・Stage 1（RPC/SIF/audio）実装進行中。D3/D5 は閉じない（実装後re検証）。
- 範囲（2026-12-09 11:55 更新）: **P2-b・GGPO 実装は範囲内**（旧「P1-b/P1-c/P2-b 範囲外・GGPO 実装禁止」は superseded）。P1-a は延期のまま（実装しない）。P1-b・P1-c は範囲外のまま。v1.1 per-vblank フックなし。
