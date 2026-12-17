# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

## 共通規約

言語・分かりやすい説明・実装開始ゲート・ターミナル安全・コマンド実行ルール・正典ツール（`bin/`）・コード検証の共通条・Memory Bank 運用・Git 規約は global 正典 `AGENTS.md`（`C:\Users\fujim\.config\kilo\AGENTS.md`）を参照。このファイルにはプロジェクト固有項目のみ記載する。

## 現行ソースツリー（宣言）

- repo 正典ソーススナップショット: `vendor/unified/PS2Recomp`（2026-12-07・ゲート承認済み着地・commit 6be68ff）。生成物（`generated/`・`register_functions.cpp`・`ps2_recompiled_functions.*`）と `third_party/` は repo 非同梱（`.gitignore` 除外・third_party は由来と SHA256 バイト同一検証済み 378/378）。
- build/edit 作業ツリー: `scratch/vendor_unified/PS2Recomp`（生成物 + third_party を含む・runner ビルドはこちら）。同期方向: scratch（編集元）→ vendor/unified（正典スナップショット）をマイルストーン時。scratch ツリーを repo の主ツリーへ昇格しない。
- 旧ツリー（`vendor/crash`・`vendor/fps`・`scratch/vendor`・`scratch/vendor_fps`）は削除済み。履歴文書中の旧ツリーへの言及は当時の記録であり、現行の作業場所を示さない。

## 続行手順（作業の入口）

1. `docs/ai/current-task.tsv` を読む（アクティブタスクと `next_action`。更新は canonical `task_manager`）
2. 現在の blocker と run 状態は §「重要事項」で確認し、未解決一覧は `docs/ai/backlog.md` で確認する。run 単位の実測値は AGENTS.md へ書かない。
3. 対象別の入口:
   - R004 dispatch candidate loop: `docs/ai/reference/r004-dispatch-candidate-loop.md`
   - jump-in 欠落系統（未登録 address への self-jump spin）: `docs/ai/reference/r004-jump-in-gap-loop.md`
   - FPS / perf 調査: `docs/ai/reference/ps2-performance-baseline.md`
   - PS2Recomp 環境の再構成・L1〜L3 再現: `docs/ai/reference/ps2recomp-scratch-environment.md`
   - Ghidra 解析: `docs/ai/reference/ghidra-ee-environment.md`
   - 素材・アセット形式の実測値: `docs/ai/reference/hokuto-data-sources.md`
   - 検証手順とゲート: `docs/TEST_STRATEGY.md`、`docs/RESEARCH_RESULTS.md`
   - ISO・BIOS 入力パス: `docs/ai/reference/external-input-paths.md`
   - Memory Bank 構成・索引: `docs/ai/memory-bank-guide.md`
4. 導線の検査: `python tools/analysis/agents_pointer_check.py`

## 置き場の原則

