# HokutoConvert

PS2『北斗の拳 〜審判の双蒼星 拳豪列伝〜』（SLPM-66660 / 廉価版 SLPM-66941）の対戦部分を Windows ネイティブアプリとして再現し、ロールバックオンライン対戦まで実現するための調査・開発プロジェクト。

## 共通規約

言語・分かりやすい説明・実装開始ゲート・ターミナル安全・コマンド実行ルール・正典ツール（`bin/`）・コード検証の共通条・Memory Bank 運用・Git 規約は global 正典 `AGENTS.md`（`C:\Users\fujim\.config\kilo\AGENTS.md`）を参照。このファイルにはプロジェクト固有項目のみ記載する。

## 続行手順（作業の入口）

1. `docs/ai/current-task.tsv` を読む（アクティブタスクと `next_action`。更新は canonical `task_manager`）
2. 本ファイル §「重要事項（本ファイルへ直接記載する必須情報）」で恒久の必須住所・禁止事項・実行コマンドを確認し、現在の blocker と run 状態は `docs/ai/current-task.tsv` / `docs/ai/backlog.md` で確認する
3. 対象別の入口:
   - R010 heap blocker: 本ファイル §「R010 G1 blocker 調査の導線」→ `docs/ai/reference/guest-heap-allocator-layout.md`
   - R004 dispatch candidate loop: 変更する blocker と run 状態は `docs/ai/current-task.tsv` と `docs/ai/backlog.md`、恒久手順は `docs/ai/reference/r004-dispatch-candidate-loop.md` を参照
   - **jump-in 欠落系統（guest PC が未登録アドレスへ jump-in して self-jump spin する止点）: 手順の正典は `docs/ai/reference/r004-jump-in-gap-loop.md`**（採取→静的列挙→1件ずつ適用→増分ビルド→採取 run 検証。候補状態表の更新先も同ファイル）。要点は本ファイル §「jump-in 欠落系統の標準手順（要点）」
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

### R004 dispatch candidate loop の恒久運用

- 状況によって変わる blocker / run status / candidate 数 / 直近 audit 値は本ファイルへ転記しない。次を取りまとめる。
  - `docs/ai/current-task.tsv`: 現在作業と Next Action
  - `docs/ai/backlog.md`: 未解決一覧と直近 blocker
  - `docs/ai/reference/r004-dispatch-candidate-loop.md`: candidate loop の恒久手順と run 記録
