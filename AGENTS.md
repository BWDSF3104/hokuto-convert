# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

## 共通規約

言語・分かりやすい説明・実装開始ゲート・ターミナル安全・コマンド実行ルール・正典ツール（`bin/`）・コード検証の共通条・Memory Bank 運用・Git 規約は global 正典 `AGENTS.md`（`C:\Users\fujim\.config\kilo\AGENTS.md`）を参照。このファイルにはプロジェクト固有項目のみ記載する。

## 続行手順（作業の入口）

1. `docs/ai/current-task.tsv` を読む（アクティブタスクと `next_action`。更新は canonical `task_manager`）
2. 本ファイル §「重要事項（本ファイルへ直接記載する必須情報）」で現在の blocker・必須住所・禁止事項・実行コマンドを確認する
3. 対象別の入口:
   - R010 heap blocker: 本ファイル §「R010 G1 blocker 調査の導線」→ `docs/ai/reference/guest-heap-allocator-layout.md`
   - R004 dispatch candidate loop / 現在 blocker `0x1fca30`: 本ファイル §「R004 dispatch candidate loop 現在の計画」→ `docs/ai/reference/r004-dispatch-candidate-loop.md`
   - PS2Recomp 環境の再構成・再ビルド・L1〜L3 再現: `docs/ai/reference/ps2recomp-scratch-environment.md`
   - Ghidra 解析（headless・スクリプト・MCP 判断）: `docs/ai/reference/ghidra-ee-environment.md`
   - 素材・アセット形式の実測値: `docs/RESEARCH_RESULTS.md` §5、`docs/ai/reference/hokuto-data-sources.md`
   - 検証手順とゲート G1〜G4: `docs/TEST_STRATEGY.md`、`docs/PROJECT_SPEC.md` §11
   - ISO・BIOS 入力パス: `docs/ai/reference/external-input-paths.md`
   - 未解決の一覧: `docs/ai/backlog.md`
4. 恒久スクリプトは `tools/analysis/`、解析設定（TOML）は `tools/analysis/config/`。`docs/ai/tmp/` と `scratch/` は使い捨て（正典引用禁止）
5. 記録の更新規則は `docs/ai/rules/canonical-pointer-rule.md`。導線の検査は `python tools/analysis/agents_pointer_check.py`

## 正典ポインタの規則（本プロジェクト固有）

詳細: `docs/ai/rules/canonical-pointer-rule.md`。

- **アーカイブ・削除されるファイルを正典にしない。** 恒久事実・判断・手順はアーカイブされない場所へファイルを作成し、そこへポインタを張る。task / KI は「状態の記録」としてのみ参照し、技術的根拠の正典として引用しない。
- **重要な情報は本ファイルへ直接記載する。** 続行時に必ず必要になる住所・値・禁止事項・実行コマンドはポインタだけにしない（下の「重要事項」）。
- 一時成果物（ログ・ビルド出力・スクラッチスクリプト）は再構成可能なものとして扱い、再現手順を恒久ファイルへ書く。

| 恒久（正典として可） | アーカイブ・削除対象（正典引用禁止） |
|---|---|
| `AGENTS.md` | `docs/ai/tasks/`（tsv 未参照 AND mtime 14 日以上で `docs/ai/tasks/archive/` へ） |
| `docs/PROJECT_SPEC.md`・`docs/BASIC_DESIGN.md`・`docs/ARCHITECTURE.md`・`docs/RESEARCH_RESULTS.md`・`docs/RECOMPATIBILITY.md`・`docs/GAME_MECHANICS.md`・`docs/GRAPHICS.md`・`docs/NETWORK.md`・`docs/TEST_STRATEGY.md` | `docs/ai/known-issues/`（解決時に `docs/ai/known-issues/archive/` へ） |
| `docs/ai/reference/`（常設参照） | `docs/ai/tmp/`（7 日以上更新なしで削除） |
| `docs/ai/rules/`（プロジェクト固有の恒久ルール） | `scratch/`・`output/`（.gitignore） |
| `docs/ai/decisions/`（作成後不変。変更は新ファイル＋旧冒頭に `**Superseded by**`） | `research/extracted/`・`external/`（.gitignore） |
| `docs/ai/architecture.md`・`docs/ai/backlog.md`・`docs/ai/memory-bank-guide.md`・`docs/ai/workflows.md` | |
| `tools/analysis/`（恒久スクリプト・git 追跡対象） | |

## 重要事項（本ファイルへ直接記載する必須情報）

### 現在の G1 blocker（2026-11-28 更新）

- **heap / record manager 系の旧 blocker は解消**（run91 実測）。record manager pool が生成され `sub_001CDD40` の無限循環は観測されない。`[r010:walk] idx=... pool=0xac88e0 ptr=...` が successor walk で続き、`vsync=11523` まで進行（2026-11-28 run91）。
- 解消の実際の原因解決は **案 B 相当**: `kGuestHeapHardLimit = 0x02000000`（`ps2_runtime.cpp:95`）と `kAsyncCallbackStackFloorLimit = 0x01F00000`（`:96`）、`kDefaultGuestHeapEnd = 0x02000000`（`System.cpp:575,615`）。scratch vendor と tracked snapshot の両方で実測確認済み。旧値 `0x01F00000` 記述は superseded。
- 残る検証課題: heap 終端と async callback stack の余裕。run91 実測（抜粋）`[r010:heap-watermark] addr=0x39b100 size=0x42000 allocEnd=0x3dd100 callbackTop=0x1fdc000 gap=0x1bfef00` / `[r010:stack-watermark] callbackTop=0x2000000 maxAllocEnd=0x0 floor=0x1f00000 gap=0x2000000`。最終 margin は `[r010:heap-callback-summary]` 確定後に恒久観測表 `docs/ai/reference/guest-heap-allocator-layout.md` §7 へ転記し、run 単位の値は状態の記録側（`docs/ai/tasks/2026-11-28-hokuto-audit-remediation.md`）にのみ置く。
- guard の現状: `allocateGuestBlockLocked` は `allocEnd > callbackTop` を **検出専用**でログする（抑止しない）。抑止は `PS2X_GUEST_HEAP_GUARD=1` の実験 flag。
- 数値の**単一算出元**: `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` の検証値（要求終端 `0x1FCB180` / 不足量 `0xCB180` / 上限 `0x2000000` での余裕 `0x34E80`）。他資料へ転記せずこの decision へ参照を張る。
- 未解消のまま残る技術的根拠: ゲスト dlmalloc `malloc`（`0x119CB8`）と `sys_alloc`（`0x119A60`）が PS2Recomp の host stub（`ps2_stubs::malloc_r` / `ps2_stubs::malloc_extend_top`）へ差し替えられている事実。根拠: `docs/ai/reference/guest-heap-allocator-layout.md`・`docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`。
- **現行 blocker は R004 dispatch 側**（下記 §R004）。