- 状態の記録: tasks / backlog / known-issues。Status・Next Action は canonical `task_manager` と `docs/ai/current-task.tsv` で管理し、tsv を直接編集しない。
- **バックログは完了時点で消す**: 完了した項目をチェック済み（`- [x]`）として `docs/ai/backlog.md` に残さない。完了したらその時点でファイルから削除し、バックログは常に未完了の項目だけにする（ユーザー指示 2026-12-07）。
- 正典: docs/ai/reference / docs/ai/rules / docs/ai/decisions / docs/*.md / tools。恒久事実・判断・手順はそこへ書く。
- AGENTS.md には恒久事項と実働の入口だけを書く。索引・歴史的 ledger・Project Structure は memory-bank-guide / reference 側へ寄せる。
- 正典ポインタ規則の核は canonical-pointer-rule を参照。詳細索引は `docs/ai/memory-bank-guide.md`。
- **ドキュメント整合の更新は都度のユーザー確認を取らず、発見した時点で最新へ更新する**（ユーザー指示 2026-12-17）。対象: stale 記載の訂正、正典入口間の整合、todo stale 解消。**判断そのものの変更（方針・既定化・優先順位の変更）とは区別し、そちらは従来どおりユーザー判断**。詳細: `docs/ai/rules/canonical-pointer-rule.md` §「ドキュメント整合更新」。

## 重要事項（本ファイルへ直接記載する必須情報）

### 実行環境（.104＝本端末・.114＝remote）

- **.104（192.168.2.104・DESKTOP-2FQON5Q）＝本端末（ローカルマシン）**。workspace `S:\Documents\Kilo_Commons\HokutoConvert` と実コントローラ（DualSense Edge）は本端末上にあり、「local runner」「local PC」といえば .104＝本端末を指す。すでに本端末上で動作中のため、.104 への SSH／リモートアクセスは発生しない（「.104 へのアクセス待ち」は blocker にならない）。
- **.114（192.168.2.114）＝別マシンのヘッドレス relay／build 検証用**（SSH `fujim@192.168.2.114`・SMB `\\192.168.2.114\Build`）。FPS 調査・並列・headless 検証は .114 remote job。
- **並行使用方針（ユーザー決定 2026-12-16）**: .114 でよいもの（非性能の検証・決定論ゲート・再現性 run・判定ビルド等）は .114 へ回し .104 と並行実施する。直列待ちを作らない。性能 A/B・perf 判定は .104 のみ（host を混ぜた perf 比較はしない）。.114 使用前は稼働ジョブ・空き容量確認と exe・データ同一性確認を省略しない。報告は「完了した件数／総数」と「すべて完了したかどうか」を表示する。詳細: `docs/ai/decisions/2026-12-16-dot114-parallel-usage-policy.md`。
- live オンライン .104↔.114 は .104＝ローカル側（本端末・GUI・実コントローラ）／.114＝リモート側（headless・relay 経由）の P2P 構成。

### G1 恒久定数（heap / callback stack）

- G1 で確定済みの移植側 heap / callback stack 定数は §「必須住所」表の `kGuestHeapHardLimit = 0x02000000`、`kAsyncCallbackStackFloorLimit = 0x01F00000`、`kDefaultGuestHeapEnd = 0x02000000` を正典として使う。旧値 `0x01F00000` の heap 終端記述は superseded。
- 数値の単一算出元: `docs/ai/decisions/2026-11-27-r010-malloc-stub-guest-heap-ceiling.md`。要求終端・不足量・上限での余裕は同 decision へのみ置く。
- 恒久の技術根拠: `docs/ai/reference/guest-heap-allocator-layout.md`。run 単位の watermark margin や guard 実験 flag は task / backlog 側の状態記録で管理する。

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
| 移植側 heap 上限 | `kDefaultGuestHeapEnd = 0x02000000`（`scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/lib/Kernel/Syscalls/System.cpp:575,615`）かつ `kGuestHeapHardLimit = 0x02000000`（`ps2_runtime.cpp:95`）。async callback stack floor は `kAsyncCallbackStackFloorLimit = 0x01F00000`（`ps2_runtime.cpp:96`）。`EndOfHeap` は `guestHeapLimit()` を返す。`configureGuestHeap` は end を base と同じ値に初期化し、実際の単一ブロックは初回 `guestMalloc` の `ensureGuestHeapInitializedLocked` で作られる |
| 初期化順序（変更禁止） | `sub_00123020`: `0x1230b4` heap init → `0x1230ec` request init → `0x123120` retry loop → `0x1231d4` record manager |

### 禁止事項（この調査）

症状回避だけの修正（`sub_001CDD40` の loop 回避、NULL manager を仮オブジェクトで埋める、callback 強制実行）／初期化順序の変更／heap 容量の根拠なき増量／allocator・runtime の大規模改修／生成済み guest コード・ELF・IRX の変更。修正実施は `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` に対する判断後。

**CPU GS フォールバック禁止・サイレントフォールバックなし（ユーザー決定 2026-12-11）**: GS バックエンドはデフォルト GPU（pcsx2gs）。CPU GS は `PS2X_GS_BACKEND=cpu`（レガシー `PS2X_GS_AUTHORITATIVE=0` も明示 CPU 指定）のときのみ。GPU 初期化失敗時はエラー終了（CPU へ黙って戻さない）。CPU GS は遅すぎて使い物にならないため、計測・run とも GPU GS 必須。詳細: `docs/ai/decisions/2026-12-11-gs-backend-gpu-default-no-cpu-fallback.md`。

### 候補リストと推奨の判断（記録規律）

- **候補リストの並び順は推奨を意味しない**。最初に書かれている候補が推奨というわけではない。並び順は列挙にすぎず、優先度・推奨として読んではいけない。
- **「推奨」は記録に明示的に「推奨」と書かれているものだけ**。候補はあくまで候補であり、推奨・非推奨の区別は記録に明記する。明記がなければ推奨は存在しないものと扱う。
- **候補を「本命」「推奨」と呼ぶには根拠（証拠・比較・トレードオフ）を記録に示すこと**。根拠なしに候補を推奨として扱わない。
- **判断待ちの候補は「自己判断で実装しない」と明記し、ユーザー判断を仰ぐ**。候補の並び順だけで判断しない。
- （背景 2026-12-10）GGPO loopback 同期 race の修正案候補で server/client 化が (a) として最初に並んでいたのを推奨と読み「本命」と呼んだのは過大評価であり訂正済み。本節はこの読み違いの再発を防ぐ恒久ルール。

### R004 dispatch candidate loop の恒久運用

- 状況によって変わる blocker / run status / candidate 数 / 直近 audit 値は本ファイルへ転記しない。現在作業は current-task、未解決は backlog、candidate loop 詳細は §「続行手順」の正典参照。
- local PC はクラッシュ / dispatch 調査と candidate loop だけ。FPS 調査は local runner 禁止で、必ず `.114` remote job で処理する（例外: 新規性能調査 perf-investigation（2026-12-15）はユーザー決定で `.104` local — steady 基準 12.6-13.8ms との直接比較のため・詳細 `docs/ai/decisions/2026-12-15-perf-investigation-location-dot104.md`・本調査限定、その他の FPS/dispatch 調査は旧規則）。クラッシュ側と FPS 側は並行で進め、`.114` を待機させない。local `ps2EntryRunner.exe` は同時に 1 本だけ。
- 速度判定 / GGPO 確認 / 本番形式 run の既定 exe = `scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe`（VS 2022 Release + LTCG/AVX2/fp:fast・正典 wrapper `tools/build/vs_main_release_ltcg.ps1`・= .114 unified-buildonly recipe・2026-12-14 ユーザー指示）。jump-in 単点サイクルは従来どおり ninja dev LTO OFF ツリー（`scratch/build/PS2Recomp_unified_dev_noltcg_ninja`）— **dev exe は性能比較禁止**（2026-12-01 rule・online wrapper の release-exe gate が dev/Custom/no-LTCG exe を `-DevExe` 明示なしで開始前ブロック）。`scratch/build/PS2Recomp`（旧 VS ツリー）と `PS2Recomp_release_pdb` は legacy。build 素性 = `build-manifests/` + `tools/build/source_manifest.py`（exe 隣 sidecar manifest・run header は `tools/run/run_log_header.ps1`）。
- dispatch / GS の作業場所: `scratch/vendor_unified` に統一（統合前の「FPS source / クラッシュ側分離」方針はツリー統合により廃止）。dispatch 改善は R004 candidate evidence overlay 限定で、静的 / Ghidra 候補の一括 apply は禁止。当面は hybrid static + runtime register。
- candidate runner fast env は local dispatch candidate loop 既定として heap / sched / state diag のみ。PERF_LOG / GS_STATS / full diagnostic は FPS・GS・heap 原因解析の個別 run だけ。
- hybrid batch 評価は registration correctness / execution confirmation / runtime stability を分離する。DETERMINISTIC は candidate が実際に呼ばれた保証ではない。当面は A 候補 1 件を基本にし、B/C 候補は同一 dispatch 系統の根拠があるときだけ 1〜3 件添える。
- 実行中 runner / build を理由なく停止しない。完了判定は status だけでなく log 末尾と成果物の更新日時・サイズを併せて見る。
- **ビルドの完了を同期で待たない**: `background_build.ps1 start` で起動したら、その場でターンを終えるか無依存の作業（記録・解析等）に進む。`Wait-Process`・`Start-Sleep`・`.status` のポーリングで完了を同期待ちしない。完了は `bg-build-notify` の通知で受け、通知の state（exit:0）・elapsed・ログパスを確認し、exe の更新時刻・サイズとログ末尾で完了を実確認してから次工程へ進む。
- 低 FPS 制約: GS raster 律速が主因候補。GS 実処理・DMA/GIF/VIF・frame buffer 診断を無効化して FPS を稼ぐ方針は取らない。
- FPS 改善の main 統合前提（歴史的方針 — FPS 線は決着済み・ツリーは `scratch/vendor_unified` へ統合）: pure speed control run と state / audit nonimpedance gate は FPS 側採用判定ではなく main integration admission として扱う。nonimpedance gate 不通過時は Step2 全体を不採用にせず、小変更単位で state hash と demo host_avg を A/B 比較する。
- Snapshot 運用: `scratch/vendor_unified` を編集元、main snapshot を正典とし、snapshot 出力先だけへ恒久物を置かない。Runner watch 正典 rule: `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。WinDbg が必要な場合は `docs/ai/reference/windbg-ps2recomp-crash-analysis.md`。
- 長時間ジョブ投入は turn を保持せず、local terminal `.status` / milestone / `bg-build-notify` / ntfy で拾う。remote 投入は detached launcher を既定とし、launcher 側は worker を分離して即 exit する。**launcher の呼び出し自体を agent のフォアグラウンド（bash 直呼びなど）で実行しない — `background_build.ps1 start`（-Command で remote launcher を包む）などの、即座に制御が戻る形を使う。** 同期は build 系統 profile（runOnly=False）でジョブ（worker）側が自動実施し turn を保持しない。run-only profile は同期しない。`-SyncVendorFps` 引数は実スクリプトに存在しない（2026-12-10 訂正）。根拠: 2026-12-05 に `background_build_remote.ps1 -Detached` を bash 直呼びした際、同期・投入フェーズで親プロセスが残留し turn が約2分ブロックされた。wakeup は想定最大＋余裕の保険を 1 本だけ持つ。FPS gate run は通知原則の例外: run 中に remote status/log を能動確認し、前回壁の通過証跡と perf サンプル十分がそろった時点で remote stop する。
- ntfy はランナー開始時と画面確認依頼時に `kilo-ntfy-send` を Priority 3 で明示的に使う。自動送信や重複抑制ロジックを build / remote スクリプトへ組み込まない。詳細 topic 解決順序は R004 正典参照。

### jump-in 欠落系統の標準手順（要点）

手順と候補状態表の正典は `docs/ai/reference/r004-jump-in-gap-loop.md`。

- 止点の分類が先: 未登録 target への self-jump spin / semaphore wait / loop に分類してから修正に入る。根拠は採取ダンプ diff と `[guest-branch:missing-target]` ログ。
- 候補の列挙は静的にまとめてよい。優先順位は runtime 証拠 > refs 多数 > 隣接登録行。
- テーブル追加は常に 1 件ずつ: 1 件追加 → 増分ビルド（ninja dev LTO OFF）→ full env 採取 run で終端・到達点・状態安定を検証する。
- 後退したら 1 件取り消し、棄却理由を候補状態表へ記録して次へ進む。
- 一括再生成・一括登録は禁止。例外は return stub 型（nop 列末尾の `jr $ra` を指し、同一 stub 本体への `REGISTER_BLOCK_ENTRY`）の一括のみで、形状条件・退行時の二分探索は `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md`。形状外候補と一括再生成は単点サイクルで扱う。
- env 固定: 到達点比較に使う run は candidate runner 正典 env 5 変数（`PS2X_CALLBACK_STACK_DIAG=1`・`PS2X_R004_DIAG_STOP=1`・`PS2X_STATE_HASH=100`・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_SCHED_DETERMINISTIC=1`）を揃える。full env 採取 run は DIAG_STOP を抜いた form を使う。env 違いの run を到達点比較に使うな。
- 判断ゲート: jump-in 登録のテーブル行追加は本タスク範囲内で 1 件ごとのユーザー判断を不要。それ以外（wait 機構・IOP 側・入力・FPS 変更など）は単点変更案として報告しユーザー判断を仰ぐ。

### ビルド実行経路の使い分け（heavy / normal）

- **ビルドはすべて `background_build.ps1 start` 経由で実行する（増分・短時間を問わず。ユーザー指示 2026-12-11）**: `ninja_main_dev_noltcg.ps1`・`cmake --build`・MsBuild 等のビルドコマンドを agent の bash フォアグラウンドで直呼びしない。「短時間だからフォアグラウンドでよい」という例外はない。根拠: 2026-12-11 に増分ビルドをフォアグラウンド直呼びし、シェルツールタイムアウト（420s）でビルドごと強制終了され半完成状態になった（long-running run への「turn を保持しない」条は run 用でも同様に build へ拡張）。
- ヘビービルド（Strata を止めて回す）: フル／クリーンビルド、ビルド時間そのものを計測するビルド、巨大 TU を含む大量ステップ、見込み 10〜15 分超。Strata 稼働中に重い並列コンパイルを回して RAM を削らない。
- 通常ビルド（Strata を生かしたまま）: 増分ビルド、ランナー実行、jump-in 単点サイクル（1 件追加 → 増分ビルド → 採取 run）を回す。
- jump-in 単点サイクルの増分ビルドは ninja ツリーで行う: `tools/analysis/r004/ninja_main_dev_noltcg.ps1`、出力は `scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`（スクリプト default BuildDir・2026-12-07 変更。旧 `PS2Recomp_main_dev_noltcg_ninja` ツリーは削除済み（2026-12-15・user 承認・`kilo-safe-rmdir` ゴミ箱行き；cache は削除済の旧 vendor ツリーを指していた）。迷ったらスクリプト param default を正とする・KI-20261215-48）。`cmake --build scratch/build/PS2Recomp` は VS/MSBuild ツリーで unity ではなく、サイクルでは使わない。
- 迷う場合は「計測目的か」「ビルド中に並行で進める解析・記録があるか」で判断。前者なら heavy、後者があるなら normal。

### 正典コマンド

```text
# jump-in cycle incremental build
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_build -Command "pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# full env capture runner for main jump-in cycle
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_run -Command 'pwsh -NoProfile -File tools/analysis/r004/main_run_capture_fullenv.ps1 -DumpDir scratch/<dump_dir>' -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# FPS remote submit (launch only; do not hold turn)
# launcher の呼び出し自体を agent の bash フォアグラウンドで直接実行しない（turn がブロックされる — 2026-12-05 事例参照）。
# background_build.ps1 start 等で即座に制御が戻る形に包む。下行は -Command で包む内部コマンド。同期は build 系統 profile（runOnly=False）でジョブ側が自動実施、run-only profile は非同期。
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -Detached

# harvest / state compare / audit / apply
python tools/r004/r004_harvest_run_targets.py --log scratch/<slug>_run.log --out scratch/r004_candidates_<slug>.txt --generated-dir scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated --register scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp
python tools/analysis/r011_state_hash_compare.py scratch/<prev>_run.log scratch/<slug>_run.log
python tools/r004/audit_register_symbols.py --candidate scratch/r004_candidates_<slug>.txt
python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_<slug>.txt --apply
python tools/analysis/agents_pointer_check.py

# Strata 隔離 run（build+run 統合入口・三層構成: heavy_build_run + ps2_build + launch_runner）
# 詳細: docs/ai/rules/script-toolification-rule.md。-ConfigName は明示必須（worker 文脈の auto-detect 不可 reliance）。
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\heavy_build_run.ps1" -Slug <slug> -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -ConfigName <strata config 名> -SkipBuild -RunnerScript tools/run/launch_runner.ps1 -RunnerArgumentsJson '<json>'
```

## フェーズと実装ゲート（本プロジェクト固有）

- Phase 00〜05 は調査フェーズ。解析報告は統合結果正典・`docs/RECOMPATIBILITY.md`・research 配下に置き、解析スクリプトは tools / docs/ai/tmp、記録は docs/ai に置く。
- Phase 06 以降（ゲーム本体・ランタイム・ネットコードの本実装）は、ユーザーの明示的な実装開始指示があるまで開始しない。方式選定（Phase 05）まで大規模実装に進まない。
- ゲート定義の正典: `docs/PROJECT_SPEC.md` §11・§14・§16、`docs/TEST_STRATEGY.md`、`docs/RESEARCH_RESULTS.md` §9・§10・§11、`docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md`。
- 各 Phase は客観的な完了条件とテスト結果を要求する。ビルド成功だけで完了扱いしない。
- G1 相当の旧 heap / record manager blocker は解消済み。現 blocker／run 状態は状況依存の変化情報のため本ファイルへ転記しない（R004 恒久運用の規則）— `docs/ai/current-task.tsv` と `docs/ai/backlog.md` を参照。手順は jump-in / candidate loop 正典参照。
- Phase 02 の PS2Recomp 適合性評価: `docs/RECOMPATIBILITY.md`。適合性が低ければ無理に採用しない。

## 入力データと著作権境界

- 原作 ISO・PS2 BIOS・抽出素材はリポジトリに含めない。ユーザー指定のローカルパスから読み込む。待受パスは external-input-paths 正典参照。
- **ソースは push/commit の除外対象にしない**。`runner_sources/generated/` の再コンパイル済み C++17（`ps2_recompiled_functions_part_*.cpp`）および `runner_sources/` の手編集ソース（GGPO セッション・charselect 同期等）は**必須ソース**であり commit・push 対象に絶対に含む（ユーザー確定 2026-12-14・詳細 `docs/ai/decisions/2026-12-14-push-scope-source-retain.md`）。除外するのは**ゲームデータ（原作 ISO・PS2 BIOS・抽出素材）とビルド生成物（binary/obj/build）だけ**。`vendor/unified/PS2Recomp` 内の `generated/` は従来どおり `.gitignore` 除外で repo 非同梱（「現行ソースツリー（宣言）」参照）。
- 公開・配布前に著作権・商標・素材の利用許諾を確認する（技術的実現性とは別に扱う）。注意事項は `docs/PROJECT_SPEC.md` §17。

## 静的解析環境（補足）

- 導入済み: Ghidra 12.2 + Eclipse Temurin JDK 25.0.5.1+2 + ghidra-emotionengine-reloaded v2.1.39。置き場所は `S:\AppS\Ghidra_PS2`（プロジェクト外）。使い方・実測制約・MCP 判断は `docs/ai/reference/ghidra-ee-environment.md` 1 本。
- 対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用。Ghidra の解析結果・プロジェクト・報告は Ghidra 側置き場に置き、リポジトリへコミットしない。
- 既存 PS2Recomp 環境と生成 C++ は Ghidra 側から変更しない。Ghidra は補完であり置換ではない。
- Ghidra の出力は推定として扱い、命令・アドレス・参照関係との照合を経てから確定扱いにする。特に syscall 名・関数境界・decompiler の変数名は単独で正解としない。