- 恒久運用:
  - fast control build `scratch/build/PS2Recomp` を既定。`scratch/build/PS2Recomp_release_pdb` は native 検証・クラッシュ解析が必要なときだけ構築する。方針正典: `docs/ai/decisions/2026-11-30-candidate-build-dual-track.md`。
  - クラッシュ調査とFPS調査の並行の約束: local PCではクラッシュ/dispatch調査と candidate loop だけを行う。FPS調査は local runner禁止で、必ず `.114` remote jobで処理する。クラッシュ調査とFPS調査はどちらかが完全に完了するまで常に並行で進め、`.114`側を待機状態にしない。FPS成果は log/exe/artifact を localへ写して比較し、クラッシュ解析の非干渉確認後にだけクラッシュ側へ反映する。local `ps2EntryRunner.exe` は同時に1本だけ。
  - FPS remote送信正典コマンド: `pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1" -Slug <slug> -Profile <profile> -SyncVendorFps -Detached`。remote job-runner script/receiver自体は変更しない。`background_process start` では `-Detached` 付き launcher だけを開始し、worker は `Start-Process` で分離して状態ファイル・通知で拾う。FPS gate profileは remote profiles.json の `fps-pdb-vendor-fps-minimal-off` / `fps-pdb-vendor-fps-pure-unset-off` を使う。
  - ntfy通知正典script: `S:\Documents\Kilo_Commons\Common_Operations\bin\kilo-ntfy-send.ps1`（PATH wrapper `kilo-ntfy-send`）。各調査のランナー開始時、およびユーザーに画面確認を要求したいときに agent が明示的に使う。Priority は 3 で送る。同じ通知を短時間で繰り返さない。自動 ntfy 送信や重複抑制ロジックを `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1` / `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` 等のスクリプトへ組み込まない。Title/Message/Tagは状況に応じて変える。Titleにhost名を入れる場合、そのhostは必ずrunner実行側のhostから取る（remote submitterのssh target、local job host、runner watch meta等）。Topic解決は `-Topic` > `KILO_NTFY_TOPIC` > Strata起動バッチ内の `-NtfyTopic` の順。例: `kilo-ntfy-send -Priority 3 -RunnerHost <runner-execution-host> -Slug <slug> -Profile <profile>`、画面確認例: `kilo-ntfy-send -Priority 3 -Title '<調査名>画面確認依頼（<runner-execution-host>）' -Message '<slug> / <profile> / 表示確認' -Tag info`。
  - wakeup運用: 完了・異常・画面確認は `bg-build-notify` と ntfy の基本通知を検知して処理する。wakeup は細かく置かず、通知未達に備えた保険を1本だけ持つ。保険wakeupは remote job の完了予定より後の時間帯に置き、発火時に未通知なら artifacts/status 確認と次の remote 送信まで行う。Review vendor/build tree は変更しない。
  - 長時間ジョブ投入のターン保持禁止: `background_build_remote.ps1` の remote 投入は `background_process start` で launch だけ行い、tool 内でジョブ終端まで待たない。`monitor` や `ready.pattern` で終端検知を待つのではなく、local terminal `.status` / milestone / `bg-build-notify` / ntfy で後から拾う。local build / run も `background_build.ps1 start` で開始し `.status` と通知で完了を取り込む。remote 投入は `-Detached` を既定とし、launcher が `Start-Process` で worker を分離して即 exit する。正典: `docs/ai/decisions/2026-12-03-long-job-turn-release.md` / `docs/ai/decisions/2026-12-03-background-process-start-detached-launch.md`。
  - FPS source / dispatch overlay分離: GS診断・本命GS変更は `scratch/vendor_fps` 限定で、クラッシュ側 `scratch/vendor` へ混入しない。dispatch 改善は R004 candidate evidence overlay 限定で、静的/Ghidra候補の一括 apply は禁止。当面は hybrid static + runtime register。
  - candidate runner fast env: local dispatch candidate loop 既定は heap/sched/state diag のみ。PERF_LOG/GS_STATS/full diagnostic は FPS・GS・heap原因解析の個別 run だけ。
  - hybrid batch 評価は `registration correctness` / `execution confirmation` / `runtime stability` を分離する。`DETERMINISTIC` は candidate が実際に呼ばれた保証ではない。当面は A 候補 1 件を基本にし、B/C 候補は同一 dispatch 系統の根拠があるときだけ 1〜3 件添える。
  - 実行中 runner/build を理由なく停止しない。完了判定は status だけでなく log 末尾と成果物の更新日時・サイズを併せて見る。
  - 低 FPS 制約: GS raster 律速が主因候補。GS 実処理・DMA/GIF/VIF・frame buffer 診断を無効化して FPS を稼ぐ方針は取らない。
  - FPS 改善の main 統合前提: `scratch/vendor_fps` 分離は安全に評価するための一時措置であり、最終形は main dispatch tree `scratch/vendor` への統合。pure speed control run と state / audit nonimpedance gate は FPS 側採用判定ではなく main 統合 admission として扱う。nonimpedance gate 不通過時は Step2 全体を不採用にせず、空 bounds 早期 return、depth read/write span 分離、primitive bounds ベース page span 化などの小変更単位で state hash と demo 区間 host_avg を A/B 比較し、GS 完了タイミングのずれが原因ならその旨を統合可否判断材料として報告する。正典: `docs/ai/decisions/2026-12-03-fps-main-integration-admission-gate.md`。
  - Snapshot 運用: vendor scratch を編集元、main snapshot を正典とし、snapshot 出力先だけへ恒久物を置かない。正典 rule: `docs/ai/rules/r004-snapshot-canonical-source-rule.md`
  - Runner watch 正典 rule: `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`。runner watch JSON は `progress.stallSeconds:null` と `logStallSeconds:300` を既定で含める。
  - WinDbg が必要な場合は `docs/ai/reference/windbg-ps2recomp-crash-analysis.md`。native RIP と guest PC を分離し、EXE / PDB / MAP の対応確認を必須とする。
  - relay run 完了ミラー: `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` は remote run が `done` / `failed` / `stopped` へ達した時点で、成果物回収より先に local `<slug>_run.status` / `.log` / `.watch.json` / `.meta` を書き、終了コード（overall / buildExit / runExit）だけを通す。成果物の有無や PDB 判定は完了シグナルに混ぜず、回収時に自ら判定する。適用は変更後に開始する relay ジョブからで、実行中ジョブへは遡らない。
  - wakeup は「想定最大＋余裕」の保険に限定し、完了検知は local terminal `.status` / `bg-build-notify` / relay run 完了ミラーを原則とする。ただし **FPS gate run は通知原則の例外**。FPS ランナーは通知待ちにせず run 中に remote status/log を能動確認し、その3の目安 2 点（前回壁の通過証跡・計測区間の perf サンプル十分）がそろった時点で自ら remote stop する。例外正典: `docs/ai/decisions/2026-12-03-fps-runner-notification-exception.md`。
  - 2系統の位相ずらし: 片方の系統で長時間処理を開始したら、もう片方の系統の直列作業を進める。両系統が同時に待ちへ入る進め方は避ける。
  - 待機中の先行作業は結果に依存しない範囲だけに限定する: 列挙済み候補の事前監査（main の return stub 残り分を含む）、取得済み perf ログ同士の比較・解析、記録の追いつき。候補選定と報告書の結果欄は run 結果の到着後に書く。