### R004 dispatch candidate loop 現在の計画（2026-11-29 run108 更新）

- 現行 cycle: R004 scheduler dynamic dispatch の未登録 handler を候補化して登録し、blocker を進める実験。
- 通過済み blocker: `0x247150`, `0x1fff80`, `0x23f800`, `0x24f790`, `0x1fca30`, `0x1e2ad0`, `0x23a330`, `0x2472c0`。combined applied set `runner_config/harvest/r004_candidates_diag49_59_applied.txt` = `candidate_count=86` / `block_count=82` / `func_start_count=4` / verdict PASS。`0x23f6f0` は一時 apply したが run105/106 で初期 access violation 後に revert 済み。
- 現行 blocker `0x2472c0` は apply / run103 通過済み（generated part_011 の `case 0x2472c0u` / `label_2472c0`、register slot `335022`。raw candidate audit PASS。combined audit PASS。tracked snapshot audit PASS）。diag60 build 完了（exe 56,470,528 bytes @ 2026-11-29 07:49:25）。run103 baseline 完了（`exit:0` / 15分47秒 / log `1,059,073` bytes @ 2026-11-29 08:19:18 / `last_pc=0x23f6f0` / heap summary 同一）。run104 scheduler deterministic 完了（`exit:0` / log `1,016,281` bytes @ 2026-11-29 08:32:36 / `tick=6360` / `last_pc=0x23f6f0` / heap summary 同一）。次候補 `0x23f6f0` は harvest / 一時 apply した（generated part_010 の `case 0x23f6f0u` / `label_23f6f0`、register slot `327098`、symbol `sub_0023F5D0_0x23f5d0`。raw candidate audit PASS。combined audit PASS。tracked snapshot audit PASS）。diag61 build 完了（`exit:0` / exe 56,471,040 bytes @ 2026-11-29 09:04:35）。run105 baseline 失敗: status `exit:-1073741819`（0xC0000005 access violation）、log `490` bytes @ 09:29:48、末尾は `WARNING: GLFW: Failed to determine Monitor to center Window` で `[r004:diag] missing-stop-limit=1` 以前で停止。run106 retry も同一 failure: status `exit:-1073741819`、log `490` bytes @10:01:57。`0x23f6f0` 通過は未確認、harvest candidate_count=0、heap summary 未取得。scheduler host-clock 固定 env `PS2X_SCHED_DETERMINISTIC` を git 管理外 scratch の `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/EeScheduler.cpp` に追加済み。diag62 revert-diag61 build 完了（scratch vendor だけで `0x23f6f0` revert / exe 56,470,528 bytes @ 2026-11-29 10:08:27）。run107 revert baseline 完了（`exit:0` / 12分33秒 / log `1,026,765` bytes @10:26:11 / `last_pc=0x23f6f0` / heap summary 同一）。run107 harvest: `0x23f6f0` `REGISTER_BLOCK_ENTRY` / registered=False。candidate登録と初期access violationの相関は強いが、初期停止地点の正確な原因は未確定。local tracked snapshotは診断として revert 済み、GitHub HEADの candidate commitは保留判断として維持。diag63 build完了後の run108 `r010_diag63_runner_guard0_diag` は `exit:0` / elapsed `16分2秒` / log `1,063,014` bytes @ `2026-11-29 14:43:17` / `tick=6360` / `last_pc=0x23f6f0` / `RA=0x280dd4` / heap summary同一、harvestは `scratch/r004_candidates_diag63_run108.txt` で `candidate_count=1` / `REGISTER_BLOCK_ENTRY`。R010 guard regression は PASS。
- 追加監査P0-1の scratch vendor heap境界修正は作業済み: `reserveAsyncCallbackStack()` / `excludeAsyncCallbackStackRange()` は `m_guestHeapMutex` → `m_asyncCallbackStackMutex` の順でlockし heap used blocks overlapを検査してreject。`guestRealloc()` の隣接free拡張はcallback top overlapを検査し、既定はobserve allow、`PS2X_GUEST_HEAP_GUARD=1`ではskip後に新規確保へ遷移。拡張observeはalloc countを水増ししない。unit testsは `PS2X_GUEST_HEAP_GUARD=0` / `PS2X_GUEST_HEAP_GUARD=1` の両方で `529/529 PASS`、diag63 build と runner regression run108 も完了済み。
- `0x23f6f0`静的解析: generated `sub_0023F5D0_0x23f5d0` 内のlabel_23f6f0は `0x280dcc` の `jalr $v1` で返ってくる handlerと整合し、callee targets `0x20d090`, `0x1cf990`, `0x238480`, `0x1ce2d0`, `0x1cedc0`, `0x1ce130`、return target `0x280dd4` は登録済み。run105/106の停止はDISPLAY初期化以前のため、0x23f6f0実行起因は未確定。
- `0x23f6f0` A/B隔離 helper: `tools/analysis/r004/r004_candidate_isolation_apply.py`。mode は `none` / `generated` / `register` / `both`。`register` 単体は table だけ先行登録して wrong prologue へ落ちる可能性が高いので `generated` -> `both` を先に確認する。
- 追加 remote task: `docs/ai/tasks/2026-11-30-parallel-crash-safe-investigation.md`。現行 runner/build を保護し、静的解析・過去実験比較・WER/WinDbg準備だけを進める。一時報告は `scratch/parallel_review/parallel-crash-safe-review-2026-11-30.md`（状態の記録・恒久正典引用禁止）。
- WinDbg クラッシュ解析の恒久手順: `docs/ai/reference/windbg-ps2recomp-crash-analysis.md`。native RIP と guest PC を分離し、EXE / PDB / MAP の対応確認を必須とする。
- 2026-11-29 16:00時点: PDB付きRelease probe build `r012_pdb_probe_build_diag64` は `exit:0` / elapsed `59分4秒` で完了。成果物: `scratch/build/PS2Recomp_release_pdb/ps2xRuntime/Release/ps2EntryRunner.exe` `56,139,776` bytes @ `16:00:38`, `.map` `34,878,021` bytes @ `16:00:39`, `.pdb` `163,172,352` bytes @ `16:00:39`。boot probe phase logs は `before-initialize` / `after-initialize` / `after-loadelf` / `before-run` すべて `exit:0`。初期 AV は初期化・ELF load 以前ではなく `run()` 以降の可能性が高い。
- PDB component pair 2 run 完了: `r013_pdb_statepair_diag64` / candidate `none` / `PS2X_SCHED_DETERMINISTIC=1`。run1 `1,036,656` bytes @ `16:16:00`, run2 `1,033,341` bytes @ `16:27:31`, compare `verdict=DETERMINISTIC`, `fields_first_diff={}`。次は PDB exe で `generated` / `both` 隔離 build/run を実施し、`0x23f6f0` 初期 AV の切り分けを進める。
- `r014_pdb_generated_diag64` 完了: generated candidate B1 (`case=True label=True register=False`) build `exit:0`。B1 exe の boot phases は 4段階 `exit:0`。A/B1 の WinDbg 用 artifacts は `scratch/debug_artifacts/A_none` と `scratch/debug_artifacts/B1_generated` に original filename で保全済み。
- B1 full run 完了: `r015_pdb_b1_diag64_run` / `exit:0` / log `1,044,424` bytes @ `17:44:40`。A baseline state compare は `verdict=DETERMINISTIC` / `fields_first_diff={}`、harvest は `0x23f6f0` 1件 `REGISTER_BLOCK_ENTRY` / `case=True label=True register=False`。B1 generated-only では初期 AV 再現なし。
- B3 both build 完了: `r016_pdb_both_diag64` / `exit:0` / elapsed `3時間30分45秒` / audit `case=True label=True register=True mode=B3`。成果物は exe `56,140,800` bytes, pdb `172,257,280` bytes, map `34,877,825` bytes @ `18:33:19`。B3 artifacts を `scratch/debug_artifacts/B3_both` に保存。B3 boot phases は 4段階 `exit:0`。
- B3 full run 完了: `r017_pdb_b3_diag64_run` / `exit:0`。初期 AV 再現なし。`0x23f6f0` dispatch 以降が進行し、blocker は `0x2394a0` へ前進。trace は `... -> 0x23f6f0 -> 0x20d090 -> ... -> 0x2394a0`、末尾 `Game thread returned. PC=0x2394a0 RA=0x280e2c`。
- 次 candidate `0x2394a0` を scratch vendor へ apply 済み（generated part_010 `case 0x2394a0u` / `label_2394a0`、register 1行）。raw audit PASS。`r018_pdb_diag67_candidate_2394a0_build` 完了: `exit:0` / elapsed `42分46秒`。diag67 exe の boot phases は 4段階 `exit:0`。diags67 artifacts は `scratch/debug_artifacts/diag67_23f6f0_2394a0` に保存。diag67 full run 完了: `exit:0` / `last_pc=0x24f680` / heap summary 同一。次 candidate `0x24f680` apply / audit 完了。`r020_pdb_diag68_candidate_24f680_build` 完了: `exit:0` / elapsed `58分26秒`; artifacts `exe 56,145,408` bytes @ `2026-11-30 03:48:39`, map `34,877,828` bytes @ `03:48:40`, pdb `172,257,280` bytes @ `03:48:40`。diag68 boot phases 4段階 `exit:0`。artifacts を `scratch/debug_artifacts/diag68_24f680` に保存。diag68 full runner `diag68_24f680_run` 実行中。
- run96 完了確認: `exit:0` / elapsed `13分4秒` / log `1,030,822` bytes @ 2026-11-29 05:52:49 / `last_pc=0x1fca30` / heap summary: `heapEnd=0x1fcb180` / `callbackTop=0x1fd8000` / `minGap=0x10e80` / `allocFailCount=0` / `guardHits=0`。
- diag57 determinism runs: run97 baseline / run98 virtual / run99 baseline repeat / run100 virtual repeat 完了。同一 env 反復（run97 vs run99、run98 vs run100）で `ram` / `ctx` / `sched` が vblank100分歧。virtual-clock 単独では决定論性を回復しない。R004 は `0x2472c0` apply / audit / snapshot 完了。combined applied set は 87 件 PASS。diag60 build 完了、run103 baseline 完了、run104 scheduler deterministic 完了。diag60 state-hash compare: run103 vs run104 で `ram` / `ctx` / `sched` は vblank100分歧、`eeCycle` は vblank2400分歧、一致 field は `heapEnd` のみ、verdict NON_DETERMINISTIC。scheduler deterministic 単独では决定論性を回復していない。同一 env scheduler on 反復は未実施。
- 恒久手順の正典: `docs/ai/reference/r004-dispatch-candidate-loop.md`
- Snapshot 正典 rule: `docs/ai/rules/r004-snapshot-canonical-source-rule.md`
- Runner watch 正典 rule: `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。次回以降の runner watch JSON は `progress.stallSeconds:null` と `logStallSeconds:300` を既定で含める。
- 低 FPS 制約: GS raster 律速が主因候補。GS 実処理・DMA/GIF/VIF・frame buffer 診断を無効化して FPS を稼ぐ方針は取らない。
- 実行中 runner/build を理由なく停止しない。完了判定は status だけでなく log 末尾と成果物の更新日時・サイズを併せて見る。
- candidate iteration は fast control build `scratch/build/PS2Recomp` を既定とし、candidate ごとに `scratch/build/PS2Recomp_release_pdb` を再ビルドしない。PDB track はクラッシュ解析・native 検証が必要と判断したときだけ構築する。方針正典: `docs/ai/decisions/2026-11-30-candidate-build-dual-track.md`。

### 必須住所

| 項目 | 値 |
|---|---|
| gp | `0x304070` |
| ELF segment | `0x100000 .. 0x39B100`（filesz `0x1FC380`・memsz `0x29B100`） |
| game allocator 制御 block | `0x3088D0` base / `0x3088D4` end / `0x3088D8` size / `0x3088DC` used / `0x3088E8,EC,F0` free list `{tail,head,count}` / `0x3088F4,F8,FC` used list |
| game allocator 関数 | `func_11F210`（確保）/ `func_11F530`（= `func_11F210(size, 0x20)`）/ `func_11F570`（初期化・要求 `0x1700000`）/ `func_11F540`（破棄）/ `func_11EB00`（残容量） |
| dlmalloc state | `0x2C7ED8`。bins base `0x2C81D8`。**top = `[0x2C81E0]`**・top size = `[top+4] & ~3`。self 参照 `[0x2C81C8] = 0x2C7ED8`。`0x2C81CC` は top ではない |
| dlmalloc 関数 | malloc `func_119CB8`（0x119CB8..0x11A3A0）/ memalign `func_1196E0`（0x1196E0..0x119A08。`0x119830` / `0x119858` はその内部 PC）/ sys_alloc `func_119A60` / lock `func_11A7C0` / unlock `func_11A818` / hbrk `func_11C270` / sbrk `func_102E60`。**malloc と sys_alloc は実ビルドではスタブ化されている** |
| sbrk cursor | `[0x2C4B0C]` = `0x39B100`（ELF 静的値） |
| syscall wrapper | `0x3D SetupHeap` = `func_1026E0@0x102734`（起動時は `sub_00100008@0x1001e4`）/ `0x3E EndOfHeap` = `func_102740@0x102744` |
| record manager | slot `gp-0x7BB0` = `0x2FC4C0`。record 236 bytes。`sub_001CE6D0(idx) = pool + idx*236`。link `+0x5E` parent / `+0x60` first child / `+0x62` next sibling |
| 移植側 heap 上限 | `kDefaultGuestHeapEnd = 0x02000000`（`scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp:575,615`）かつ `kGuestHeapHardLimit = 0x02000000`（`ps2_runtime.cpp:95`）。async callback stack floor は `kAsyncCallbackStackFloorLimit = 0x01F00000`（`ps2_runtime.cpp:96`）。`EndOfHeap` は `guestHeapLimit()` を返す。`configureGuestHeap` は end を base と同じ値に初期化し、実際の単一ブロックは初回 `guestMalloc` の `ensureGuestHeapInitializedLocked` で作られる |
| 初期化順序（変更禁止） | `sub_00123020`: `0x1230b4` heap init → `0x1230ec` request init → `0x123120` retry loop → `0x1231d4` record manager |

### 禁止事項（この調査）

症状回避だけの修正（`sub_001CDD40` の loop 回避、NULL manager を仮オブジェクトで埋める、callback 強制実行）／初期化順序の変更／heap 容量の根拠なき増量／allocator・runtime の大規模改修／生成済み guest コード・ELF・IRX の変更。修正実施は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` に対する判断後。

### 実行コマンド

```text
cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner *> scratch\build_<slug>.log
& "scratch\build\PS2Recomp\ps2xRuntime\Release\ps2EntryRunner.exe" "scratch\extracted\SLPM_666.60" *> "scratch\ps2EntryRunner_run<NN>_<slug>.txt"
python tools/analysis/agents_pointer_check.py
```

## フェーズと実装ゲート（本プロジェクト固有）

- Phase 00〜05 は調査フェーズ。許可される作成物と実際の置き場:
  - 解析報告: `docs/RESEARCH_RESULTS.md`、`docs/RECOMPATIBILITY.md`、`research/iso/`、`research/elf/`、`research/ps2recomp/`、`research/pcsx2/`、`research/atomiswave/`、`research/reports/`（`research/extracted/` は .gitignore 対象）
  - 解析スクリプト: 恒久は `tools/analysis/*.py`（git 追跡対象）。`docs/ai/tmp/` は使い捨て（7 日以上更新なしで削除・正典引用禁止）。一覧は `docs/ai/reference/guest-heap-allocator-layout.md` §8
  - 記録: `docs/ai/`（ファイル構成の正典 `docs/ai/memory-bank-guide.md`）
  - `tools/` は現在空（未作成）
- **Phase 06 以降（ゲーム本体・ランタイム・ネットコードの本実装）は、ユーザーの明示的な実装開始指示があるまで開始しない。** 方式選定（Phase 05）まで大規模実装に進まない。ゲート定義の正典: `docs/PROJECT_SPEC.md` §11「開発工程・ゲート」・§14「Kilo Code 自律開発ルール」・§16「最初のマイルストーン（MVP）」、`docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`、`docs/ai/decisions/2026-11-26-research-phase-iso-gated.md`。
- 各 Phase は客観的な完了条件とテスト結果を要求する。ビルド成功だけで完了扱いしない。検証手順の正典: `docs/TEST_STRATEGY.md` §「Phase 別の検証コマンド」・§「記録」。
- ゲート G1〜G4 の定義と現状の合否: `docs/RESEARCH_RESULTS.md` §9 のゲート指定行、`docs/TEST_STRATEGY.md` §「決定論性 5 試験（Phase 08 ゲート・G3）」・§「ロールバック試験（Phase 09）」・§「状態ハッシュ」。G1 相当の現 blocker: `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`、`docs/ai/known-issues/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`。
- Phase 02 の PS2Recomp 適合性評価: `docs/RECOMPATIBILITY.md`。適合性が低ければ無理に採用しない。