### jump-in 欠落系統の標準手順（要点）

手順と候補状態表の正典: `docs/ai/reference/r004-jump-in-gap-loop.md`（適用・棄却の判定が発生するたびに更新するのはこのファイルの候補状態表）。

- **止点の分類が先**: 未登録 target への self-jump spin / semaphore 等での wait / ループに分類してから修正に入る。分類の根拠は採取ダンプ 2 回分の diff と `[guest-branch:missing-target]` ログ。
- **候補の列挙は静的にまとめてよい**: 止点を含む生成関数のアドレス範囲と register table を突き合わせ、case/label とテーブル行の無い jump-in 先を一括列挙する。優先順位は runtime 証拠 > refs 多数 > 隣接登録行。
- **テーブル追加は常に 1 件ずつ**: 1 件追加（`tools/r004/pipeline/r004_apply_dispatch_entries_v2.py` 経由・候補ファイルは 1 件）→ 増分ビルド（通常経路）→ 採取 run（full env）で終端が動いたか・前進したか・状態が安定かを検証する。
- **後退したら 1 件取り消し**: 到達点が後退した場合はその 1 件を取り消し、棄却と理由を候補状態表へ記録して次へ進む。
- **一括再生成・一括登録は禁止**: review 系統で jump-in case の fall-through 意味が変わり退行した実績（`docs/ai/decisions/2026-12-02-review-line-closure.md`）。**例外（型限定・このバッチ限り）**: return stub 型（対象 stub 関数の範囲内で、nop 列の末尾の `jr $ra` を指し、追加行が同一 stub 本体への `REGISTER_BLOCK_ENTRY` であるもの）の一括登録は `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md` の形状条件・手順・退行時の二分探索に限って許可（2026-12-03 承認）。形状外の候補（nop 前置なしの epilogue 138 件級）と一括再生成は引き続き禁止で、単点サイクルで扱う。
- **env 固定**: 到達点の比較に使う run は candidate runner 正典 env 5 変数（`PS2X_CALLBACK_STACK_DIAG=1`・`PS2X_R004_DIAG_STOP=1`・`PS2X_STATE_HASH=100`・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_SCHED_DETERMINISTIC=1`）を揃える。env の違う run の結果を到達点比較に使わず、ベースライン再現までは「真の止点」を確定扱いしない。
- **判断ゲート**: jump-in 登録のテーブル行追加は本タスク範囲内で 1 件ごとのユーザー判断を不要。それ以外（wait の機構・IOP 側・入力・FPS 変更など）は単点変更案として報告しユーザー判断を仰ぐ。

### ビルド実行経路の使い分け（heavy / normal・2026-12-03 指示）

- **ヘビービルド（`S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_heavy.ps1`・Strata を止めて回す）**: フルビルド／クリーンビルド、ビルド時間そのものを計測するビルド（競合で計測値が汚れる）、巨大 TU を含む大量ステップのビルド、見込み 10〜15 分超のビルドは原則こちら。Strata 稼働中に並列コンパイルを回すと空き RAM が大きく落ちてコミット圧が上がる実績があるため、重いビルドは機械を独占させる。
- **通常ビルド（`S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1`・Strata を生かしたまま）**: 増分ビルド（数ファイル〜runtime のみ・数分級）、ランナー実行はすべてこちら（採取・ベースライン等）、jump-in 単点サイクル（1 件追加 → 増分ビルド → 採取 run）はこちらで回す（ヘビーの停止・復帰を毎回挟まない）。
- **迷う場合**: 「計測目的か」「ビルド中に並行して進める解析・記録があるか」で判断。前者ならヘビー、後者があるなら通常を優先。
- **jump-in 単点サイクルの増分ビルドは ninja ツリーで行う**: `pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build`（出力 `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`）。採取 run・ベースライン run はこの exe を起動する。`cmake --build scratch/build/PS2Recomp` は VS/MSBuild ツリーで unity でないため generated の大量再コンパイルになり、書き出す exe も run が使わない場所になる（2026-12-03 実測: 80 秒経過で state=running・`scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe` は 12/02 08:38:43 のまま）。サイクルでは使わない。
- 記録の正典: `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`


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
# fast candidate build
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_build -Command "cmake --build scratch/build/PS2Recomp --config Release --target ps2EntryRunner" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# candidate runner (fast default: candidate loop用。PERF/GSStats/log負荷を削り、heap診断は保持)
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_run -Command '$env:PS2X_CALLBACK_STACK_DIAG=1; $env:PS2X_R004_DIAG_STOP=1; $env:PS2X_STATE_HASH=100; $env:PS2X_GUEST_HEAP_GUARD=0; $env:PS2X_SCHED_DETERMINISTIC=1; & "scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe" "scratch/extracted/SLPM_666.60"' -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# full diagnostic candidate runner (FPS/GS原因解析・heap再検査が必要なときだけ)
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start <slug>_full_diag_run -Command '$env:PS2X_CALLBACK_STACK_DIAG=1; $env:PS2X_PERF_LOG=1; $env:PS2X_GS_STATS=1; $env:PS2X_R004_DIAG_STOP=1; $env:PS2X_STATE_HASH=100; $env:PS2X_GUEST_HEAP_GUARD=0; $env:PS2X_SCHED_DETERMINISTIC=1; & "scratch/build/PS2Recomp/ps2xRuntime/Release/ps2EntryRunner.exe" "scratch/extracted/SLPM_666.60"' -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch

# harvest / state compare / audit / apply
python tools/r004/r004_harvest_run_targets.py --log scratch/<slug>_run.log --out scratch/r004_candidates_<slug>.txt --generated-dir scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated --register scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp
python tools/analysis/r011_state_hash_compare.py scratch/<prev>_run.log scratch/<slug>_run.log
python tools/r004/audit_register_symbols.py --candidate scratch/r004_candidates_<slug>.txt
python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_<slug>.txt --apply

# docs pointer check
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

| ユーザー指示の内容（要旨） | 記録の正典 |
|---|---|
| PCSX2 CPU/software rendering・長時間ビルド/runner は background 起動 | `docs/ai/decisions/2026-11-26-pscx2-cpu-only-and-background-rebuild.md` |
| ISO gate | `docs/ai/decisions/2026-11-26-research-phase-iso-gated.md` |
| ISO・BIOS 待受パス | `docs/ai/reference/external-input-paths.md` |
| PS2Recomp scratch patch 限定 | `docs/ai/decisions/2026-11-26-ps2recomp-msvc-scratch-patch.md` |
| R010 callback stack 隔離実験 | `docs/ai/decisions/2026-11-26-r010-callback-stack-isolation-experiment.md` |
| R010 heap 原因特定・修正判断ゲート | `docs/ai/decisions/2026-11-26-r010-heap-alloc-failure-cause.md` |
| 方式 B 暫定・ゲート G1〜G4 | `docs/ai/decisions/2026-11-26-provisional-architecture-b-with-gates.md` |
| Ghidra 環境分離 | `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md` |
| `osdsrc` payload copy base 静的方針 | `docs/ai/decisions/2026-11-26-osdsrc-payload-copy-base-static-policy.md` |
| R004 runner source snapshot | `docs/ai/rules/r004-snapshot-canonical-source-rule.md` |
| dispatch evidence overlay | `docs/ai/decisions/2026-11-30-ps2recomp-dispatch-evidence-overlay.md` |
| crash/FPS parallel mapping | `docs/ai/decisions/2026-11-30-parallel-crash-fps-relay.md`、`docs/ai/decisions/2026-11-30-remote-114-fps-local-crash-parallel-mapping.md` |
| FPS source separation | `docs/ai/decisions/2026-11-30-fps-source-separation-external-review-v3.md` |
| candidate runner fast env | `docs/ai/decisions/2026-11-30-candidate-runner-fast-env-and-fps-priority.md` |
| FPS result crash nonimpedance gate | `docs/ai/decisions/2026-11-30-fps-result-crash-analysis-nonimpedance-gate.md` |
| wakeup notification-first | `docs/ai/decisions/2026-11-30-wakeup-notification-first.md` |
| ntfy priority3 / no-script notification integration | `docs/ai/decisions/2026-12-01-ntfy-priority3-no-script-notifications.md` |
| local build stop threshold relaxation | `docs/ai/decisions/2026-12-01-local-review-build-stop-threshold-relaxed.md` |
| 重量級 build remote 投入と local 用成果物取得 | `docs/ai/decisions/2026-12-01-heavy-remote-build-artifact-policy.md` |
| `.114` resource 確認は同一 SSH 鍵の振り分け接続 | `docs/ai/decisions/2026-12-01-114-same-ssh-dispatch-resource-query.md` |
| ビルド実行経路の使い分け（heavy / normal） | `docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md` |
| jump-in 一括禁止の例外ポインタ化（return stub 型の型限定一括を承認） | `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md` |
| 形状外 138 件は単点維持（追加判断なし）・vendor_fps rebase 承認 | `docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md` |
| main→vendor_fps 766（現 764）登録行 full rebase 承認（main 側変更なし） | `docs/ai/decisions/2026-12-03-full-766-register-rebase-approval.md` |
| FPS gate run 早期打ち切り（perf 区間確保・壁通過証跡があれば stop、main 系統は対象外） | `docs/ai/decisions/2026-12-03-fps-gate-early-stop.md` |
| FPS ランナーは通知原則の例外（その5）: run 中に status/log を能動確認し、目安2点充足で remote stop | `docs/ai/decisions/2026-12-03-fps-runner-notification-exception.md` |
| FPS の次工程は main run 待機中に perf 窓比較設計を進める（その6・DriveReview Stage3 項目5 は前提にしない） | `docs/ai/decisions/2026-12-03-fps-perf-window-comparison-design.md` |
| FPS 改善は main dispatch tree 統合を前提とし、pure speed / nonimpedance gate は main admission として扱う（その8） | `docs/ai/decisions/2026-12-03-fps-main-integration-admission-gate.md` |
| 長時間ジョブ投入は turn を保持せず status / 通知で拾う（その11） | `docs/ai/decisions/2026-12-03-long-job-turn-release.md` |
| 長時間ジョブ投入は detached launcher でターン手放し（その12） | `docs/ai/decisions/2026-12-03-background-process-start-detached-launch.md` |

## 静的解析環境 Ghidra / PS2 Emotion Engine（本プロジェクト固有）

- 導入済み: Ghidra 12.2 + Eclipse Temurin JDK 25.0.5.1+2 + ghidra-emotionengine-reloaded v2.1.39。置き場所は `S:\AppS\Ghidra_PS2`（プロジェクト外）。グローバル `PATH` / `JAVA_HOME` は未変更で、`JAVA_HOME` は起動スクリプトがプロセス内でのみ設定する。
- 使い方（起動・headless 手順・自作スクリプト一覧・つまずく点）の正典は `docs/ai/reference/ghidra-ee-environment.md` 1 本。プロジェクト内にメモコピーを作らない。
- 選定根拠と環境分離の方針（恒久）: `docs/ai/decisions/2026-11-26-ghidra-ee-analysis-environment.md`。恒久運用・実測制約・MCP 判断: `docs/ai/reference/ghidra-ee-environment.md`。導入の進捗と検証結果の状態記録（archive 対象）: `docs/ai/tasks/2026-11-26-ghidra-ee-analysis-env.md`。
- 対象 ELF（`scratch/extracted/SLPM_666.60`）は読み取り専用。Ghidra の解析結果・プロジェクト・報告は `S:\AppS\Ghidra_PS2\projects` と `S:\AppS\Ghidra_PS2\work` に置き、リポジトリへコミットしない。
- 既存 PS2Recomp 環境（`scratch/build/PS2Recomp`・`ps2_analyzer`・`ps2EntryRunner`）と生成 C++ は Ghidra 側から変更しない。Ghidra は補完であり置換ではない。
- Ghidra の出力は推定として扱い、命令・アドレス・参照関係との照合を経てから確定扱いにする。特に syscall 名・関数境界・decompiler の変数名は単独で正解としない。
- Ghidra MCP は未導入。恒久判断と再評価条件 3 件の正典: `docs/ai/reference/ghidra-ee-environment.md` §「MCP 導入判断（未導入・恒久判断）」。条件を満たすまで導入しない。導入を判断した場合は `docs/ai/decisions/` に新エントリを作成する。

## 記録の規約（本プロジェクト固有）

- Memory Bank のファイル構成・更新タイミング・アーカイブ規則の正典: `docs/ai/memory-bank-guide.md`。Git commit / push 手順の正典: `docs/ai/workflows.md`。`docs/ai/rules/` には恒久ルール 4 本がある（一覧は「記録の規約」）。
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
  - `docs/ai/tasks/2026-11-28-hokuto-audit-remediation.md`（監査是正）
  - `docs/ai/tasks/2026-11-29-hokuto-research-shiteki.md`（現行長期タスク）
  - `docs/ai/tasks/2026-11-30-parallel-crash-safe-investigation.md`（並行 crash-safe 調査）
  - `docs/ai/tasks/2026-11-30-ps2recomp-dispatch-resolution-improvement.md`（dispatch resolution 改善）
  - `docs/ai/tasks/2026-11-30-ps2recomp-dispatch-additional-investigation.md`（dispatch additional 調査）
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
  - `docs/ai/known-issues/KI-20261127-16-r004-run65-stack-overflow.md`（run65 stack overflow の状態記録）
  - `docs/ai/known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md`（タイトル低 FPS と入力確認）
  - `docs/ai/known-issues/KI-20261201-18-fps-remote-pure-unset-runner-exit-1.md`（FPS pure-unset gate の remote runner exit 1）
  - `docs/ai/known-issues/KI-20261203-19-runner-start-before-link-completion-crash.md`（runner 起動时机と link 完了待ち）
  - `docs/ai/known-issues/KI-20261203-19-run-start-accessviolation-after-1fb510-apply.md`（0x1fb510 適用直後の access violation 状態記録）
  - `docs/ai/known-issues/KI-20261203-20-vs-tree-build-wrong-exe-in-jumpin-cycle.md`（jump-in サイクルで VS/MSBuild ツリーを使うと run が使わない exe になる）
  - `docs/ai/known-issues/KI-20261203-21-r011-compare-basename-collision.md`（r011 compare の basename 衝突と一意名回避）
  - `docs/ai/known-issues/KI-20261203-22-fps-pure-speed-off-log-ram-divergence.md`（FPS pure speed off-log build / 診断 env 差の RAM 分岐）
  - `docs/ai/known-issues/KI-20261203-23-background-process-start-detached-launch.md`（`background_process start` の長時間プロセス投入が返らない問題と `-Detached` 是正）
  - 解決済みは `docs/ai/known-issues/archive/`（現在 0 件）
- `docs/ai/reference/` の正典一覧:
  - `docs/ai/reference/external-input-paths.md`（ISO・BIOS 待受パス）
  - `docs/ai/reference/ghidra-ee-environment.md`（Ghidra 運用・実測制約・MCP 判断）
  - `docs/ai/reference/hokuto-data-sources.md`（データ出典）
  - `docs/ai/reference/guest-heap-allocator-layout.md`（guest heap / allocator 住所・診断観測・追加手順・hang signature）
  - `docs/ai/reference/r004-dispatch-candidate-loop.md`（R004 dynamic dispatch candidate loop / hybrid batch 評価 / candidate evidence overlay / apply-audit-build-run 手順 / watch・snapshot・低FPS 制約）
  - `docs/ai/reference/r004-jump-in-gap-loop.md`（jump-in 欠落解決の標準手順: 分類→静的列挙→単点適用→増分ビルド→採取 run 検証 / 候補状態表の更新先 / 採取ダンプ標準構成と frame.png）
  - `docs/ai/reference/hk-idx-container-layout.md`（hk_i.idx 索引レイアウト・hk_b.bin entry 配置規則・抽出手順）
  - `docs/ai/reference/ps2recomp-scratch-environment.md`（PS2Recomp 環境の再構成・L1〜L3 再現手順）
  - `docs/ai/reference/ps2-performance-baseline.md`（perf baseline / GS 窓解析 / FPS 調査許可境界）
  - `docs/ai/reference/windbg-ps2recomp-crash-analysis.md`（WinDbg クラッシュ解析手順）
- `docs/ai/rules/` の恒久ルール:
  - `docs/ai/rules/canonical-pointer-rule.md`（正典ポインタ・archive 対象の区別）
  - `docs/ai/rules/ps2recomp-scratch-and-diagnostics.md`（PS2Recomp scratch 運用・ランタイム診断・スクリプト置き場）
  - `docs/ai/rules/pcsx2-cpu-only-and-build-monitoring.md`（PCSX2 CPU-only・長時間ビルド待機禁止・実コマンド）
  - `docs/ai/rules/r004-snapshot-canonical-source-rule.md`（R004 runner source の vendor scratch → main snapshot 方向。`tools/r004/snapshot_runner_sources.py` の削除再生成で `runner_config/harvest/` や `tools/r004/pipeline/` だけへ恒久物を置かない）
- 恒久スクリプト（git 追跡対象）: R004 pipeline は `tools/r004/`、汎用解析は `tools/analysis/`。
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
- patch レコード（git 追跡対象）: `tools/analysis/patches/ps2recomp-scratch-modifications.patch`（PS2Recomp 調査 clone の変更 15 ファイル分。再生成と往復検証は `python tools/analysis/ps2recomp_patch_sync.py --vendor scratch/vendor/PS2Recomp --probe scratch/vendor_probe/ps2recomp_base --out tools/analysis/patches/ps2recomp-scratch-modifications.patch --verify-probe scratch/vendor_probe/ps2recomp_base2 --base-sha ccc1655f4fe015b1615eb1a5d63e15acf6d69561`（2026-11-29 実測 `patch_files=12 / gap_files=0`、2026-12-01 実測 `patch_files=15 / gap_files=0`）。再クローン時は `docs/ai/reference/ps2recomp-scratch-environment.md` §0.1 で `scratch/` 内へ再適用する。vendor をリポジトリの恒久コードとして変更しない）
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
│       ├── tasks/                  # 18 本。一覧は「記録の規約」。archive/ は 0 件
│       ├── known-issues/           # KI-20261126-01..14 / 20261127-15..16 / 20261128-17 / 20261201-18。一覧は「記録の規約」。archive/ は 0 件
│       ├── reference/              # 9 正典。一覧は「記録の規約」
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