## 入力データと著作権境界

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない。ユーザー指定のローカルパス（`external/` は .gitignore 対象）から読み込む。待受パスの正典: `docs/ai/reference/external-input-paths.md`。
- .gitignore の該当規則（実ファイル `.gitignore`）: `external/`、`research/extracted/`、`*.iso`、`*.bin`、`*.chd`、`scratch/`、`output/`、`docs/ai/tmp/`、`build/`、`vendor/**/build/`、`imgui.ini`。
- PS2Recomp が生成する C++（原作実行コードの派生物）もリポジトリへコミットしない。生成物の置き場は `scratch/ps2recomp_out_skip/` と `scratch/build/PS2Recomp/`（git 外）。コミットするのは解析設定・報告・独自実装コードのみ。
- 公開・配布前に著作権・商標・素材の利用許諾を確認する（技術的実現性とは別に扱う）。注意事項の正典: `docs/PROJECT_SPEC.md` §17「注意事項」。

## コード検証（本プロジェクト）

- Python 解析スクリプト変更後: `python <script.py>`。恒久スクリプトの置き場は `tools/analysis/`（git 追跡）。R010 heap 調査で使う正典スクリプト: `tools/analysis/r010_elf_heap_base.py`、`tools/analysis/r010_elf_malloc_state.py`、`tools/analysis/r006_dump_func_disasm.py`、`tools/analysis/r006_callers.py`、`tools/analysis/r010_gp_slot_refs.py`、`tools/analysis/r010_syscall_wrappers.py`、`tools/analysis/agents_pointer_check.py`。出力は `scratch/*.txt`（一時）。
- PowerShell スクリプト変更後: `pwsh -NoProfile -File <script.ps1>`。
- PS2Recomp / `ps2EntryRunner` の現行ビルドコマンド（Phase 06 前の scratch 運用）: `cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner`。生成物: `scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe`。パッチ適用範囲の判断記録: `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md`。
- C++ 本実装開始後（Phase 06〜）: CMake/Ninja の build・`ctest`。プリセット名は Phase 06 開始時に確定して本ファイルと `docs/TEST_STRATEGY.md` §「Phase 別の検証コマンド」へ追記する。
- 決定論性テスト（Phase 08・G3）: 手順の正典は `docs/TEST_STRATEGY.md` §「決定論性 5 試験（Phase 08 ゲート・G3）」・§「状態ハッシュ」。適合性評価の正典は `docs/NETWORK.md` と `docs/RECOMPATIBILITY.md`。未解決ギャップの状態記録は `docs/ai/known-issues/KI-20261126-02-ps2recomp-determinism-gaps.md`（解決時 archive へ移動されるため技術的根拠の正典にしない。根拠は `docs/RECOMPATIBILITY.md` 側へ転記する）。合格まで対戦の本実装を進めない。
- 検証結果の記録場所: 各タスクファイルの Verification 節（`docs/ai/tasks/`）。コマンド・結果・経過時間を記録し、`docs/ai/current-task.tsv` は canonical `task_manager` で更新する。

## 実行環境・ビルド運用（本プロジェクト固有）

- PCSX2 を調査に使う場合は、ローカルエージェントが GPU を占有しているため GPU アクセラレーションやハードウェアレンダリングを有効にしない。CPU/software レンダリングで動作させる。詳細: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`。
- PS2Recomp や `ps2EntryRunner` の再ビルド、runner 実行のような長時間コマンドは foreground で待たず、Kilo の `background_process` の `start` で開始する。監視で待機せず、完了確認は後で `status` / `logs` / `scratch/` のログで行う。詳細: `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md`。
- ユーザーが示したやり方の指示は `docs/ai/decisions/YYYY-MM-DD-<slug>.md` に 1 指示 1 ファイルで記録し、下の表で行を追加する（文言だけの記録は禁止。必ず実ファイルパスを本ファイルから引く）。

| ユーザー指示の内容 | 記録の正典 |
|---|---|
| PCSX2 は CPU/software レンダリングのみ（GPU アクセラレーション無効） | `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md` |
| 長時間ビルド・runner 実行は foreground で待機しない（`background_process` の `start`） | `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md` |
| ISO 受領まで Phase 02 以降をゲートし、調査順序を守る | `docs/ai/decisions/2026-11-26-research-phase-iso-gated.md` |
| ISO・BIOS の待受パスは指定パスから読む | `docs/ai/reference/external-input-paths.md` |
| PS2Recomp は `scratch/` 内の patch 適用に限定し、本家リポジトリは変更しない | `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md` |
| R010 は callback stack 隔離実験まで許可（機能修正は行わない） | `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md` |
| R010 heap 確保失敗は原因特定と修正案提示まで（修正は判断後） | `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` |
| 方式 B 暫定・フォールバック C・追加候補 D は承認待ち。ゲート G1〜G4 を守る | `docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md` |
| Ghidra はプロジェクト外 `S:\AppS\Ghidra_PS2` に分離し、グローバル環境を変えない | `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md` |
| `osdsrc` payload copy base は静的方針で扱い推測修正しない | `docs/ai/decisions/2026-11-26-osdsrc-payload-copy-base-static-policy.md` |
| R004 runner source は vendor scratch を編集元、main snapshot を正典とし、snapshot 出力先だけへ恒久物を置かない | `docs/ai/rules/r004-snapshot-canonical-source-rule.md` |

## 静的解析環境 Ghidra / PS2 Emotion Engine（本プロジェクト固有）

- 導入済み: Ghidra 12.2 + Eclipse Temurin JDK 25.0.5.1+2 + ghidra-emotionengine-reloaded v2.1.39。置き場所は `S:\AppS\Ghidra_PS2`（プロジェクト外）。グローバル `PATH` / `JAVA_HOME` は未変更で、`JAVA_HOME` は起動スクリプトがプロセス内でのみ設定する。
- 使い方（起動・headless 手順・自作スクリプト一覧・つまずく点）の正典は `docs/ai/reference/ghidra-ee-environment.md` 1 本。プロジェクト内にメモコピーを作らない。
- 選定根拠と環境分離の方針（恒久）: `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md`。恒久運用・実測制約・MCP 判断: `docs/ai/reference/ghidra-ee-environment.md`。導入の進捗と検証結果の状態記録（archive 対象）: `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`。
- 対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用。Ghidra の解析結果・プロジェクト・報告は `S:\AppS\Ghidra_PS2\projects` と `S:\AppS\Ghidra_PS2\work` に置き、リポジトリへコミットしない。
- 既存 PS2Recomp 環境（`scratch/build/PS2Recomp`・`ps2_analyzer`・`ps2EntryRunner`）と生成 C++ は Ghidra 側から変更しない。Ghidra は補完であり置換ではない。
- Ghidra の出力は推定として扱い、命令・アドレス・参照関係との照合を経てから確定扱いにする。特に syscall 名・関数境界・decompiler の変数名は単独で正解としない。
- Ghidra MCP は未導入。恒久判断と再評価条件 3 件の正典: `docs/ai/reference/ghidra-ee-environment.md` §「MCP 導入判断（未導入・恒久判断）」。条件を満たすまで導入しない。導入を判断した場合は `docs/ai/decisions/` に新エントリを作成する。

## 記録の規約（本プロジェクト固有）

- Memory Bank のファイル構成・更新タイミング・アーカイブ規則の正典: `docs/ai/memory-bank-guide.md`。Git commit / push 手順の正典: `docs/ai/workflows.md`。`docs/ai/rules/` は現在 `.gitkeep` のみ（プロジェクト固有 rule は未作成）。
- 調査タスク R001〜R010 と研究全体のタスクファイル（1 調査 1 本。状態の記録であり、tsv 未参照 AND mtime 14 日以上で archive へ移動される。恒久事実の正典にはしない）:
  - `docs/ai/tasks/2026-11-26-hokuto-research-phase.md`（研究全体）
  - `docs/ai/tasks/2026-11-26-r001-ps2recomp-survey.md`
  - `docs/ai/tasks/2026-11-26-r002-iso-analysis.md`
  - `docs/ai/tasks/2026-11-26-r003-elf-analysis.md`
  - `docs/ai/tasks/2026-11-26-r004-instruction-coverage.md`
  - `docs/ai/tasks/2026-11-26-r005-pcsx2-debug-bridge.md`
  - `docs/ai/tasks/2026-11-26-r006-asset-formats.md`
  - `docs/ai/tasks/2026-11-26-r007-atomiswave-comparison.md`
  - `docs/ai/tasks/2026-11-26-r008-hd-patch-analysis.md`
  - `docs/ai/tasks/2026-11-26-r009-ggpo-determinism.md`
  - `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`
  - `docs/ai/tasks/2026-11-26-r010-architecture-decision.md`（Status 完了・新タスクに supersede。8 箇所から参照されるため archive へ移さず現パスで参照を維持する）
  - `docs/ai/tasks/2026-11-27-r010-heap-dlmalloc-ghidra.md`（R010 直接原因確定。旧 r010-architecture-decision タスクを supersede）
  - 完了済みは `docs/ai/tasks/archive/`（現在 0 件）。Status / Next Action の更新は canonical `task_manager`（`docs/ai/current-task.tsv` を直接編集しない）
- 統合結果と方式選定: `docs/RESEARCH_RESULTS.md`（§10 未確定事項・§11 次の実行に必要なもの）。開発仕様: `docs/PROJECT_SPEC.md`。基本設計: `docs/BASIC_DESIGN.md`。暫定アーキテクチャ: `docs/ARCHITECTURE.md` と `docs/ai/architecture.md`。
- 解析結果は「確定（一次情報・実測で確認）」「推測（未確認）」を明示的に区別する。未解析値を仮の数値で埋めて完成扱いしない。分離の実例: `docs/GAME_MECHANICS.md`、`docs/RESEARCH_RESULTS.md` §10、`docs/ai/decisions/2026-11-26-osdsrc-payload-copy-base-static-policy.md`。
- 原作の技・判定データは攻略資料と実測の照合で確定値を作る。出典を必ず併記する。出典一覧の正典: `docs/ai/reference/hokuto-data-sources.md`。
- ローカル issue の状態記録（`docs/ai/known-issues/`。解決時 `docs/ai/known-issues/archive/` へ移動。技術的根拠の正典には `docs/ai/reference/` と `docs/ai/decisions/` を使う）:
  - `docs/ai/known-issues/KI-20261126-01-spec-reference-urls-unusable.md`
  - `docs/ai/known-issues/KI-20261126-02-ps2recomp-determinism-gaps.md`
  - `docs/ai/known-issues/KI-20261126-03-release-date-source-conflict.md`
  - `docs/ai/known-issues/KI-20261126-04-hokuto-asset-filenames-missing.md`
  - `docs/ai/known-issues/KI-20261126-05-ps2recomp-tests-msvc-build-failure.md`
  - `docs/ai/known-issues/KI-20261126-06-ps2recomp-output-worker-queue-error.md`
  - `docs/ai/known-issues/KI-20261126-07-ps2entryrunner-boot-reaches-tick-130.md`
  - `docs/ai/known-issues/KI-20261126-08-ps2entryrunner-return-target-zero.md`（Resolved: callback / syscall stub の正常 sentinel。blocker ではない）
  - `docs/ai/known-issues/KI-20261126-09-missing-function-report-cap-hides-callback-sentinel-volume.md`
  - `docs/ai/known-issues/KI-20261126-10-syscall-v1-unresolved-values.md`
  - `docs/ai/known-issues/KI-20261126-11-osdsrc-payload-copy-base-j-target.md`
  - `docs/ai/known-issues/KI-20261126-12-analyzer-jump-tables-pad-stub-misclassification.md`
  - `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md`
  - `docs/ai/known-issues/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md`
  - `docs/ai/known-issues/KI-20261127-15-guest-dlmalloc-replaced-by-host-stubs.md`（R010 heap 失敗の直接原因）
  - 解決済みは `docs/ai/known-issues/archive/`（現在 0 件）
- `docs/ai/reference/` の正典一覧:
  - `docs/ai/reference/external-input-paths.md`（ISO・BIOS 待受パス）
  - `docs/ai/reference/ghidra-ee-environment.md`（Ghidra 運用・実測制約・MCP 判断）
  - `docs/ai/reference/hokuto-data-sources.md`（データ出典）
  - `docs/ai/reference/guest-heap-allocator-layout.md`（guest heap / allocator 住所・診断観測・追加手順・hang signature）
  - `docs/ai/reference/r004-dispatch-candidate-loop.md`（R004 dynamic dispatch blocker / 次候補 0x247150 / apply-audit-build-run 手順 / watch・snapshot・低FPS 制約）
  - `docs/ai/reference/hk-idx-container-layout.md`（hk_i.idx 索引レイアウト・hk_b.bin entry 配置規則・抽出手順）
  - `docs/ai/reference/ps2recomp-scratch-environment.md`（PS2Recomp 環境の再構成・L1〜L3 再現手順）
- `docs/ai/rules/` の恒久ルール:
  - `docs/ai/rules/canonical-pointer-rule.md`（正典ポインタ・archive 対象の区別）
  - `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`（PS2Recomp scratch 運用・ランタイム診断・スクリプト置き場）
  - `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（PCSX2 CPU-only・長時間ビルド待機禁止・実コマンド）
  - `docs/ai/rules/r004-snapshot-canonical-source-rule.md`（R004 runner source の vendor scratch → main snapshot 方向。`tools/r004/snapshot_runner_sources.py` の削除再生成で `runner_config/harvest/` や `tools/r004/pipeline/` だけへ恒久物を置かない）
- 恒久スクリプト（git 追跡対象）: `tools/analysis/`
  - `tools/analysis/r006_dump_func_disasm.py`（生成コードからの関数 disasm 抽出）
  - `tools/analysis/r006_callers.py`（`func_XXXXXX` の caller 逆引き）
  - `tools/analysis/r010_gp_slot_refs.py`（gp 相対 slot 参照の検索）
  - `tools/analysis/r010_syscall_wrappers.py`（syscall 番号別 wrapper 一覧）
  - `tools/analysis/r010_elf_heap_base.py`（ELF program header と heap 関連値）
  - `tools/analysis/r010_elf_malloc_state.py`（dlmalloc state の word dump）
  - `tools/analysis/r010_compare_ghidra_ps2recomp.py`（Ghidra と PS2Recomp の比較）
  - `tools/analysis/agents_pointer_check.py`（AGENTS.md の参照実在と archive 対象引用の検査）
  - `tools/analysis/r010_elf_sections.py`（ELF32 section header 一覧。`.symtab` / `.strtab` strip 済みの確認）
  - `tools/analysis/r011_state_hash_compare.py`（`[r011:state-hash]` の run 間比較。决定論性 D1/D2 実測用）
  - `tools/analysis/hk_stub_audit.py`（生成済み stub 一覧と analyzer TOML の照合・誤分類候補の抽出）
  - `tools/analysis/ps2recomp_patch_sync.py`（scratch vendor 変更を恒久 patch へ同期し probe 往復で検証）
- 解析設定（git 追跡対象・コミット必須）: `tools/analysis/config/`
  - `tools/analysis/config/ps2recomp_hokuto.toml`、`ps2recomp_hokuto_skip.toml`、`ps2recomp_hokuto_skip2.toml`
  - `tools/analysis/config/ps2recomp_analyzer.toml`、`ps2recomp_analyzer_skip.toml`、`ps2recomp_analyzer_jump_tables.toml`、`ps2recomp_analyzer_jump_tables2.toml`
  - jump table TOML の生成: `tools/analysis/hk_make_jump_table_toml.py`、`tools/analysis/hk_make_jump_table_toml2.py`
- patch レコード（git 追跡対象）: `tools/analysis/patches/ps2recomp-scratch-modifications.patch`（PS2Recomp 調査 clone の変更 12 ファイル分。再生成と往復検証は `python tools/analysis/ps2recomp_patch_sync.py --vendor scratch/vendor/PS2Recomp --probe scratch/vendor_probe/ps2recomp_base --out tools/analysis/patches/ps2recomp-scratch-modifications.patch --verify-probe scratch/vendor_probe/ps2recomp_base2 --base-sha ccc1655f4fe015b1615eb1a5d63e15acf6d69561`（2026-11-29 実測 `patch_files=12 / gap_files=0`）。再クローン時は `docs/ai/reference/ps2recomp-scratch-environment.md` §0.1 で `scratch/` 内へ再適用する。vendor をリポジトリの恒久コードとして変更しない）
- タスク別恒久スクリプト（git 追跡対象）: `tools/analysis/r003/`（8 本）、`tools/analysis/r004/`（18 本）、`tools/analysis/r006/`（66 本）、`tools/analysis/ghidra/`（1 本）。各タスクの Verification 節が参照するスクリプトはここへ恒久化する
- 使い捨てスクリプト・一時成果物: `docs/ai/tmp/`（7 日で削除）と `scratch/`（git 外）。正典引用禁止。
- 未解決一覧（優先度付き）: `docs/ai/backlog.md`。

## R010 G1 blocker（heap 確保失敗 → record manager 未生成）調査の導線（本プロジェクト固有）

恒久の正典（アーカイブされない）:

| 目的 | 正典 |
|---|---|
| 必須住所・値・禁止事項・実行コマンド | 本ファイル §「重要事項（本ファイルへ直接記載する必須情報）」 |
| 住所・field・層の対応表・診断観測の一覧と再現手順 | `docs/ai/reference/guest-heap-allocator-layout.md` |
| 恒久ルール（scratch patch・診断コード・スクリプト置き場） | `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md` |
| 恒久ルール（正典ポインタ・archive 対象） | `docs/ai/rules/canonical-pointer-rule.md` |
| 恒久ルール（PCSX2 CPU-only・ビルド待機禁止・実コマンド） | `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md` |
| 原因分類（A〜G）・修正案・影響範囲・回帰リスク・検証手順 | `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md`（2026-11-26 時点の分類） |
| **直接原因（スタブ化と移植側ブロック不足）・案 A/B/C・単独検証手順** | `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` |
| 研究全体の統合結果と次の実行項目 | `docs/RESEARCH_RESULTS.md` §10・§11、`docs/ai/architecture.md` §「実行時の heap / allocator 層」 |
| 未解決一覧（優先度付き） | `docs/ai/backlog.md` P0 |
| 恒久スクリプト | `tools/analysis/`（実パス一覧は本ファイル §「記録の規約」） |

状態の記録（解決・未参照で archive される。技術的根拠の正典にしない）:

| 内容 | 記録 |
|---|---|
| hang の連鎖の未解決状態 | `docs/ai/known-issues/KI-20261126-13-ps2entryrunner-chain-walk-hang.md` |
| 移植側 heap 上限不一致の未解決状態 | `docs/ai/known-issues/KI-20261126-14-port-heap-limit-0x1f00000-below-game-demand.md` |
| ゲスト dlmalloc スタブ化の未解決状態（直接原因） | `docs/ai/known-issues/KI-20261127-15-guest-dlmalloc-replaced-by-host-stubs.md` |
| R010 の Status / Next Action（`task_manager update` で更新） | `docs/ai/tasks/2026-11-27-r010-heap-dlmalloc-ghidra.md`（現行）。旧 `docs/ai/tasks/2026-11-26-r010-architecture-decision.md` は archive 済み |
| 研究全体の Status / Next Action | `docs/ai/tasks/2026-11-26-hokuto-research-phase.md`・`docs/ai/current-task.tsv` |

- 診断コードの置き場: `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` の `dispatchGuestBranch` 内観測専用ブロック。**scratch 内のみ・git 管理外**。機能コード・guest 生成物・ELF/IRX は変更しない。運用規則は `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`。
- 診断ログ・ビルドログ（`scratch/ps2EntryRunner_run*.txt`・`scratch/build_r010_*.log`）は一時成果物。必要な抜粋は `docs/ai/reference/guest-heap-allocator-layout.md` と `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md` へ転記済み。ログファイル自体を根拠にしない。
- 観測専用タグと対象住所の一覧は `docs/ai/reference/guest-heap-allocator-layout.md` §7。dlmalloc の top は `[0x2C81E0]`（`0x2C81CC` ではない）。
- この調査で禁止しているもの: heap 容量を根拠なく増やす、初期化順序の変更、callback 強制実行、`sub_001CDD40` の loop 回避だけ、NULL manager を仮オブジェクトで埋める、allocator / runtime の大規模改修、生成済み guest コードの変更。修正実施は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` に対するユーザー判断後。

## Project Structure

```
HokutoConvert/
├── AGENTS.md
├── README.md
├── .gitignore                 # 除外規則の実一覧は「入力データと著作権境界」に明記
├── docs/
│   ├── PROJECT_SPEC.md        # 開発仕様書（暫定 v0.1・正典。§11 ゲート §12 R001〜R010 §15 未確定 §17 注意事項）
│   ├── BASIC_DESIGN.md        # 基本設計
│   ├── ARCHITECTURE.md        # 方式比較と暫定アーキテクチャ
│   ├── RESEARCH_RESULTS.md    # R001〜R010 統合結果と方式選定（§9 ゲート §10 未確定 §11 次の実行）
│   ├── RECOMPATIBILITY.md     # PS2Recomp 適合性評価（Phase 02）
│   ├── GAME_MECHANICS.md      # ゲーム仕様データベース（確定/推測を分離）
│   ├── GRAPHICS.md            # 高画質化方針
│   ├── NETWORK.md             # ロールバック/GGPO 要件
│   ├── TEST_STRATEGY.md       # 検証戦略（Phase 別コマンド・G3 決定論性 5 試験・状態ハッシュ）
│   └── ai/                    # AI Memory Bank（1エントリ1ファイル世代）
│       ├── current-task.tsv        # canonical task_manager が更新（直接編集しない）
│       ├── memory-bank-guide.md    # 構成・更新タイミング・アーカイブ規則の正典
│       ├── workflows.md            # git commit / push 手順の正典
│       ├── backlog.md              # 未解決一覧（優先度付き）
│       ├── architecture.md         # 構成図と現状（heap / allocator 層を含む）
│       ├── tasks/                  # 11 本。一覧は「記録の規約」。archive/ は 0 件
│       ├── known-issues/           # KI-20261126-01..14。一覧は「記録の規約」。archive/ は 0 件
│       ├── reference/              # 5 正典。一覧は「記録の規約」
│       ├── rules/                  # 恒久ルール 4 本。一覧は「記録の規約」
│       └── tmp/                    # 使い捨てスクリプト（gitignore）
├── research/
│   ├── iso/  elf/  ps2recomp/  pcsx2/  atomiswave/  reports/
│   └── extracted/                  # 抽出素材（gitignore・リポジトリ外）
├── tools/
│   └── analysis/                   # 恒久スクリプト（git 追跡）。一覧は「記録の規約」
├── external/                       # ISO・BIOS 等の外部入力置き場（gitignore）
├── scratch/                        # 作業用（gitignore）。PS2Recomp 生成物・ps2EntryRunner・診断ログ
├── output/                         # 生成ファイル出力（gitignore）
├── mc0/  mc1/                      # 空ディレクトリ（git 外・用途未記録）
└── src/  data/  tests/             # Phase 06 以降に作成（未作成）
```
