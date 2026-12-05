# リモートタスク: review 系統の閉鎖記録とメイン側クラッシュ調査への採取移植

**Status**: 進行中（§35 通信完了条件静的解析完了・wall は main thread 死亡の jump-in 欠落（0x1e1a70 既知候補・再投入禁止））
**Next Action**: §35 記録済み。wall 解決は KI-20261204-25 / decision 2026-12-04 に従い sema4/10 signal 経路 + pump/record manager lifecycle 診断 + scheduler 優先度反転確認を別タスクで扱う。RPC プール重複は KI-20261205-32。
**Date**: 2026-12-02
**Origin**: remote received
**Source**: 2026-12-02-review-closeout-mainline-capture.md
**Received**: 2026-12-03

受領プロジェクト: HokutoConvert
受領は次の形で、受領プロジェクトを --root で明示して行うこと：
`task_manager --root "S:\Documents\Kilo_Commons\HokutoConvert" receive --file "2026-12-02-review-closeout-mainline-capture.md"`

## 背景（必要な範囲のみ）

- review（GhidraRebuild）系統は、table 再生成ゲートの検証結果（vblank 2523 到達も request init 未実行・0x10cac0 停止・描画なし）を受けて、ユーザーが閉鎖を決定した。
- メイン側クラッシュ調査は diag128（終端 0x1fb510・vblank 30700）まで到達済みで、0x1fb510 の正体特定が残っている。
- 採取の仕組み（R013）は review 側 runtime コピーに実装済みで、停滞検出→ダンプ取得→自動終了まで実証済み。

## 実施事項（全8件）

### 1. review 系統の閉鎖記録

Stage 3 タスク（docs/ai/tasks/archive/2026-12-02-drivereview-stage3-split-compare.md）の記録を、ゲート実施・検証結果・閉鎖決定・得られた知見（分割 body は fall-through 前提のコードで仕事が抜け、巨大 head の線形実行がブートを運んでいた面がある）まで含めて完結させる。判断の正典として decisions にも閉鎖の記録を残す。

### 2. review 側の残作業確認

review 側で進行中のビルド／run が残っていないことを確認する。再生成スクリプト・採取装置・decisions は資産として保持し、削除しない。

### 3. メイン側 Ninja ビルド系統の新設

review 側の Ninja 系統（ninja_review_dev_noltcg.ps1 と configure 一式）を雛形に、メイン側の生成物一式（vendor 側、diag128 適用済みの現行状態）を対象とする Ninja 系統を新設する。設定は review 側の configure を踏襲し、対象ツリーとビルド出力先だけをメイン側に変える。VS 系統は従来通り残す。

### 4. 採取＋早送りの仕組みのメイン側への移植

review 側 runtime コピーに実装済みの採取一式（R013）を、メイン側 runtime コピーへ移植する。移植後も次の性質を保つこと：

- 停滞判定は進行カウンタ（vblank／DMA／GIF／GS 書き込み）の停止を主信号とする
- ダンプには RDRAM 全体、EE コンテキスト、スケジューラ snapshot、GS／DMA カウンタ、IOP 側の状態（到達可能な範囲。到達できない部分は報告に明記）、直近 tick 状態のリングバッファを含む
- 早送り（環境変数で目標 vblank を指定し、到達まで観測・描画を最小化する）を含む

移植箇所は review 側の変更記録と対応づけて、報告に残すこと。

### 5. 検証

- 通常 run で現行ベースライン（diag128、終端 0x1fb510、vblank 30700 到達）が再現すること
- 採取 run で停滞検出が発火しダンプが取れること
- 早送り経由の到達状態が通常 run と一致すること

ビルドはメイン側 Ninja 系統とし、起動は background_build_heavy.ps1 の start に -AutoRunCommand（検証／採取 run のコマンド）と -AutoRunName（run の slug）を渡し、ビルド成功直後に run が自動起動する形にすること。

### 6. 0x1fb510 の正体特定

採取を2回行い差分で再現性を確認した上で、0x1fb510 で EE が何を待っているかを特定する。読みに行っているアドレス、期待値、その値を書くはずの主体（DMA／CDVD／IOP 応答等）の候補、IOP 側の応答状態を、ダンプと生成ソースの静的解析から示すこと。

### 7. キー入力が効かない問題の特定と修正（KI-20261128-17 の引き継ぎ）

タイトル画面の低FPSと入力受領未確認は、既存の既知問題 KI-20261128-17（Open）として調査済みで、入力の plumbing 詳細は `scratch\r004_input_acceptance_investigation.txt` にまとまっている。本件はその続きとして実施し、既存の記録と暫定解釈を前提にすること。ユーザーはメイン側ビルドの画面確認でもキー入力が効かないことを実測している。

既存調査で残っている論点：

- 本タイトルが実際に使う pad API 経路の確定（libpad の scePadRead か、libpad2 の scePad2* か）
- scePad2CreateSocket が未観測で、scePad2Read が 0 を返している可能性
- sub_0029A3C8／sub_0029A4A0／sub_0029A570 の pad2 stub 誤分類候補（本来は request／table completion helper の可能性）と、skip 版への置換による単一原因実験（KI の検証候補4）
- scePad2* 呼び出しと戻り値の low-volume ログによる入力診断（KI の検証候補5）

現在のメイン側ビルドと場面で入力受領を確認し、原因を特定して修正する。修正後は、画面上で確認できる応答か入力状態のログで、キーが届くことを示すこと。

### 8. フレームレートの改善（既存FPS調査と KI-20261128-17 の引き継ぎ）

フレームレートは既存の別調査系統（FPS系統）と KI-20261128-17 で調査済み。本件はその成果を引き継ぐ続きとして実施し、ゼロから測り直さないこと。前提となる記録：

- `docs/ai/reference/ps2-performance-baseline.md`（恒久調査記録）
- KI-20261128-17 の計測：低FPSは初期化／loading 区間の症状で、同 EXE のタイトル安定区間では guest_vps 60.0／host_fps 59.8 まで回復した実測がある。主要候補は GS CPU backend の保守 batch 化（alone time 25〜94%）だが、logging overhead と request loop 負荷は未分離
- decisions `2026-12-01-host-fps-1000-abolition`（PS2X_HOST_TARGET_FPS=1000 は廃止済み）
- decisions `2026-12-01-import-fps-gs-diagnostics-step1-main-vendor`（GS 診断 Step1 はメイン側 vendor へ反映済み。Step2 の batching 変更は意図的に未反映）

ユーザーの実測では、現在のメイン側ビルドの場面（0x1fb510 へ向かう起動経路）で約13fpsしか出ていない。既存の診断（PS2X_PERF_LOG／PS2X_GS_STATS）と KI の検証候補を使い、この場面で何が支配的かを特定し、60fps に張り付くことを目標に改善する。Step2 相当の GS 本体変更が必要と判断した場合は、適用せずに報告へ含めてユーザー判断を仰ぐこと。改善前後の fps は同じ場面で実測し、報告に含めること。

## 範囲と進め方

- 変更前に現状態をコミットして保全すること
- 変更対象ファイルの差分が必要分のみで内容が正しいことを確認すること
- diag の適用状態（diag128 まで）には手を入れない
- 特定の結果として修正が必要になった場合は、本タスクの範囲外とし、最小の単点変更案として報告に含めてユーザー判断を仰ぐこと

## 報告

- 報告ファイルは受領プロジェクトの reports/ へ `2026-12-02-review-closeout-mainline-capture-report.md` の名前で作成し、完了後はそのプロジェクト側で commit と push まで行うこと
- 報告には「完了した件数／総数」と「すべて完了したかどうか」を表示すること
- 報告には、採取にかかった時間と runtime 増分ビルドの実測時間を含めること

## 進捗記録（2026-12-02 夜）

- 項目1: 完了（閉鎖記録 `docs/ai/decisions/2026-12-02-review-line-closure.md`、Stage3 task 閉鎖・end、報告 `reports/2026-12-02-drivereview-stage3-split-compare-report.md`）。
- 項目2: 完了（review 側 ps2EntryRunner プロセス 0・heavy lock released・worker task Ready）。
- 項目3: 完了（`tools/analysis/r004/ninja_main_dev_noltcg_configure.ps1`・`ninja_main_dev_noltcg.ps1` 作成、configure 成功 35.7 秒）。
- 項目4: 移植編集完了・ビルド検証待ち（メイン側 `ps2_runtime.cpp` へ R013 装置一式。検証は項目5 の main_ninja_build_1 で行う）。
- 項目5: 進行中（main_ninja_build_1 を 2026-12-02 23:34 JST heavy 起動・AutoRun=main_capture_run_a。採取スクリプト 3 点作成済み: `docs/ai/tmp/main_run_capture.ps1`（DIAG_STOP なし・stall ダンプ）/ `main_run_baseline.ps1`（STATE_HASH）/ `main_run_fastforward.ps1`（TARGET_VBLANK 30700・MINIMAL_PRESENT））。
- 項目6: ダンプ待ち。
- 項目7: 素材確認済み（`scratch\r004_input_acceptance_investigation.txt`・KI-20261128-17 triage）。runtime 変更はメイン build 完了後。
- 項目8: .114 relay 経由で進行中（訂正タスク `2026-12-03-mainline-capture-fps-correction.md` と併せて実施）。
- 関連発見: `docs/ai/known-issues/KI-20261202-20-remote-ninja-c1002-unity-batch32.md`（remote ninja unity batch 32 の C1002 と batch 16 緩和）。

## 項目5 検証実測（2026-12-03 未明）

- main ninja full build 実測: **30分55秒・exit:0**（143 unity ステップ・link 込み。比較: VS full build_4 56分23秒 / build_8 58分11秒）。AutoRun で `main_capture_run_a` 起動（23:34→01:03→01:19）。
- 採取A 実測（`scratch/r013_stall_dump_main_a`・ダンプ9点揃う）: stall vblank=16660・pc=0x1fe6c0（ra=0x280dd4）・dma/gif=7150・gs_write=0・elapsed 920秒（約18vps）。gp_watch: allocator 生成済み（base=0x8cb140・end=0x1fcb140・size=0x1700000・used=0x15957a0・used_list 117件）・record_pool=0x1e51040 生成済み・request gp788C/7888/78A0/78A4=0。scheduler: thread1 走行（status=5）、thread2-4 semaphore 4/9/10 で wait。
- 止点の機構（実測）: `[guest-branch:missing-target] IndirectCall JALR source=0x280dcc target=0x1fe6c0` → 未登録のため self-jump spin。0x1fe6c0 は part_008 の `sub_001FAFF0_0x1faff0`（0x1faff0-0x200220）内の nop 列末尾の `jr $ra`。jump-in label/case なし。register table に 0x1fe6c0 の行なし（0x1fb510 も未登録、0x1fb5f0 のみ登録済み `[257402]`）。
- ベースライン未達（diag128: 0x1fb510・vblank30700 に未到達）。切り分け3軸: (1) Ninja 系統 (2) 採取装置移植 (3) env ゲート差。確定済みの env 差: 採取A は candidate runner 正典5変数のうち `PS2X_SCHED_DETERMINISTIC=1`・`PS2X_GUEST_HEAP_GUARD=0` を欠く（diag 系 run は設定済み）。→ `docs/ai/tmp/main_run_baseline.ps1` を正典5変数に修正、`main_run_capture_fullenv.ps1` 新規（採取+full env・DIAG_STOP なし）。
- 実行計画（local 直列・1本ずつ）: 採取B（partial env 2本目・決定性比較中・01:19 起動）→ baseline full env（DIAG_STOP+STATE_HASH・0x1fb510@30700 再現可否）→ 採取C full env（正しい env での真の止点特定）→ 項目6 正体特定（0x1fe6c0 と 0x1fb510 は同一 stub 関数 sub_001FAFF0 の jump-in 欠落系統）。修正（例: 0x1fe6c0 の table 1 行追加）は単点変更案として報告へ。
- fps_ninja_gate_1 未送信確定: 送信経路の実測失敗（`background_build_remote.ps1` が Invoke-Sync の robocopy で SMB 認証失敗・ssh start 前終了）。remote 側アカウント無変更・ローカル資格情報破損（KI-20261202-21）。到達確認手順（dispatch.log・job フォルダ・.status）を遵守し「送信済み」とは記録しない。資格情報修復後に再送。

## 項目5-6 検証実測（2026-12-03 未明・続き）

- **ベースライン再現 確定**: `main_baseline_run_1`（正典 env 5 変数・DIAG_STOP 込み・通常経路 run）elapsed **35分31秒・exit:0**・ログ 1,029,530 bytes。終端 **vblank=30700・0x1fb510**（`IndirectCall JALR source=0x280dcc target=0x1fb510` → `DirectJump target=0x1fb510` self-jump spin・ra=0x280dd4・`Game thread returned. PC=0x1fb510`・`[r004:diag] scheduler-collect-complete reports=1 last_pc=0x1fb510`）。`missing-target` は 3 行のみ（全て 0x1fb510 系統）、**0x1fe6c0 は unresolved として 1 回も出ない** → 3軸切り分けの env ゲート差が diag128 終端との差の原因（Ninja 系統・採取装置移植は非関与）。
- 終端の heap 余裕（同 run `[r010:heap-callback-summary]`）: heapEnd=0x1fcb180・heapLimit=0x2000000・callbackTop=0x1fd8000・minGap=0x10e80・worstGap=0xce80・allocCount=3・**allocFailCount=0**・guardHits=0 → 終端は heap/callback 不足ではない。
- **frame.png 実装のビルド検証**: obj コンパイル（`docs/ai/tmp/ninja_obj_compile.ps1`・実行中 runner を触らない）→ link 増分ビルド `main_build_framepng_1_build` elapsed **23秒・exit:0**（`ps2_runtime.lib` / `ps2EntryRunner.exe` の 2 ステップのみ・warning C4819 のみでエラーなし）。成果物 `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` 56,746,496 bytes @ 2026-12-03 02:23:42。二回目 `main_framepng_build_1` は `ninja: no work to do`・exit:0（5秒・差分なしの確認）。経路はいずれも通常ビルド（`background_build.ps1`）。
- **終端採取 run（frame.png 含む）起動**: `main_capture_fullenv_1_run`（02:29 起動・`docs/ai/tmp/main_run_capture_fullenv.ps1`・正典 env のうち DIAG_STOP なし＋`PS2X_STATE_HASH=100`＋採取装置・ダンプ先 `scratch/r013_stall_dump_main_fullenv`）。ntfy Priority 3 送信済み（DESKTOP-2FQON5Q）。
- 次の単点適用候補の準備: `scratch/r004_candidates_jumpin_1fb510.txt`（full env ベースラインの runtime 証拠・hits=2）と既存 `scratch/r004_candidates_diag128_fast_1fb5f0.txt`（confirmed_by_runtime_target=True）。audit は `NOT_REGISTERED 0x1fb510` の 1 件のみ（期待通り）。`r004_apply_dispatch_entries_v2.py` dry-run: `[gen] part_008 +2 edits / [reg] planned new table lines = 1`（part_000..016 の該当なし SKIP のみ）。**適用は終端採取 run 完了後（exe ロック解除後）に 1 件だけ**実施する。
- **終端採取 run 実測（frame.png 含む・`main_capture_fullenv_1_run`・elapsed 2448.91 秒・exit:0）**: ダンプ 10 点揃う（`scratch/r013_stall_dump_main_fullenv`）。meta: `reason=stall`・vblank=125100・`pc=0x1fb510 ra=0x280dd4`・dma=16711/gif=16711・gs_write=0・**`frame=1 frame_size=640x512`**。**`frame.png` 531,047 bytes は開鍵でき、内容は実表示画面（拳王と闘神の対戦シーン・GUARD/BOOST と AURA バー・タイマー 73・観客列）と一致** → 採取装置の frame.png 標準構成（提示 CPU バッファ経路）を実測で確認。DIAG_STOP なし run は 30700 を越えて 125100 まで進む（同じ pc=0x1fb510 の spin が継続）。
- **0x1fb510 単点適用（1 件）実施**: `python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_jumpin_1fb510.txt --apply` → `APPLIED: 2 generated edits, 1 register lines, 0 prototypes`（`case 0x1fb510u: goto label_1fb510;` part_008 L61009・`label_1fb510:` L63726・`g_ps2RecompiledFunctionTable[257346] = sub_001FAFF0_0x1faff0; // 0x1fb510`）。audit `verdict=PASS`（total_problems=0）。
- **適用後 増分ビルド（通常経路）**: `main_apply1fb510_build_1` elapsed **1分3秒・exit:0**（unity_0 + part_008 再コンパイル + link・exe 56,746,496 bytes @03:13:42）。
- **検証 run 起動**: `main_capture_fullenv_2_run`（03:15・ダンプ先 `scratch/r013_stall_dump_main_fullenv_2`・ntfy Priority 3 送信済み）→ 終端が 125100 から前進するか比較する。
- **検証 run 1 試行目のクラッシュ**: elapsed 6 秒・`exit:-1073741819`（0xC0000005）。ログ末尾は raylib 5.5 初期化直後（`WARNING: GLFW: Failed to determine Monitor to center Window`）で guest 実行前。同一 slug を 2 回 start したためログは上書きされ証拠は残らず、watch は `state=lost`（03:23:15・elapsed 3分7秒）を報告（runner は生存して進行）。状態記録: `docs/ai/known-issues/KI-20261203-19-runner-start-before-link-completion-crash.md`。
- **0x1fb510 適用の効果 実測（前進）**: `main_capture_fullenv_2_run`（2 試行目・pid 13104）完走。`[r013:capture] reason=stall vblank=108300 elapsed_s=2575.36`・meta `pc=0x1fb290 ra=0x280dd4`・dma/gif=16732（適用前 16711）・`Game thread returned. PC=0x1fb290`。missing-target は 0x1fb290 系統 3 行のみ（0x1fb510 は unresolved として出ない）。`r011_state_hash_compare.py` 比較: **vblank 100..30700 は全字段一致、vblank 30800 から ctx/gpr128/cpu/ram/sched が分岐**（= 適用が効いた点）。ダンプ 10 点（`frame.png` 516,935 bytes・開鍵でき、表示は適用前とは別の進行状態）。→ 次止点 **0x1fb290** 確定。
- **0x1fb290 単点適用（1 件）**: `scratch/r004_candidates_jumpin_1fb290.txt` → apply `APPLIED: 2 generated edits, 1 register lines`（`case 0x1fb290u: goto label_1fb290;` L61009・`label_1fb290:` L62891・table `[257186]`）。audit PASS（problems 0）。増分ビルド `main_apply1fb290_build_1` **exit:0**（exe 更新 04:25:01）。検証 run `main_capture_fullenv_3_run`（04:25:42 起動・ダンプ先 `scratch/r013_stall_dump_main_fullenv_3`・ntfy 送信済み）。
- **同一 thunk 群の登録状況（次候補の絞り込み）**: `// 0x<addr>: 0x80834d0  j func_20D340` が part_008 に 8 箇所。未登録は **0x1fad40・0x1fb090**（0x1fa950・0x1fac00・0x1faf10・0x1fb510・0x1fb770・0x1fb290 は登録済み）。
- 副次観測: 終端ダンプの `gs_write=0 vif_write=0` は実フレームと食い違う（カウンターが提示経路を捕捉していない）→ KI-20261128-17 に記録。
- **0x1fb290 適用の効果 実測（前進）**: `main_capture_fullenv_3_run` elapsed **34分1秒・exit:0**。`[r013:capture] reason=stall vblank=131300 elapsed_s=2038.24`・meta `pc=0x1fb180 ra=0x280f38`・dma/gif=16743（適用前 16732）・`Game thread returned. PC=0x1fb180`。missing-target は 0x1fb180 系統 2 行（`IndirectCall JALR source=0x280f30 target=0x1fb180`＋self-jump）。heap `[r010:heap-callback-summary]` callbackTop=0x1fd8000・minGap=0x10e80・**allocFailCount=0**。ダンプ 10 点（frame.png 含む・`scratch/r013_stall_dump_main_fullenv_3`）→ 次止点 **0x1fb180** 確定。
- **0x1fb180 単点適用（1 件）**: `scratch/r004_candidates_jumpin_1fb180.txt` → apply `APPLIED: 2 generated edits, 1 register lines`（`case 0x1fb180u: goto label_1fb180;` L61009・`label_1fb180:` L62530・table `[257118]`）。audit PASS。**thunk ではなく実コード先頭**（`// 0x1fb180: 0x8c850074 lw $a1,0x74($a0)`・part_008:62529）。
- **ビルドツリーの誤選 1 件（停止・理由記録）**: `main_apply1fb180_build_1` を `cmake --build scratch/build/PS2Recomp`（VS/MSBuild・非unity）で起動 → part_013..016 まで大量再コンパイル・80 秒経過で running、exe も run が読まない場所。ninja ラッパーへ切替のため停止。正典化: `AGENTS.md` §「ビルド実行経路の使い分け」にサイクルのツリー指定行、`docs/ai/known-issues/archive/KI-20261203-20-vs-tree-build-wrong-exe-in-jumpin-cycle.md`。切替後 `main_apply1fb180_build_2` **1分18秒・exit:0**（exe 56,746,496 @05:09:01）。
- **0x1fb180 適用の効果 実測（前進・小幅）**: `main_capture_fullenv_4_run` elapsed **30分56秒・exit:0**。`[r013:capture] reason=stall vblank=132800 elapsed_s=1853.23`・meta `pc=0x1fd3f0 ra=0x280dd4`・dma/gif=16744（適用前 16743）・tick=16800。missing-target は 0x1fd3f0 系統 2 行（`IndirectCall JALR source=0x280dcc target=0x1fd3f0`＋self-jump・**0x280dcc は 0x1fb290 を指していた site**）。ダンプ 10 点（frame.png 527,260 bytes・`scratch/r013_stall_dump_main_fullenv_4`）。前进幅が 30700→108300(+77600)→131300(+23000)→132800(**+1500**) と縮小 → 系統方針の判断事項として報告予定。
- **0x1fd3f0 単点適用（1 件）**: `scratch/r004_candidates_jumpin_1fd3f0.txt` → audit `NOT_REGISTERED 0x1fd3f0`（期待）→ apply `APPLIED: 2 generated edits, 1 register lines`（table `[259322]`）→ audit PASS。**`jr $ra` の return stub**（part_008:74019）。増分ビルド `main_apply1fd3f0_build_1` **1分10秒・exit:0**（exe 56,746,496 @05:45:57）。検証 run `main_capture_fullenv_5_run`（05:47 起動・ダンプ先 `scratch/r013_stall_dump_main_fullenv_5`・ntfy 送信済み）。
- **項目8 の after 計測 取得（remote `fps_ninja_gate_1`・.114・done）**: build.log 区切り実測 = job accepted 01:36:37 → gate 解放 03:01:38 → **configure 36秒**（03:01:38→03:02:14）→ **build 14分01秒**（03:02:14→03:16:15・exit:0・143 ステップ unity batch 16・`--parallel 4`）→ **run 8分53秒**（03:16:15→03:25:08・exit:0）。before（.114・VS）= configure 4分10秒 / build 35分06秒 / run 8分31秒 → configure+build 39分16秒 → **14分37秒（約 2.7 倍速）**。成果物 `scratch\build\PS2Recomp_fps_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe`（remote 側）。
- **vendor_fps tree の rebase 必要性 実測**: remote run.log 終端は `IndirectCall JALR source=0x280dcc target=0x1fc4c0`・`Game thread returned. PC=0x1fc4c0`（0x1fc4c0 は main 側では登録済み・候補表 `[257118]` 系の同 site）。つまり `scratch/vendor_fps` は jump-in 適用が未反映で古い止点（0x1fc4c0）で停止 → FPS 系統へ jump-in 成果を反映する rebase 判断が要る（単点変更案として報告）。
- **0x1fd3f0 適用の効果 実測（stall vblank 減少だが進行は前進）**: `main_capture_fullenv_5_run` elapsed **31分5秒・exit:0**・`[r013:capture] reason=stall vblank=130100 elapsed_s=1863.7`・`pc=0x1fcee0 ra=0x280dd4`・**dma/gif 16749**（16744 から増加）。`frame.png` は開鍵でき、タイマー **72**（run4 の 73 から 1 秒進行）・THOUGHTER の姿勢と位置が変化。→ stall vblank は前進判定に使えないと確定（基準は dma / frame / state-hash）。run4 vs run5 の state-hash 初分岐は vblank 30900（run3 vs run4 も 30900、run1 vs run2 は 30800）。
- **0x1fcee0 単点適用（1 件）**: `scratch/r004_candidates_jumpin_1fcee0.txt` → apply `APPLIED: 2 generated edits, 1 register lines` → audit PASS（`jr $ra` return stub・part_008:72402）。増分ビルド `main_apply1fcee0_build_1` **1分11秒・exit:0**（exe 56,747,008 @06:21:46）。検証 run `main_capture_fullenv_6_run`（06:22 起動・ダンプ先 `scratch/r013_stall_dump_main_fullenv_6`・ntfy 送信済み）。
- **0x1fcee0 適用の効果 実測（前進・ dma 最大増加）**: `main_capture_fullenv_6_run` elapsed **31分26秒・exit:0**・`[r013:capture] reason=stall vblank=132780 elapsed_s=1884.56`・`pc=0x1fe7f0 ra=0x280dd4`・**dma/gif 16779（+30）**・tick=17400。missing-target は 0x1fe7f0 系統 2 行。ダンプ 10 点（`frame.png` 502,739 bytes・開鍵確認: タイマー 72 のまま animation 状態が変わった＝THOUGHTER が起き上がり白服キャラクターと並立、下部の転倒キャラが消失）。allocFailCount=0。
- **0x1fe7f0 単点適用（1 件）**: `scratch/r004_candidates_jumpin_1fe7f0.txt` → apply `APPLIED: 2 generated edits, 1 register lines`（table `[260602]`）→ audit PASS（`jr $ra` return stub・part_008:80799）。増分ビルド `main_apply1fe7f0_build_1` **1分8秒・exit:0**（exe @06:56:28）。検証 run `main_capture_fullenv_7_run`（06:57 起動・ダンプ先 `scratch/r013_stall_dump_main_fullenv_7`・ntfy 送信済み）。
- **0x1fe7f0 適用の効果 実測（前進・ dma 最大増加）**: `main_capture_fullenv_7_run` elapsed **30分39秒・exit:0**・`[r013:capture] reason=stall vblank=128199 elapsed_s=1838.24`・`pc=0x1fd820 ra=0x280dd4`・**dma/gif 16896（+117）**・tick=16920。missing-target は 0x1fd820 系統 2 行。frame.png 539,326 bytes。allocFailCount=0。
- **0x1fd820 単点適用（1 件）**: `scratch/r004_candidates_jumpin_1fd820.txt` → apply `APPLIED: 2 generated edits, 1 register lines`（table `[259590]`）→ audit PASS（`jr $ra` return stub・part_008:75398）。増分ビルド `main_apply1fd820_build_1` **1分9秒・exit:0**（exe @07:30:22）。検証 run `main_capture_fullenv_8_run`（07:31 起動・ダンプ先 `scratch/r013_stall_dump_main_fullenv_8`・ntfy 送信済み）。
- **ユーザー決定（2026-12-03・方針回答）**: return stub 型 jump-in 欠落に限り**一括登録を許可**（このバッチ限り。他の型・一括再生成への拡張不可）。形状条件と手順（バッチ前に候補表へ記録、適用前ベースライン確定、一括適用→増分ビルド→full env run 検証、前進なら検証済み記録、退行なら二分探索で該当行のみ棄却、形状条件外は単点維持）の正典: `docs/ai/decisions/2026-12-03-return-stub-jumpin-batch-approval.md`。
- **形状条件による対象確定（実測）**: 列挙 `tools/analysis/r004/jumpin_return_stub_candidates.py`（nop 前置 1 件以上・命令語 `0x3e00008`・未登録）で `jr_ra_in_range=180 / unregistered=154 / 形状一致=16 / 形状外=138`。除外例 `0x1fb504` は `lq` 直後の epilogue（nop 前置なし）で形状条件外 → 単点側維持。バッチ 16 件: 0x1fb9e0・0x1fc110・0x1fc300・0x1fc640・0x1fc790・0x1fc960・0x1fd4e0・0x1fd550・0x1fd700・0x1fd890・0x1fd8e0・0x1fe490・0x1fe5a0・0x1fe670・0x1fe6c0・0x1ffe00（一覧 `scratch/jumpin_return_stub_list.txt`・candidate 恒久 `tools/analysis/r004/candidates/r004_candidates_jumpin_return_stub_batch.txt`）。audit 事前 `candidate_count=16 / not_in_register_count=16 total_problems=16`（期待値）・dry-run `part_008 +32 edits / +16 table lines / +0 prototypes`。形状条件に 0x1fe6c0（partial env 止点）が含まれることも確認。
- **次の実行順（決定反映）**: run8 終端を適用前ベースラインとして記録 → バッチ 16 件適用 → 増分ビルド `main_apply_returnstub_batch_build_1` → 検証 run `main_capture_fullenv_9_run`（判定: state hash 整合・dma/gif 16896 超・到達 pc が 0x1fd820 より後方・frame.png の animation 進行）→ 項目7 入力案。関連 commit `f015a93` `6d2bb09` `a09cbbd` push 済み。
- **手順1 完了（適用前ベースライン確定）**: `main_capture_fullenv_8_run` elapsed **36分20秒・exit:0**・`[r013:capture] reason=stall vblank=115788 elapsed_s=2178`・meta `pc=0x1fd700 ra=0x280dd4`・**dma/gif=16900**（16896 から +4）・tick=18000・allocFailCount=0。missing-target は 0x1fd700 系統 2 行（`IndirectCall JALR source=0x280dcc target=0x1fd700`）。ダンプ 10 点（`scratch/r013_stall_dump_main_fullenv_8`・frame.png 534,728 bytes・開鍵確認: **タイマー 70**（72 から 2 秒進行）＝THOUGHTER 空中・SHIN 白服で左側 crouch・GUARD バー表示）。runner 終了確認済み（process なし）。**0x1fd700 はバッチ 16 件に含まれる住所**。
- **手順2 完了（バッチ一括適用）**: `python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py scratch/r004_candidates_jumpin_return_stub_batch.txt --apply` → `candidates_applied=16`・`APPLIED: 32 generated edits, 16 register lines, 0 prototypes`。audit 再実行 → `not_in_register_count=0 / case_missing_count=0 / label_missing_count=0 / range_violation_count=0 / symbol_mismatch_count=0 / total_problems=0 / verdict=PASS`。増分ビルド `main_apply_returnstub_batch_build_1` **1分23秒・exit:0**（unity_0 + part_008 再コンパイル → link・exe 56,747,520 @08:29:48。**16 件一括でも単点 1 件（1分8秒〜1分20秒）と同程度**）。
- **手順3 実行中（検証 run）**: `main_capture_fullenv_9_run`（08:31 起動・ダンプ先 `scratch/r013_stall_dump_main_fullenv_9`・ntfy Priority 3 送信済み・DESKTOP-2FQON5Q）。判定基準と退行時の二分探索（8 件差し戻し案）は wakeup 手順に固定。
- **ユーザー回答 3 点（2026-12-03）**: (1) AGENTS.md §jump-in 要点の「一括再生成・一括登録は禁止」行は**禁止本体を残して例外ポインタ化**（return stub 型の型限定一括のみ・決定ファイル参照）→ 編集実施。(2) **形状外 138 件は追加判断なし**で線引き維持・単点サイクルのまま。(3) **vendor_fps rebase 承認**（計画順どおり: run9 判定 → 項目7 入力案 → vendor_fps rebase 実行 → 報告 2 本）。記録の正典: `docs/ai/decisions/2026-12-03-jumpin-batch-answer-fps-rebase.md`（rebase の手順も同ファイルに明記。local run 禁止・`background_build_remote.ps1 -SyncVendorFps` と gate profile を使用）。AGENTS.md §実行環境・ビルド運用の指示表に 2 行追加。
- **項目7 単点変更案（報告・未実装）**: `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_pad.cpp:42` の `const bool useGamepad = IsGamepadAvailable(kGamepad);` が true のとき keyboard 分岐（`:90`〜`:120`）が完全にスキップされる。ゲームパッド接続機ではキーボード入力が guest へ届かない。案は 2 点（いずれも単点・既定は無効）: (a) `:42` を env ゲートにして `PS2X_PAD_FORCE_KEYBOARD=1` のとき `useGamepad=false` にする。(b) `readState` の結果 bit mask を low volume（1 回/300 vblank 級）で `[padread]` 出力し、guest が pad を poll しているか確認する（現状メイン baseline ログに `padman`/`xpadman`/`libpad`/`scePad2`/`[padread]` 観測 0 件）。入力系統の変更なので判断依頼で、実装は承認後。状態記録: `docs/ai/known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md`。
- **項目7 実装（2026-12-03 回答「両方」で実施）**: `ps2_log.h` に `pad_force_keyboard_enabled()`（env `PS2X_PAD_FORCE_KEYBOARD`）と `pad_read_diag_enabled()`（env `PS2X_PAD_READ_DIAG`）を追加。`ps2_pad.cpp` の `readState` で (a) 環境変数 true 時に `useGamepad=false`（既定は無効＝従来挙動）(b) 末尾に low volume `[padread] calls=.. btns=0x.. useGamepad=0|1`（bit mask 変化時または 256 回に 1 回・`std::cerr`）。obj 単位でコンパイル検証済み（unity_0 6,161,885 bytes @08:57:38・エラーなし）。恒久 patch へ同期: `staged_files=16 patch_files=16 / applied_files=16 gap_files=0`（`ps2_pad.cpp` が新規追加）。
- **手順3 完了（return stub バッチ16件 検証済み前進）**: `main_capture_fullenv_9_run` `exit:0`・elapsed **37分30秒**・`reason=stall vblank=135500`・`pc=0x1e3050 ra=0x1d56bc`・dma/gif 16900→**17222（+322）**・tick=18600・allocFailCount=0。missing-target は 0x1e3050 系統 2 行（`source=0x1d56b4 target=0x1e3050`＋self-jump）。state-hash compare は run8 と vblank 100..30900 一致、31000 から分岐。退行なし → 二分探索不要。
- **0x1e3050 単点適用**: `scratch/r004_candidates_jumpin_1e3050.txt` → audit FAIL 期待 → apply `APPLIED: 2 generated edits, 1 register lines`（table `[232466] = sub_001E2F60_0x1e2f60`）→ audit PASS。増分ビルド `main_apply1e3050_pad_build_1` **12分13秒・exit:0**（exe 56,747,520 bytes @09:28:27）。検証 run `main_capture_fullenv_10_run` 起動済み（09:41・pid 2908）。
- **項目7 実行結果**: `main_pad_diag_run_1` `exit:0`・elapsed 5分52秒・`reason=target-vblank vblank=8109`・終端 `PC=0x297d98 RA=0x293bd8`・heap `allocFailCount=0`。しかし log に `padread` / `pad` / `padman` / `xpadman` / `libpad` / `scePad2` 観測 **0 件**。この区間では pad backend `readState()` の poll 痕跡が取れず、入力受け付けは未確認のまま。
- **項目8 その2 full rebase 実施**: `fps_rebase_gate_3` done で壁 `0x1ff3d0→0x1ff1a0` 前進。ユーザー承認により main-only register line の vendor_fps full rebase を実施。差分 764 件（766 から既存単点 2 件解消後）。事前監査 `tools/analysis/r004/register_diff_main_to_fps_preflight_audit.py` で `eligible_count=764 / excluded_count=0`。一括適用 `APPLIED: 1406 generated edits, 764 register lines, 0 prototypes`、audit PASS、適用後差分 0。検証 gate `fps_full_rebase_gate_1` remote 到達済み（09:58 building）。退行時の backup は `scratch/vendor_fps_before_full_rebase_*`。
- **項目8 その3 gate 早期打ち切り・full rebase 前進判定**: `fps_full_rebase_gate_1` を remote `stop` で停止（10:22 JST、`state=stopped`）。run.log 内に旧壁 `0x1ff1a0`、`missing-target`、`Game thread returned`、`run exit` は **0 件**で、最終 perf は `vsync=25282` まで進行。対戦区間 perf は 9000..13600 相当で 48 件以上あり、早期打ち切り条件を満たす。full rebase の退行は観測なし。run log 取得先: `scratch/relay_artifacts/fps_full_rebase_gate_1/run.log`。
- **その4 待機時間改善の実装**: 正典 `S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1` に remote run terminal mirror を追加。remote state が `done` / `failed` / `stopped` へ達した時点で、成果物回収より前に local `<slug>_run.status` / `.log` / `.meta` / `.watch.json` を書き、exit / buildExit / runExit だけを完了シグナルとして通す。成果物/PDB の有無は通知に混ぜない。Kilo_Commons 検証: `python -m pytest tests/ -v` 129 passed、`pwsh -NoProfile -File tests\smoke_safe_rmdir.ps1` 0 failures、commit `507b16b` push 済み。HokutoConvert AGENTS.md §恒久運用に wakeup 保険限定・2系統位相ずらし・待機中の先行作業範囲を追記済み。
- **項目6 run10 検証完了（0x1e3050 前進）**: `main_capture_fullenv_10_run` `exit:0`・elapsed 55分50秒・`reason=stall vblank=135500`・止点 `0x2275d0` へ移動。tick 18600→26760、dma/gif 17222→25118（+7896）、missing-target は `0x2275d0` 系統 3 行、allocFailCount=0。state compare は run9 vs run10 で vblank100..31200 一致、31300 から ctx/cpu/gpr/ram/sched 分岐。frame.png は 13,324 bytes で黒。stall vblank は同じだが dma/tick/target 後方のため前進と判定。退行ではない。
- **項目6 0x2275d0 単点適用**: harvest `scratch/r004_candidates_fullenv_10.txt` → audit FAIL 期待（`NOT_REGISTERED 0x2275d0`）→ apply `APPLIED: 2 generated edits, 1 register lines`（table `[302450] = sub_002274F0_0x2274f0`）→ audit PASS。恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_2275d0.txt`。増分ビルド `main_apply2275d0_build_1` **exit:0・1分31秒・exe 56,749,056 bytes @10:41:14**、ack済み。検証 run 初回 `main_capture_fullenv_11_run` は存在しない `tools/r013/run_main_fullenv_capture.ps1` を起動コマンドに用いて **exit:1・1秒**（launcher-error）。正しい fullenv stall dump は exe 直接起動 + `PS2X_R013_STALL_DUMP=1` + `PS2X_R013_DUMP_DIR=scratch/r013_stall_dump_main_fullenv_11` と確認。再起動 `main_capture_fullenv_11_run2` は 10:51 pid 4720 で raylib 初期化済み。
- **その3 追加解析**: full gate perf window report を生成。`demo:9000-13700` は `host_avg=11.3`、`battle:13000-25300` は `host_avg=12.0`、`late:22000-25300` は `host_avg=13.0`。overall `host_avg=11.5`。壁取り除き後も低 FPS は残存し、`untracked/s` が `tracked/s` より多い。次 FPS 改善は perf 窓を絞った比較／GS batch 混在型の解析が必要。
- **その5 FPS ランナー通知原則例外**: FPS gate run は通知待ちにせず、remote status/log を run 中に確認し、その3の目安2点（前回壁通過証跡・perf サンプル十分）充足で remote stop する。main 系統は対象外。AGENTS.md §恒久運用へ追記済み、正典 `docs/ai/decisions/2026-12-03-fps-runner-notification-exception.md`。
- **FPS側進行（.114を待機させない）**: main 側 0x2275d0 単点適用後、`register_table_diff_main_to_fps.py` で `only_in_main=1` を確認し、`scratch/r004_candidates_register_diff_to_fps_2275d0.txt` を FPS 側へ適用（`APPLIED: 2 generated edits, 1 register lines`）。適用後差分 `only_in_main=0 / only_in_fps=0`。remote gate `fps_full_rebase_gate_2` を `fps-dev-noltcg-ninja` + `-SyncVendorFps` で投入済み。build milestone `fps_full_rebase_gate_2_build` は **exit:0・1分3秒**、remote `.status` `state=running`, `buildExit=0`, pid `11984`, 11:21 時点で `run.log 903,544 bytes`。通知待ちではなく 11:35 に remote log を確認して早期打ち切り条件を見る。
- **その6 FPS perf 窓比較設計**: gate_1〜3 と full rebase の `demo:9000-13700` 窓を比較。既存ログ取得済みで、主窓は gate_1 `host_avg=11.3` / gate_2 `11.3` / gate_3 `11.3` / full_gate1 `11.3`、`high=0`。dispatch 進行だけでは FPS 窓に効果なし。設計は `docs/ai/decisions/2026-12-03-fps-perf-window-comparison-design.md` に記録。次 gate 計画は `fps_full_rebase_gate_2` を最新 control として perf 窓を取得し、改善候補がなければ GS upload / presentation 診断分離へ移る。
- **その8 FPS main 統合前提**: DriveReview v3 の `scratch/vendor_fps` 分離は最終形 main dispatch tree 統合のための一時評価と位置づけ、`fps_v3_pure_speed_control_1` と state / audit nonimpedance gate は FPS 側採用判定ではなく main 統合 admission として扱うことを決定。nonimpedance gate 不通過時は Step2 全体を不採用にせず、空 bounds 早期 return、depth read/write span 分離、primitive bounds ベース page span 化などの小変更単位で state hash と demo 区間 host_avg を A/B 比較する。原因が個別小変更でなく batch 化に伴う GS 完了タイミングのずれである可能性も含め、切り分け結果を報告に含める。正典: `docs/ai/decisions/2026-12-03-fps-main-integration-admission-gate.md`。
- **項目6 run11 検証完了（0x2275d0 前進）**: `main_capture_fullenv_11_run2` `exit:0`・elapsed 53分59秒・`reason=stall vblank=127900 elapsed_s=3235.04`・止点 **0x1e15a0** へ移動。tick 26760→27480、dma/gif 25118→25119（+1）、allocFailCount=0。missing-target は `IndirectCall JALR source=0x1d5754 target=0x1e15a0` と DirectJump self-jump の2行。state compare run10 vs run11 は vblank100..46800 一致、46900 から ctx/cpu/gpr/ram/sched 分岐。frame.png 13,324 bytes・SHA256 は run10 と同一（視覚前進なし）。stall vblank は減少したが 0x2275d0 壁消失・tick 増加・新壁移動・state 分岐から前進と判定。退行ではない → 0x2275d0 取り消し不要。
- **項目6 0x1e15a0 単点適用**: harvest `scratch/r004_candidates_fullenv_11.txt` → audit FAIL 期待（`NOT_REGISTERED 0x1e15a0`）→ apply `APPLIED: 2 generated edits, 1 register lines`（table `[230758] = sub_001E10D0_0x1e10d0`・part_007 `case/label_1e15a0`）→ audit PASS。恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_1e15a0.txt`。増分ビルド `main_apply1e15a0_build_1` **exit:0・5 ninja steps・exe 56,749,056 bytes @11:54:13**、ack済み。run11 基準: stop 0x1e15a0・vblank127900・dma/gif25119・tick27480・frame black・run10 vs run11 first diff 46900。
- **項目6 run12 launcher-error と修正**: 初回 `main_capture_fullenv_12_run` は `$env:PS2X_R013_DUMP_DIR=scratch/r013_stall_dump_main_fullenv_12` の RHS が PowerShell で文字列リテラルで囲まれていなかった可能性で `exit:1・1秒`、log に `launcher-error: 用語 'scratch/r013_stall_dump_main_fullenv_12' ... 認識されません`。status file は無く、`.log` 2行、process 0件。修正は `$env:PS2X_R013_DUMP_DIR="scratch/r013_stall_dump_main_fullenv_12"` と引用符付きで再起動。修正後 `main_capture_fullenv_12_run2` 11:56 起動（pid 4700・ダンプ先 `scratch/r013_stall_dump_main_fullenv_12`・ntfy Priority 3 送信済み）。保険 wakeup 13:15 相当。
- **FPS pure speed control 状態確認**: `fps_v3_pure_speed_control_1` は 11:58 時点で remote `state=building`・`detail=build`・pid `7420`。build は 11:34:45 開始、`fps-pdb-vendor-fps-minimal-off` の MSBuild / コード生成継続中。run start 前のため wall time / vblank13700 / state compare は未算出。次の remote 確認 wakeup 12:44 相当。`.114` は building で待機状態ではない。
- **その9 PS2X_HOST_TARGET_FPS 現状確認**: main 側 `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` は `SetTargetFPS(60);` 固定で `PS2X_HOST_TARGET_FPS` 読み取りなし。vendor_fps 側は `scratch/vendor_fps/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp:823` に `PS2X_HOST_TARGET_FPS` 読み取りが残り。remote profiles.json には `fps-pdb-vendor-fps-host-fps-1000-off-ui` と `fps-pdb-vendor-fps-host-fps-1000-off-ui-clean` が残り、runCommand に `set PS2X_HOST_TARGET_FPS=1000` を含む。除去了済みなのは main 側のみで、vendor_fps / profile は未除去。したがってクラッシュ調査用テスト設定として main 側 local run で使うには main 側 env 読み取り復旧が必要。決定論 check は main run2 完了後に、現行 main 側 scratch vendor へ env 読み取り復旧 → ninja 増分ビルド → unset run / =1000 run を同一 env で実施し、`r011_state_hash_compare.py` と wall time を比較する。
- **FPS pure speed control run 開始**: `fps_v3_pure_speed_control_1_build` は local milestone `exit:0`、remote build completed 12:08:04、run starting 12:08:04、pid `13136`。remote profile `fps-pdb-vendor-fps-minimal-off` の runCommand は `PS2X_PERF_LOG` / `PS2X_GS_STATS` / `PS2X_HOST_TARGET_FPS` を設定しない。12:09:13 時点で remote `run.log 779,152 bytes`、最新 `[r011:state-hash] vblank=3200`。旧壁 `0x2275d0` / missing-target / Game thread returned はまだ 0 件。次の確認 wakeup 12:44 相当で vblank 13700 到達または wall terminal を見る。
- **Frame watcher 実装完了・初回検知**: Kilo_Commons `background_build_remote.ps1` に `-WatchExisting` / `-PlannedFrame` / frame status 生成を実装し、commit `493e0a1` / task closure commit `4ba9f51` / push 済み。`fps_v3_pure_speed_control_1_frame_13700.status` を 12:28:49 に local 生成し、通知は 12:34 前後に届いた。watcher 初回 poll では `observed_vblank=31500` だったため、13700 到達直後の検知ではなく、既に通過済みの log を読んだ検知になった。
- **FPS pure speed control 結果**: remote run は `12:08:04` start。remote log には `vblank=13700` が存在（line 6315）。remote `stop` は dispatch.log に `12:36:15` 記録、status は `12:36:16 state=stopped`。local terminal mirror は `fps_v3_pure_speed_control_1_run.status exit:1` だが remote `.status` には exit/buildExit/runExit が無く、停止理由は local submitter/watcher 由来ではない。remote run.log tail は `vblank=43900`、`Game thread returned` / `run exit` / `0x2275d0` / missing-target は観測なし。planned frame 到達 wall は log line 位置からの推定で、`vblank3200` line6091 @12:09:13 と `vblank31500` line6705 @12:28:48 の線形補間で `vblank13700` 到達を約 12:16:23、run start からの wall を約 `8分19秒` と推定する。
- **FPS pure speed state compare**: 比較用 local log を一意名へコピーして `python tools/analysis/r011_state_hash_compare.py scratch/fps_v3_pure_speed_control_1.log scratch/fps_full_rebase_gate_2.log scratch/main_capture_fullenv_10_run.log scratch/main_capture_fullenv_11_run2.log` を実行。結果は `NON_DETERMINISTIC`。common vblank `100..23300` で `parts_ram` / `ram` だけが pure speed `0xc1ff094b7a35bf71`、gate2/main run10/main run11 `0x66e5357820a13936` に分岐。それ以外の ctx/cpu/gpr/cop/sched/ready/pending/alarm/deadline/eeCycle/heapEnd は一致。したがって `fps-pdb-vendor-fps-minimal-off` の pure speed control は main integration admission gate を通さない。gate2 は main run10/11 と deterministic を維持している。
- **FPS pure speed 次の分離 remote**: 分岐原因候補は pure profile の `PS2X_ENABLE_AGRESSIVE_LOGS=OFF` / `PS2X_ENABLE_RUNTIME_LOGS=OFF` / `PS2X_ENABLE_IOP_RPC_TRACE=OFF` / LTO ON などの build config 差、または `PS2X_PERF_LOG` / `PS2X_GS_STATS` 未設定 env 差。次 remote は `fps_v3_minimal_test_1` profile `fps-pdb-vendor-fps-minimal-test`。この profile は build tree `scratch/build/PS2Recomp_fps_pdb` で logs-on / `PS2X_PERF_LOG=1` / `PS2X_GS_STATS` 未設定であり、pure の off-log build 系統とは違う。GS_STATS 欠落側を先に分離する control として扱い、分岐が vblank3800 に出るなら env/host pacing、一致するなら off-log build config 候補として切り分ける。予定フレームは `13700`、local watcher を起動して検知する。
- **その11 長時間ジョブ投入のターン保持是正**: `fps_v3_minimal_test_1` 投入で中継ラッパーの終端待ちがターンを保持した。今後は remote 投入を `background_process start` の launch だけとし、`monitor` / `ready.pattern` / foreground wait でジョブ終端を待たない。完了は local `.status` / milestone / `bg-build-notify` / ntfy で拾う。正典: `docs/ai/decisions/2026-12-03-long-job-turn-release.md`、AGENTS.md R004 恒久運用へ追記済み。
- **その12 detached起動**: remote watcher を `-Detached` で分離し、local launcher を短時間で返すことを確認。`fps_v3_minimal_test_1` は detached watcher stdout 終端に remote file lock error が出た。run.log 自体は `1,170,891 bytes @2026-12-03 13:56:24` で回収済み。正典: `docs/ai/decisions/2026-12-03-background-process-start-detached-launch.md`、`docs/ai/known-issues/KI-20261203-23-background-process-start-detached-launch.md`、`docs/ai/known-issues/KI-20261203-24-remote-run-log-file-lock.md`。
- **fps_v3_minimal_test_1 state compare**: remote run.log を `scratch/fps_v3_minimal_test_1.log` へ一意名コピーして `python tools/analysis/r011_state_hash_compare.py scratch/fps_v3_minimal_test_1.log scratch/fps_v3_pure_speed_control_1.log scratch/fps_full_rebase_gate_2.log scratch/main_capture_fullenv_10_run.log scratch/main_capture_fullenv_11_run2.log` を実行。結果は `NON_DETERMINISTIC`、common vblank `100..23300`、初分岐 `vblank3800` の `ram` / `parts_ram`。minimal_test `0xc1ff094b7a35bf71` と pure speed `0xc1ff094b7a35bf71` が一致し、gate2 / main run10 / main run11 `0x66e5357820a13936` と分岐。logs-on logs-off 差ではなく、minimal/pure 側の `PS2X_GS_STATS` 未設定または LTO ON build tree 側の可能性が上がった。
- **FPS次の分離 remote**: `fps_v3_lto_gsstats_control_1` を `.114` remote relay で `-Detached` 投入。profile は `fps-pdb-vendor-fps`（logs-on / LTO ON / `PS2X_GS_STATS=1`）。これは minimal_test と同じ vendor_fps logs-on build tree で `PS2X_GS_STATS` だけ立てた control。ここが main/gate2 と一致するなら `GS_STATS` 欠落側、分岐するなら LTO ON build tree 側。保険 wakeup `wku_23a64bae4001CS6EkGY1EcLfDw` 15:20 相当。
- **fps_v3_lto_gsstats_control_1 terminal 完了**: FPS 例外方針で agent が remote `stop` を実行し、remote status は `state=stopped @15:02:50`。remote `run.log` 1,481,811 bytes を local `scratch/fps_v3_lto_gsstats_control_1_full.log` へ回収済み。full state compare は control/pure/minimal だけで `DETERMINISTIC`、gate/main 混在では first diff `vblank3800` の `ram` / `parts_ram` で control 側 `0xc1ff094b7a35bf71`。perf 窓 `demo:9000-13700 host_avg=13.9` で gate2 `11.3` より速いが deterministic ではない。local terminal mirror `scratch/fps_v3_lto_gsstats_control_1_run.log` は `remote_run_terminal state=stopped exit=1`。
- **fps_v3_lto_gsstats_control_1 build 実測**: build milestone は `14:33:26` 検知で `exit:0`・elapsed **1秒**。log 末尾は `remote_build_completed_and_run_started slug=fps_v3_lto_gsstats_control_1 profile=fps-pdb-vendor-fps state=running milestone=fps_v3_lto_gsstats_control_1_build`。run status file はまだ無く、run 継続中。
- **fps_v3_lto_gsstats_control_1 途中 state compare**: detached watcher log を `scratch/fps_v3_lto_gsstats_control_1.log` へ一意名コピー。remote run はまだ running だが watcher log に `vblank400..9100` の state-hash がある。`python tools/analysis/r011_state_hash_compare.py scratch/fps_v3_lto_gsstats_control_1.log scratch/fps_v3_minimal_test_1.log scratch/fps_v3_pure_speed_control_1.log scratch/fps_full_rebase_gate_2.log scratch/main_capture_fullenv_10_run.log scratch/main_capture_fullenv_11_run2.log` 実行。結果は `NON_DETERMINISTIC`、初分岐 `vblank3800` の `ram` / `parts_ram` で、control `0xc1ff094b7a35bf71` は minimal/pure と一致し gate2/main `0x66e5357820a13936` と分岐。`scratch/fps_v3_lto_gsstats_control_1.log scratch/fps_v3_minimal_test_1.log scratch/fps_v3_pure_speed_control_1.log` だけの比較では `DETERMINISTIC`。したがって logs-on/off や `PS2X_GS_STATS` 有無ではなく、LTO ON / PDB build tree 側の候補が強い。
- **その15 minimal_test 自力回収**: remote build.log 実測は `build exit:0 @13:26:28`、run phase `timeoutMinutes=30` 終端直前の `13:56:28 runner error: run.log access denied`。remote status は `state=failed`, `detail=runner-error`。run.log は `vblank45500` / `[perf] vsync=45516` まであり、guest crash / missing-target / Game thread returned は tail 観測なし。判定は test content 失敗ではなくジョブ終端処理構成の失敗。planned-frame watcher は remote stop を行わないため、FPS gate では criteria 到達時に agent が remote `stop` を先に行う。
- **fps_v3_minimal_test_2 terminal 完了**: build `exit:0 @15:23:54`、remote run 15:38 時点で `max_state_vblank=25100` / `demo_perf_samples=52`。criteria 充足として agent remote `stop` 実行し、remote status `state=stopped @15:38:51`。full log `1,014,248 bytes` を `scratch/fps_v3_minimal_test_2_full.log` へ回収。local terminal mirror `scratch/fps_v3_minimal_test_2_run.log` は `remote_run_terminal state=stopped exit=1`。full state compare は minimal2/minimal/pure/control だけで `DETERMINISTIC`、gate/main 混在では first diff `vblank3800` の `ram` / `parts_ram` で minimal2 側 `0xc1ff094b7a35bf71`。perf 窓 `demo:9000-13700 host_avg=13.6`。minimal_test_1 の失敗はジョブ終端処理構成で、Step2/env 内容の破損ではないと確定。
- **FPS次の分離 remote**: `fps_v3_minimal_ltoff_1` を remote 投入。profile は `fps-dev-noltcg-ninja-minimal-test`（LTO OFF / ninja / logs-on / `PS2X_PERF_LOG=1` / `PS2X_GS_STATS` 未設定）。既存 remote profile で LTO OFF 側の minimal env が無かったため、remote profiles.json に追加した。backup は `C:\Build\relay\profiles.json.bak-20261203-fps-ltoff-minimal`。この run が main/gate2 と一致なら LTO ON/PDB build tree が RAM 分岐原因、分岐なら LTO OFF でも env/source 候補が残る。
- **fps_v3_minimal_ltoff_1 terminal 完了**: build milestone `exit:0`、remote status `state=stopped @16:00:49`。criteria 充足は progress log の `max_state_vblank=26400` / `demo_perf_samples=52`、full log `1,025,459 bytes` を `scratch/fps_v3_minimal_ltoff_1_full.log` へ回収。state compare では LTO OFF は `fps_full_rebase_gate_2` / `main_capture_fullenv_13_run` と同じ `0x66e5357820a13936` 側へ残り、minimal_test_2 / minimal_test_1 / pure / control 側の `0xc1ff094b7a35bf71` とは初分岐 `vblank3800` の `ram` / `parts_ram` で分岐。perf 窓 `demo:9000-13700 host_avg=11.3`、gate2 と同水準。したがって logs-on / `PS2X_GS_STATS` 未設定ではなく、LTO ON / PDB build tree 側の RAM 分岐と FPS 高速化が強い候補。local terminal mirror `scratch/fps_v3_minimal_ltoff_1_run.log` は `remote_run_terminal state=stopped buildExit=1 runExit=1 exit=1 @16:01:18`。
- **main_capture_fullenv_14_run terminal 完了（0x1e1bc0 前進）**: log `1,691,678 bytes @16:27:58`・elapsed 1時間26分1秒。local terminal status file は watcher 側で不在だが log 末尾に `reason=stall vblank=152100 elapsed_s=5154.94`・meta pc `0x25aca0`・dma/gif `34516`→`35237`。run13 vs run14 state compare は first diff `vblank64100`。0x1e1bc0 適用で止点が 0x25aca0 へ移動し dma/gif 増・新壁移動・state 分岐から前進と判定。next candidate 0x25aca0 を単点適用済み（post-audit PASS）、増分ビルド `main_apply25aca0_build_1` 起動。
- **main_capture_fullenv_15_run terminal 完了（0x25aca0 前進）**: local status `exit:0`、log `1,804,930 bytes @18:35:19`、elapsed `1時間53分12秒`。dump 10点 `scratch/r013_stall_dump_main_fullenv_15`（`meta.txt` 265 bytes、`frame.png` 648,580 bytes、`rdram.bin` 33,554,432 bytes @18:35）。meta: `reason=stall`・vblank=169100・`pc=0x237f90 ra=0x28112c`・tick=50640・dma/gif=44795・allocFailCount=0。run14 vs run15 state compare は common vblanks 1529、first diff `vblank64900` の ctx/cop1/cpu/delay/gpr128/ram/sched。0x25aca0 適用後の新壁が `0x237f90` へ移動し、tick 36600→50640・dma/gif 35237→44795（+9558）。stall vblank だけなら基準にしないが、壁移動・tick/dma/gif 増加・dump 10点から前進と判定。退行ではないため 0x25aca0 取り消し不要。
- **0x237f90 単点適用**: log の missing-target は `IndirectCall op=JALR source=0x281124 target=0x237f90`、scheduler、DirectJump self-jump の3行。harvest `scratch/r004_candidates_main_capture_fullenv_15.txt`（candidate_count=1・REGISTER_BLOCK_ENTRY・range `0x236B10-0x238060`・confirmed_by_runtime_target=True・hits=3）。恒久 candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_237f90.txt`。pre-audit FAIL `NOT_REGISTERED 0x237f90` → apply `APPLIED: 2 generated edits, 1 register lines, 0 prototypes`（part_010 case/label、register `[319458] = sub_00236B10_0x236b10`）→ post-audit PASS。増分ビルド `main_apply237f90_build_1` exit0・exe `56,748,032 bytes @18:41:25`。検証 run `main_capture_fullenv_16_run` 起動済み（ダンプ先 `scratch/r013_stall_dump_main_fullenv_16`）。保険 wakeup `wku_23b48e89d0015jnfZzbJzziig7`（2026-12-03 21:12 JST 相当）。
- **main_capture_fullenv_16_run partial compare（2026-12-03）**: run16 log は現在 8389 行・terminal 未観測。最新観測は `[r011:state-hash] vblank=60400`・`tick=32520`・`pc=0x1027a8`・`ra=0x297d98`・`dma/gif=32637`。`python tools/analysis/r011_state_hash_compare.py scratch/main_capture_fullenv_15_run.log scratch/main_capture_fullenv_16_run.log` 実測は common vblanks 606・`vblank=100..60600`・`DETERMINISTIC`・`fields_first_diff={}`。run15 terminal vblank169100 には未到達のため、0x237f90 壁解消の最終判定は terminal 後に行う。
- **main_capture_fullenv_16_run terminal 完了（0x237f90 適用後の新壁 `0x237f80`）**: `exit:0`・elapsed `1時間40分25秒`・log terminal 末尾に `reason=stall vblank=184600 elapsed_s=6021.59`、`Game thread returned. PC=0x237f80 RA=0x280dd4`、heap `allocFailCount=0`。dump 10点 `scratch/r013_stall_dump_main_fullenv_16`（frame `656100` bytes, rdram `33554432` bytes @20:22:46）。run15 vs run16 full state compare は first diff `vblank82300` の ctx/cop1/cpu/delay/gpr128/ram/sched/parts_* で `NON_DETERMINISTIC`。run15 では `vblank82200` 付近で `0x237f90` missing target / self-jump spin に入り terminal vblank169100・`pc=0x237f90`・dma/gif44795。run16 は `0x237f90` 登録で同じ分岐先を実行し、`vblank82300` で状態分岐、terminal vblank184600・`pc=0x237f80`・dma/gif44796 へ移動。first diff 82300 は新 jump-in 適用による意図的な実行経路変化として扱う。次壁 `0x237f80` に対し candidate harvest 1 件、pre-audit FAIL `NOT_REGISTERED 0x237f80`、apply `2 generated edits / 1 register line`、post-audit PASS。増分ビルド `main_apply237f80_build_1` 起動。
- **その23 今後の計画（ユーザー承認済み）**: 正典は `docs/ai/decisions/2026-12-03-its23-approved-execution-plan.md`。主線 jump-in 単点サイクルは run16 判定から次候補へ自律継続する。分岐調査の決着（float owner 特定・FP/timer 原因・ゲーム進行影響判定）を直近マイルストーンとし、決着後に DriveReview v3 最終報告を作成して FPS 側 v3 を閉じる。GPU GS はその22固定 control で GS フレーム時間占有率を実測し、Fixer patch 精読と readback detector 設計を並行する。入力項目7は Fixer SIO2 / DualShock 2 スタック採用の可否と従来の単一原因実験案を比較したユーザー判断用提案として準備し、実験や採用は承認後。主タスクの報告書は主タスク完了時に作成する。主線は止めず、2 → 3 を軸に、4 は待ち時間の相乗りで進める。
- **main_capture_fullenv_17_run terminal 完了（0x237f80 壁が 0x1fad40 へ前進）**: `exit:0`・elapsed `1時間35分4秒`・log `1,877,241 bytes @22:03:04`。dump 10点 `scratch/r013_stall_dump_main_fullenv_17`（`meta.txt` 264 bytes、`frame.png` 564,599 bytes、`rdram.bin` 33,554,432 bytes @22:03:03）。meta: `reason=stall`・vblank=`184543`・pc=`0x1fad40`・ra=`0x280dd4`・dma/gif=`45202`・tick=`45960`・`allocFailCount=0`。run16 終端は vblank184600・pc=`0x237f80`・dma/gif44796 だったが、0x237f80 適用で同じ `source=0x280dcc` の missing target が `0x1fad40` へ移動し、dma/gif は `+406`、tick も増加。stall vblank は 184600→184543 で微減だが、壁移動・dma/tick 増加・dump 10点から前進と判定。
- **run17 state compare 判定**: `python tools/analysis/r011_state_hash_compare.py scratch/main_capture_fullenv_16_run.log scratch/main_capture_fullenv_17_run.log` 実測は `common_vblanks=1852`、初分岐 `vblank82300` の ctx/parts_cop1/parts_cpu/parts_delay/parts_gpr128/parts_ram/parts_sched/ram/sched。これは run16 で既に分岐していた 0x237f90 適用点と同じ vblank だが、run17 では additional 0x237f80 登録後 missing target が `0x1fad40` へ移動しており、実行経路変化として整合。次候補 `0x1fad40` を harvest: candidate_count=1・REGISTER_BLOCK_ENTRY・range `0x1F8B30-0x1FAFF0`・confirmed_by_runtime_target=True・hits=3。audit FAIL `NOT_REGISTERED 0x1fad40` → apply `2 generated edits / 1 register line / 0 prototypes` → post-audit PASS。増分ビルド `main_capture_fullenv_18_build` 起動済み。
- **その25 放置項目反映（2026-12-03）**: stale poller pwsh pid `8032` は command line が `background_build_remote.ps1 -Slug relay_run_fps_diag105` 本人であることを確認後終了し、消滅を確認。frame watcher の初回実適用は `fps_v3_minimal_test_1_frame_13700` で確認済み。planned frame 13700 検知 milestone observed_vblank=40800、status exit0 @13:52:21、remote run.log の vblank13700 通過を確認。remote runner run.log lock 修正はその27で実施済み（次 job から反映、selftest timeout/normal で検証済み）。
- **その25 hostfps A/B 差し込み**: `main_capture_fullenv_18_run` は its25 指示優先で停止（pid 11620 killed）。main scratch vendor の `ps2_runtime.cpp` に `PS2X_HOST_TARGET_FPS` env 読み取りを復旧し、`main_hostfps_ab_build_1` exit0・18秒・exe 56748032 bytes @22:12:22。unset early-stop run `main_hostfps_unset_1_run` は target-vblank 13700 で `reason=target-vblank`・`vblank=13809`・`elapsed_s=1013.75`・`pc=0x1cd128`・dma/gif7545・allocFail0。`main_hostfps_unset_1_run` vs `main_capture_fullenv_17_run` state compare は `vblank100..13800` 全字段一致（DETERMINISTIC）。unset 側は従来 run と重なる範囲で一致。次 run `main_hostfps_1000_1_run` 起動済み（target13700・env=1000）。
- **その25 hostfps A/B 完了判定**: `main_hostfps_1000_1_run` は `exit:0`・elapsed `17分1秒`・log 908,344 bytes @22:51:53。meta `reason=target-vblank`・`vblank=13700`・`elapsed_s=1020.16`・pc `0x297d98`・dma/gif7436・allocFail0。dump 10点 `scratch\r013_hostfps_ab_1000_1` @22:51:53。`main_hostfps_unset_1_run` vs `main_hostfps_1000_1_run` state compare は `vblank100..13700` 全字段一致（DETERMINISTIC）。wall time は unset `1013.75s` に対し 1000 が `1020.16s` で `+6.41s`（約 `+0.63%`）だった。したがって `PS2X_HOST_TARGET_FPS` は main scratch での決定論的クラッシュ調査テスト設定として使える。FPS改善目的の効果はこの区間では観測されず、unset 側がわずかに速い。main scratch の env 読み取りは unset 動作が無効なまま従来 run と一致するため、当面保持してテスト用に使う。
- **主線 jump-in run18 再開**: hostfps A/B 後、local runner 0件を確認。増分再ビルド `main_capture_fullenv_18_build2` は `exit:0`・`ninja: no work to do`・log 65 bytes @22:54:36、exe は `56748032` bytes @22:12:22 のまま。検証 run `main_capture_fullenv_18_run2` を 22:54 起動（pid 1616・ダンプ先 `scratch/r013_stall_dump_main_fullenv_18_run2`・ntfy Priority 3 送信済み）。保険 wakeup は 150分後の `wku_23c308203001XBVPKJlBI18yfs`。
- **main_capture_fullenv_18_run2 terminal 完了（0x1fad40 適用後の新壁は jump-in 候補ではない）**: `exit:0`・elapsed `1時間8分59秒`・log `1,227,377` bytes @00:04:12・dump 8点（`tick_ring.txt`, `scheduler.txt`, `meta.txt`, `iop_state.txt`, `gs_registers.txt`, `gp_watch.txt`, `frame.png`, `ee_context.txt`）。meta: `reason=stall`・vblank64006・pc0x28a1cc・ra0x28a1cc・tick35400・dma/gif34515・allocFail0。run17 vs run18 state compare は `vblank100..64000` DETERMINISTIC。harvest は no missing-target。候補ファイルは生成されず。scheduler は thread2 `wait=2(id=4)`、thread4 `wait=2(id=10)`、sema4/10 count0 waiters1。最終 line 8462 の `[r010:mgr-destroy] source=0x28a1d4 mgrBefore=0x1ccf940` に対し、従来の同一経路で出ていた `[r010:mgr-create] source=0x28a244` は未観測。次は jump-in table apply ではなく semaphore wait 診断。詳細は `docs/ai/decisions/2026-12-04-main-run18-stoppoint-classification.md`。
- **sema4/10 診断 scratch 実験（2026-12-04）**: main scratch `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/ps2_runtime.cpp` に診断のみ追加。`gp_watch.txt` へ `cb_vars` として `0x35D704`, `gp-7DA0`, `gp-7D94`, `gp-7D98`, `gp-7AA8`, `gp-78D4`, `gp-78D8`, `gp-78E0`, `gp-78EC` を追加。`dispatchGuestBranch` の `targetPc=0x102760` CreateSema 呼び出し/戻り値を `r014:sema-create-call` / `r014:sema-create-return` でログし、vblank60000以上で sema4/10 の Wait/Signal を `r014:sema-wait` / `r014:sema-signal` としてログする。増分ビルド `r014_sema_diag_build` 起動（pid 18316・log `scratch/r014_sema_diag_build.log`）。次 run は `PS2X_R013_TARGET_VBLANK=65000` で `r014_sema_diag_run` を予定。
- **sema4/10 診断 build 完了・run 起動（2026-12-04）**: `r014_sema_diag_build` は `exit:0`・elapsed `9分4秒`・log 912 bytes。status file は観測できなかったが `r014_sema_diag_build.notify-done` があり、log 末尾は `[3/4] Linking CXX executable ps2xRuntime\ps2EntryRunner.exe`。成果物 `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` 56,750,080 bytes @ 00:33:14、`ps2_runtime.lib` 31,689,370 bytes @ 00:31:35。warning は C4819 のみ。
- **sema4/10 診断 run 起動**: `docs/ai/tmp/r014_run_capture_fullenv_target65000.ps1` を作成し、正典 env に `PS2X_R013_TARGET_VBLANK=65000` を足した fullenv target dump run として `r014_sema_diag_run` を起動（pid 8304・log `scratch/r014_sema_diag_run.log`・ダンプ先 `scratch/r014_stall_dump_sema_diag`）。local main runner はこの 1 本のみ。
- **GPU cumulative terminal 相乗り解析**: `fps_gpu_readback_cumulative_gate_3` terminal を remote log 35,754,292 bytes として回収・解析済み。詳細は `docs/ai/tasks/2026-12-03-gpu-gs-feasibility-investigation.md`。主線 jump-in には新 candidate を追加しない。
- **r014_sema_diag_run terminal 解析（target65000）**: `exit:0`・elapsed `25分41秒`・log 950,955 bytes @01:11:15・dump 10点（`meta.txt`, `scheduler.txt`, `gp_watch.txt`, `ee_context.txt`, `gs_registers.txt`, `iop_state.txt`, `tick_ring.txt`, `frame.png`, `rdram.bin`, `iop_ram.bin`）。meta `reason=stall`・vblank17837・`pc=0x2840a8`・`ra=0x2840a8`・dma/gif9906・allocFail0。`main_capture_fullenv_18_run2` と state compare は common vblank `100..17800` で `DETERMINISTIC`、first diff なし。harvest は no missing-target、candidate 0。jump-in 対象外。
- **sema owner 中間確定**: scheduler dump で thread2 `entry=0x2984a0` が sema4 wait、thread3 `entry=0x29daf0` が sema9 wait、thread4 `entry=0x29d7b0` が sema10 wait。`gp_watch.txt` の `cb_vars` は `signal_sema=gp-7DA0=9`、`pump_sema=gp-7D94=10`、`pump_thread=gp-7D98=4`。create log は sema4 `source=0x298ce4`、sema9 `source=0x29b8e0`、sema10 `source=0x29b914` を返す。ただし sema-wait/signal ログは vblank60000以上ゲートのため 17837 stall では 0 件。
- **r015 次診断準備**: `scratch/vendor/.../ps2_runtime.cpp` の sema event log を `vblank >= 15000`、sema id `4/9/10` に拡大。増分ビルド `r015_sema_diag2_build` 起動（pid17960）。次 run は fullenv target なしで、target65000 run が出した 17837 早期 stall が診断ログ/target mode のどちらに起因するかを分離する。
- **r015 fullenv target-less 診断 terminal**: `r015_sema_diag2_run` exit0 elapsed `42分48秒`。log `scratch/r015_sema_diag2_run.log` `1,119,954` bytes @ `2026-12-04 02:00:47`。terminal dump `scratch/r015_stall_dump_sema_diag_fullenv`（10 files、`meta.txt` `264` bytes、`tick_ring.txt` `7,423` bytes @ `02:00:38`）。meta: `reason=stall vblank=29623 host_tick=50159 loop_tick=50160 elapsed_s=2555.21 pc=0x28a1b4 ra=0x28a1b4 sp=0x1fefea0 gp=0x304070 dma=15721 gif=15721 gs_write=0 vif_write=0 target_vblank=0`。
  - state compare: `main_capture_fullenv_18_run2.log` と common vblank `100..29600` で `DETERMINISTIC`、first diff なし。`r014_sema_diag_run.log` と common `100..17800` でも `DETERMINISTIC`。
  - log events: `[r014:sema-wait]` 500 行、すべて `id=4 source=0x2984ac ra=0x2984b4 sp=0x35fc70`、vblank `15000..15998`。`[r014:sema-signal]` 0 行。`[guest-branch:missing-target]` / `[EeScheduler:missing-target]` 0 行。jump-in 候補 0。
  - dump scheduler: thread2 `entry=0x2984a0 wait sema4`、thread4 `entry=0x29d7b0 wait sema10`、thread3 `entry=0x29daf0 status=1 wait=0`。sema4 `count=0 waiters=1`、sema10 `count=0 waiters=1`、sema9 `count=0 waiters=0`。この wait 状態は run18 terminal dump `r013_stall_dump_main_fullenv_18_run2` と同じ thread/semaphore 形状（run18 terminal: `vblank=64006 pc=0x28a1cc dma=34515`）。
  - tick_ring: loop47760 から `vblank=29623 pc=0x28a1b4 dma=15721 gif=15721` が 20 サンプル連続し r013 stall capture。run18 側は同 state hash の後続 progress があり、r015 は `0x28a1b4` 付近で progress counters と vblank が止まった。
  - 評価: r015 の `vblank=29623` は run18 `vblank=64006` より早いが、`100..29600` の state hash が run18 と一致するため、r014 `17837` 早期 stall を真の main wall と扱うべきではない。lowered sema event log が no-progress 検知を早めた可能性が高い。次は jump-in 発見 run の candidate log 採取用とし、wall 前進比較には使わない。
- **r016 jump-in 発見 run 投入**: `r016_jumpin_discover_build` exit0、build log 末尾 `Linking CXX executable ps2EntryRunner.exe`、exe `56,753,152` bytes @ `02:16:55`。`r016_jumpin_discover_run` を `docs/ai/tmp/main_run_jumpin_discover_fullenv.ps1` で起動（pid10236、log `scratch/r016_jumpin_discover_run.log`、dump `scratch/r016_jumpin_discover_dump`、env `PS2X_JUMPIN_DISCOVER=1`、max_vblank100000、max_skips10000）。ntfy Priority3 送信済み。
  - 途中 @ `06:22:53`: status running、log `1,308,020` bytes、latest state vblank78800、直近 tick の dma/gif=42612。`guest-branch:missing-target` / `jumpin-discover:boundary` / `reason=stall` は現時点で未観測。run18 wall vblank64006 を超えて継続中。
- **0x1facc0 検証 terminal**: `apply_1facc0_fullenv_run` `exit:0` elapsed `1時間36分47秒`、log `1,958,490` bytes @ `06:44:17`、dump `scratch/r017_stall_dump_main_fullenv_1facc0` 10 files。meta `reason=stall vblank=199700 host_tick=47159 loop_tick=47160 elapsed_s=5804.81 pc=0x2165f0 ra=0x13dd60 sp=0x1fefdb0 gp=0x304070 dma=53309 gif=53309`。heap summary `allocFailCount=0`。scheduler: thread1 status5 `pc=0x2165f0`、threads2/3/4 wait sema4/9/10。frame.png `13,324` bytes、SHA `41C0F0EFCFAE920B6A0391F7435242E17326F1C69008916C6D06E9B759313852`（run10-13 黒同一）。
  - state compare: run18 common `100..64000` DETERMINISTIC、r016 common `100..82600` DETERMINISTIC。0x1facc0 適用地点後の new wall へ分岐。
  - new missing-target: `0x2165f0` 3行（`IndirectCall source=0x13dd58`、EE scheduler、DirectJump self-jump）。candidate `tools/analysis/r004/candidates/r004_candidates_jumpin_2165f0.txt`（range `0x215FA0-0x216830`、`REGISTER_BLOCK_ENTRY`、confirmed_by_runtime_target=True、hits=3）。`0x1facc0` unresolved は 0 件。
  - 判定: `0x1facc0` 単点適用は **前進**。run18 wall `0x28a1cc` vblank64006 → new wall `0x2165f0` vblank199700、dma/gif 34515→53309、未登録 target は `0x1facc0` から `0x2165f0` へ移動。frame は同じ黒だが壁移動・dma/gif増加・state 分岐から前進。退行ではないので 0x1facc0 取り消し不要。
- **next candidate 0x2165f0 単点サイクル開始**: `0x2165f0` は ELF code segment 内・4byte 境界・part_009 `sub_00215FA0_0x215fa0`（range `0x215FA0-0x216830`）内。source `0x13dd58` は `jalr $v1`。target 先頭は `lw $v1,4($a0)` で return stub ではない。dry-run applied1/skipped16、part_009 +2、register1、prototypes0。pre-audit expected FAIL `NOT_REGISTERED 0x2165f0`。apply: `2 generated edits, 1 register lines, 0 prototypes`。post-audit PASS、`scope_problems=0`。増分ビルド `apply_2165f0_build` `exit:0`、exe `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe` `56,753,664` bytes @ `06:56:22`。検証 run `apply_2165f0_fullenv_run` 起動（pid `2076`、dump `scratch/r018_stall_dump_main_fullenv_2165f0`）。ntfy Priority3 送信済み、wakeup 1本（110分）設定済み。
  - 途中 @ `03:41:46`: status running、log `1,373,723` bytes、latest state vblank79300、dma42945。`[jumpin-discover]` / `[jumpin-discover:boundary]` は現時点で 0 件。run18 terminal vblank64006 を超えて継続している。
- **r016 terminal 解析**: `exit:0` elapsed `1時間20分11秒`、log `1,397,901` bytes @ `03:46:26`。r013 dump なし。heap summary `heapEnd=0x1fcb180`、`callbackTop=0x1fd8000`、`minGap=0x10e80`、`worstGap=0xce80`、`allocCount=3`、`allocFailCount=0`、`guardHits=0`。terminal 直前 state hashは `vblank=82600`。missing target/boundary は 1 件:
  - `[guest-branch:missing-target] kind=IndirectCall op=JALR source=0x280f30 target=0x1facc0 pc=0x1facc0 ra=0x280f38 sp=0x1fefe90 gp=0x304070 ... target[0x0]=0x3e00008 target[0x4]=0x102d ... policy=1`
  - `[jumpin-discover:boundary] kind=IndirectCall target=0x1facc0 source=0x280f30 reason=not-jr-ra-nop-stub vblank=82664`
  - `[jumpin-discover]` skip は 0 件。集約候補: 0 件、boundary 候補: 1 件（`scratch/jumpin_discovery_candidates_r016.txt`、harvest: `scratch/r004_candidates_r016_jumpin.txt`）。harvest verdict `REGISTER_BLOCK_ENTRY`・range `0x1F8B30-0x1FAFF0`・registered=False・case/label False・confirmed_by_runtime_target=True・hits=1。
  - state compare: `main_capture_fullenv_18_run2.log` と common vblank `100..64000` で `DETERMINISTIC`、`r015_sema_diag2_run.log` と common `100..29600` で `DETERMINISTIC`。r016 は run18 wall を超えて 82600 まで進み、非 return-stub の未登録 target `0x1facc0` で境界停止した。壁前進の断定ではなく、発見 run 由来の candidate/boundary 記録として扱う。
  - 静的評価: `0x1facc0` は ELF code segment `0x100000..0x39B100` 内の 4byte 境界で、生成 part_008 の `sub_001F8B30_0x1f8b30`（range `0x1f8b30-0x1faff0`）内。source `0x280f30` は `lw $v0,0xC($v0)` → `beqz` guard → `jalr $v0` で、ra=`0x280f38`、delay slot は `daddu $a1,$zero,$zero`。target 形状は `jr $ra` だが delay が `daddu $v0,$zero,$zero` で nop ではない。return-stub 一括承認 range `0x1faff0-0x200220` 外であり、形状外のため一括対象外。単点 `REGISTER_BLOCK_ENTRY` として妥当性評価は「可」: 登録後は dispatch → switch `case 0x1facc0` → `label_1facc0` → `daddu $v0` → return to `0x280f38` の形になる。dry-run 実測 `candidates_applied=1`・part_008 `+2 edits`・planned table `1`・prototypes `0`。pre-audit 実測 `FAIL NOT_REGISTERED 1`（未適用として期待値）。ただし本タスクでは適用しない。
- **0x1facc0 単点適用サイクル開始**: 静的評価後、ユーザー指示により単点適用実施。pre-audit `FAIL NOT_REGISTERED 1`（期待値）→ apply `APPLIED: 2 generated edits, 1 register lines, 0 prototypes`。実編集: `case 0x1facc0u: goto label_1facc0;`（part_008 L48506）、`label_1facc0:`（part_008 L59959）、`g_ps2RecompiledFunctionTable[256814] = sub_001F8B30_0x1f8b30; // 0x1facc0`（register line）。post-audit PASS（problems0）、`r004_verify_case_scope.py` `scope_problems=0`。検証前に scratch の r014 sema create/wait/signal event log を削除し、fullenv wall に診断 log が乗らないようにした。増分ビルド `apply_1facc0_build` terminal `exit:0 elapsed1分14秒`、log 末尾 `[5/6] Linking CXX executable ps2EntryRunner.exe`、exe `56,751,616` bytes @ `05:06:44`。full env 採取 run `apply_1facc0_fullenv_run` 起動済み（pid17196、log `scratch/apply_1facc0_fullenv_run.log`、dump `scratch/r017_stall_dump_main_fullenv_1facc0`、ntfy Priority3 送信済み）。
- **jump-in 発見診断 env 実装（scratch）**: 精査は `docs/ai/decisions/2026-12-04-jumpin-discovery-diagnostic-env.md` に記録。`PS2X_JUMPIN_DISCOVER`、`PS2X_JUMPIN_DISCOVER_MAX_VBLANK`、`PS2X_JUMPIN_DISCOVER_MAX_SKIPS` を追加し、`dispatchGuestBranch` の missing-function path で形状 `jr $ra` + nop delay slot + code address + 4byte target + valid ra の場合に限り `ctx->pc=ra` へ素通りして `[jumpin-discover]` を log する。条件外 miss では `[jumpin-discover:boundary]` 後に `requestStop()`。`EE scheduler` entry 失敗と `vendor_fps` は対象外。静的検証として `ps2_runtime` static library だけを対象にコンパイル/link 成功（warning C4819 のみ）。準備スクリプト: `docs/ai/tmp/parse_jumpin_discovery_log.py`、`docs/ai/tmp/main_run_jumpin_discover_fullenv.ps1`。フル exe link と発見 run は main run 終端後。
- **その26 ユーザー判断確定**: 正典は `docs/ai/decisions/2026-12-04-its26-approved-next-work-order.md`。現行 `apply_2165f0_fullenv_run` の terminal 判定後、次 jump-in 単点前に `PS2X_HOST_TARGET_FPS` unset/1000 決定論 A/B を現在の main scratch で再確認する。目視確認・FPS 計測には使わない。return stub 一括路線は r016 厳密形状 0 件で基準未達終了、その25項目4準備は閉じる。FPS 線候補 B `image path display-only tee` は承認済みで remote gate 設計確定と実装へ進む。入力 Stage0 は main jump-in 検証 run 終端後に既存記録順で進める。
- **main_sema_diag_run terminal 解析（2026-12-04）**: `exit:0` elapsed `40分55秒`、log `scratch/main_sema_diag_run.log` `11,062` lines、dump `scratch/r021_main_sema_wait_diag_1` 10 files。meta `reason=stall vblank=29623 host_tick=29399 loop_tick=29400 elapsed_s=2446.06 pc=0x28a1b4 ra=0x28a1b4 dma/gif=15721 target_vblank=0`。
  - `[main-sema-diag]` は main thread `pc=0x102788 ra=0x123540` での `id=4` signal と、thread2 `entry=0x2984a0 pc=0x1027a8 ra=0x2984b4` での `id=4` wait-before を観測。signal-after は `waiters=1 -> 0`、`count=0`。thread2 は signal 後も次 cycle で `wait-before count=0 waiters=0` になる。これは `WaitSema` の waiter handoff と矛盾しない。
  - `[r010:priority-diag]` では `readyCount=0` / `highReady=0`。terminal scheduler dump では `ready_queues=q4(1)=[3]`、thread3 `entry=0x29daf0 prio=4 status=1`、thread2 sema4 wait、thread4 sema10 wait。terminal 時点で main thread を higher-priority ready queue が止めている証拠はない。
  - pump evidence: `[r010:pump-body]` は vblank14000 まで `produce=15 consume=15` まで追従したが、vblank14100 で `produce=0 consume=0` にリセット後、terminal まで pump-body 再出なし。terminal `gp_watch.txt` の `cb_vars` は `flag=1`、`produce=0`、`consume=0`、`index_a=0x16`、`index_b=0x156`。
  - manager evidence: vblank12400 前後と vblank29500 前後で `[r010:mgr-destroy] source=0x28a1d4` → `[r010:mgr-create] source=0x28a244`。2回目は create 後 `pc=0x28a1b4` で dma/gif 停止。record_slot は create 後 `0x1ccf940`。
  - 評価: semaphore signal 自体は main thread から届いている。現在の main wall は sema signal 欠落よりも、manager 再作成後に pump produce/consume が 0 のまま新しい pump 仕事が生成されない／消費されない系統が `0x28a1b4` 停滞に関与している可能性が高い。次の診断は pump produce/consume index、RPC completion、manager recreate の因果を追加観測する。
- **main_rpc_diag_run terminal 解析（2026-12-04）**: `main_rpc_diag_run` exit0 elapsed `1分42秒`、log `scratch/main_rpc_diag_run.log` 827,784 bytes @ `13:04`。dump `scratch/r022_main_rpc_diag_1` 10 files。meta: `reason=stall vblank=644 host_tick=5519 loop_tick=5520 elapsed_s=102.998 pc=0x2840a8 ra=0x2840a8 dma=gif=509`。
  - 起動初期 vblank100..600 の state hash は `main_sema_diag_run` と同じ `ram/ctx/sched`。したがって画面停止はアプリ起動処理そのものの長さではなく、vblank600 後の早期 wall 捕獲。
  - scheduler dump: thread1 status1 running、threads2/3/4 wait sema4/9/10、ready_queues none。gp_watch: `flag=1 produce=2 consume=2 index_a=0x19 index_b=0x99 disp 39249c=0xe`。`0x2840a8` 付近では `sub_1CB7A0` の record list walk が `idx=0,1,2,4` ばかりで `idx=5` が出ず、dma/gif 509 固定。
  - new diagnostic logs `[r010:main-123790]` / `[r010:thread2-rpc]` は 0 件。この run が `0x123790` 系統へ到達する前に早期 wall で止まった。
  - 注意: この早期停止は main_sema_diag の vblank29623 診断より早い。診断ログ／host timing による divergence 可能性を排除するため、低ログ run 再実行で再現確認が必要。
- **main_rpc_diag_run 遅延通知 ack・低ログ run 起動（2026-12-04）**: 13:04 検知・保留通知は `already-recorded` で ack 済み。低ログ run 用に `docs/ai/tmp/main_run_lowlog_wall.ps1` を作成し、`main_lowlog_wall_run_1` を起動（pid 16916、log `scratch/main_lowlog_wall_run_1.log`、dump `scratch/r023_main_lowlog_wall_1`、`PS2X_MAIN_PRIORITY_DIAG=0`、`PS2X_MAIN_SEMA_DIAG=0`、`PS2X_R013_STALL_SAMPLES=60`、`PS2X_R013_STALL_SAMPLE_TICKS=300`）。ntfy Priority3 送信済み。判定基準: vblank644/`0x2840a8` 早期 wall が再現するか、vblank29623/`0x28a1b4` 側へ戻るかを比較する。
- **main_rpc_target_diag_run_1 terminal 解析（2026-12-04）**: `exit:0`・elapsed `2676.96秒`・dump `scratch/r025_main_rpc_target_diag_1` 10点・notify ack `already-recorded`。meta `reason=stall vblank=12430 host_tick=124499 loop_tick=124500 pc=0x28a1b4 ra=0x28a1b4 dma/gif=6324 frame=1 640x512`。state compare は `scratch/main_no_diag_wall_run_1.log` と common vblank `100..12400` で `DETERMINISTIC`, `fields_first_diff={}`。詳細: `docs/ai/decisions/2026-12-04-main-rpc-target-diag-result.md`。
- **RPC target log 到達性（2026-12-04）**: `[r010:rpc-target]` は 24 件で全件 `target=0x2988d0 source=0x2988a4 kind=DirectCall`。`0x123790` / `0x2984b4` は target log として未観測だが、共有 cap 飽和による判定不能。KI-20261204-28 を作成。scheduler は thread2 sema4 wait、thread4 sema10 wait、thread3 ready、`gp_watch` は `signal_sema=0x9 pump_sema=0xa pump_thread=0x4 flag=1 produce=2 consume=2`。wall は jump-in missing-target ではなく semaphore/pump/manager lifecycle 系統。次は target 別 cap と semaphore owner 観測案をユーザー判断に出す。
- **main_lowlog_wall_run_1 結果と低ログ run の欠陥（2026-12-04）**: `exit:0`・elapsed `49分37秒`・dump 10点。meta `reason=stall vblank=12430 host_tick=134999 loop_tick=135000 elapsed_s=2887.45 pc=0x28a1b4 ra=0x28a1b4 dma/gif=6324 frame=1 640x512`。state compare は `main_sema_diag_run` と common vblank `100..12400` `DETERMINISTIC`、`main_rpc_diag_run` と common `100..600` `DETERMINISTIC`。tick_ring は loop `117000` 以降 `vblank=12430` / `pc=0x28a1b4` / dma/gif `6324` 固定。低ログのはずだったが、`PS2X_MAIN_PRIORITY_DIAG='0'` / `PS2X_MAIN_SEMA_DIAG='0'` は env present であるため diagnostic enabled になり、`FROM_VBLANK` 欠落で vblank0 側から priority/sema diag が走った可能性が高い。したがって `main_lowlog_wall_run_1` の 12430 早期 wall は低ログ再現としては無効。診断 env を remove した `main_no_diag_wall_run_1` を `scratch/r024_main_no_diag_wall_1` へ起動済み。
- **main_no_diag_wall_run_1 結果（2026-12-04）**: `exit:0`・elapsed `51分12秒`・dump 10点。meta `reason=stall vblank=12430 host_tick=128999 loop_tick=129000 elapsed_s=2821.4 pc=0x28a1b4 ra=0x28a1b4 dma/gif=6324 frame=1 640x512`。scheduler terminal は `ready_queues=q4(1)=[3]`, thread1 `prio=0/1 status=0`, thread2 sema4 wait, thread4 sema10 wait。state compare: no-diag / low-log / main_sema_diag は common vblank `100..12400` `DETERMINISTIC`。main_sema_diag だけが `vblank12500/12600` 以降へ進み、no-diag と low-log は `vblank12430` で DMA/GIF 固定。したがって current main binary の診断 env 無効時の実 wall は `vblank12430 pc=0x28a1b4` として扱う。`main_sema_diag_run` の 29623 は priority/sema diag active 下の timing-dependent progress 候補として区別する。原因調査のため、RPC target diag が outer `if` の外で dead-code になっていた `0x123790` / `0x2984B4` / `0x2988D0` を active 化する修正を入れ、`main_rpc_target_diag_fix_build` を開始した。
- **pump-body 静的追跡（2026-12-05）**: `sub_0029D7D0_0x29d7d0` を直接読んだ結果、pump 入口の `WaitSema(gp-0x7D94)` 復帰後に `consume != produce` で request table entry を処理し、handler 呼び出し後は entry offset `0x04` に 1 を書いて consume を modulo 16 で 1 進める形が見えた。この pump 自体は entry status を 0 に書き換える箇所ではなく、status `0x11` / `0x1D` 処理後は消費済み mark として `field04=1` が立つ説明が整合する。詳細は `docs/ai/decisions/2026-12-04-main-rpc-target-semaphore-diag-result.md` の `01:20 JST pump-body 静的追跡` に記録。次は pump 内部の `SignalSema(gp-0x7D84)` / `WaitSema(gp-0x7D88)` / syscall `0x76` の意味と、thread2 WaitSema id4 復帰後の request completion 関係を分離する。
- **producer / pump / thread2 semaphore 静的分離（2026-12-05 01:34）**: request producer `sub_0029C340_0x29c340` / `sub_0029C4C0_0x29c4c0` は entry status `0x11` を書き、`gp-0x78E8` modulo 0x8000 と `gp-0x78D4` produce modulo 16 を更新して `SignalSema(gp-0x7D94)` する。pump 内部 DMA 完了待ちは `SignalSema(gp-0x7D84)` → `WaitSema(gp-0x7D88)` → syscall `0x76` (`sceSifDmaStat`) → 負値まで wait loop → `WaitSema(gp-0x7D84)` → handler と分離した。thread2 `sub_002984A0_0x2984a0` は `0x35D704` に格納された semaphore id で `WaitSema` し、`sub_002984D0_0x2984d0` が main loop の `0x123538` 側から同じ id を `SignalSema` する。`sub_00298890_0x298890` / `sub_002988D0_0x2988d0` は RPC entry base `0x35D700` 系で offset `0x54=1` の slot だけ response 処理する。詳細は `docs/ai/decisions/2026-12-04-main-rpc-target-semaphore-diag-result.md` の `01:34 JST producer / pump / thread2 semaphore 静的分離` に記録。
- **通信完了条件の追加調査観点（2026-12-05 02:30 JST・静的のみ）**: `.104` main analysis で実装変更・run/diag 変更は行わず、静的解析のみで追加観点と所見を記録する。
  - SIF bind/call trace の所見:
    - `sub_00298FC8_0x298fc8` は request client 領域 `0x360000` 系から `sub_00106650_0x106650` (`sceSifBindRpc`) を `0x29905C` 付近で呼び、client `0x360180` を SID `0x80001300` へ bind する。bind 後の可用性確認は client 内 offset `0x24`、すなわち `0x360180 + 0x24 = 0x3601A4` を見ている。RPC command / rpcNum candidate は `0x80001301`, `0x80001302`, `0x80001303`, `0x80001304`, `0x80001305`。
    - `sub_00298F70_0x298f70` 系には client `0x360180` に対する RPC command `0x80001363` が見える。host IOP compat test `scratch/vendor/PS2Recomp/ps2xIOP/tests/iop_compatibility_tests.cpp` の `dbcSid = 0x80001300u` / `dbcVersion = 0x80001363u` と一致するため、`0x80001300` / `0x80001363` は DBCMAN version query candidate として強い。
    - `sub_0029B640_0x29b640` は RPC init helper で client `0x3873C0` を SID `0x1010101` へ `sceSifBindRpc`（`sub_00106650_0x106650`、call site `0x29B65C`）で bind し、`0x3873C0 + 0x24 = 0x3873E4` が非 0 になるまで retry する。caller 側では `sub_0027E860_0x27e860` から到達する init path を確認した。
    - `sub_0029D7D0_0x29d7d0` の RPC tail と `sub_0029DAF0_0x29daf0` の RPC queue は client `0x3873C0` を `SifCallRpc` の `$a0` として使う。RPC number は entry offset `0x00` から来る。request table `0x364A70` の status `0x11` entry が rpcNum `0x11` として RPC へ渡されうる。`status=0x11` は ps2sdk 標準 `SifRpcClientData` status ではなく本タイトル側 request status として扱う。
  - `status` field write observation candidate:
    - main pump request table: `sub_0029D7D0_0x29d7d0` base `0x364A70`, stride `(idx*32-idx)*4 = 124`, consume `gp-0x78D8`, produce `gp-0x78D4`。status compare は `0x11` → `0x1D` の順。`0x11`/`0x1D` は DMA/handler path を経由するが、handler 後に entry offset `0x74 > 0` なら RPC tail へ進む。status が `0x11`/`0x1D` 以外の場合は `0x29d8b4` の RPC path へ直接進む。
    - RPC queue table: `sub_0029DAF0_0x29daf0` は `WaitSema(gp-0x7DA0)` で起動し、active flag `gp-0x78DC`, active table base `0x365230`, consume table base `0x3652B0`, produce `gp-0x78E0`, consume `gp-0x78E4` 系を使う。call site `$t0 = [0x3673B4] + 0x54`, `$t1 = 0x367340`, `$t2 = 0x14`, `$t3 = 0` を確認。active/hardcoded entry 経路では RPC 応答 copy 後に `SignalSema(gp-0x7D80)`、`gp-0x78DC = 0`、entry offset `0x04 = 1`、`SignalSema(gp-0x7D9C)`、`SignalSema(gp-0x7D7C)` まで進む。consume loop 経路では RPC 応答 copy 後に `SignalSema(gp-0x7D80)` と entry offset `0x04 = 1` だけを書き、consume を modulo 64 で進めて `gp-0x7D9C` / `gp-0x7D7C` は signal しない。つまり status 完了 signal が立つのは queue の active entry 経路であり、consume 経路だけ消化している run では status signal が立たない。
    - RPC status completion: `sub_0029D9B0_0x29d9b0` は parity gate `gp-0x78C4` で動作し、特定条件でのみ `SifCheckStatRpc(0x364520)` を呼ぶ。RPC busy なら skip 側に回り、非 busy なら `0x364510`, `0x364540`, `0x364490` size `132` 系のデータ受け取り経路 (`GetOtherData(0x364520, gp-0x78CC, 0x364490, 132)`) や `PollSema(gp-0x7D8C)` 系へ進む可能性がある。status check client `0x364520` と RPC call client `0x3873C0` の同一 request への対応が未確定であり、host `SifCheckStatRpc` が unknown client に対して 0 を返すため、client 対応がズレると RPC busy 判定が偽の「完了」になる可能性がある。
    - RPC helper table: base `0x360A48`, stride `0x334`。`sub_0029A570_0x29a570` は entry offset4 を見て helper state を選び、`sub_0029A808_0x29a808` 系は `sub_00299570_0x299570` を呼んで entry active 化と offset12 への結果書き込みを行う可能性がある。`sub_00299570_0x299570` の RPC manager/state transition は未確定。
  - EE/IOP stub 実装差異 candidate:
    - host EE `SifBindRpc` は第 2 引数 rpcId/SID を `g_rpc_clients[clientPtr].sid` に保存し、server 登録可否が `PS2IopTransport::canBindRpc` → `PS2Runtime::canBindIopRpc` → `IopSubsystem::canBindRpc` に依存する。emulated IOP が `hasRpcServer(sid)` を持たず、`IopSubsystem::routes` にも route が無い場合は server dummy を作らない。
    - host `SifCallRpc` は register ABI pack を `$t0`, `$t1`, `$t2`, `$t3` と stack fallback から推定する。RPC が IOP transport 側で unhandled の場合でも client を synchronous に完了させうるが、`signalCompletion` は registered server などの条件で立つため、target server 不在時は status 書き込み・semaphore signal・IOP service 応答のどれが欠けているかを runtime 確認する必要がある。
    - host source literal search で `0x1010101`, `0x10101` は見つからなかった。`0x80001300` DBCMAN route は test/HLE expectations 側に存在するが、ゲーム側 IRX load / `SifLoadModule` 呼び出し痕跡は静的 grep で見つかっていない。`sceSifLoadModule` wrapper `sub_0010B8C0_0x10b8c0` と `sceSifLoadModuleBuffer` wrapper `sub_0010B2B0_0x10b2b0` はあるが、ゲーム直接 call は未観測。
    - RPC queue producer owners: `sub_0029B640_0x29b640`, `sub_0029BBE0_0x29bbe0`, `sub_0029BD00_0x29bd00`, `sub_0029BE20_0x29be20`, `sub_0029BF40_0x29bf40`, `sub_0029C060_0x29c060`, `sub_0029C1C0_0x29c1c0`, `sub_0029C610_0x29c610`, `sub_0029C730_0x29c730`, `sub_0029C860_0x29c860`, `sub_0029C9F0_0x29c9f0`, `sub_0029CB10_0x29cb10`, `sub_0029CC40_0x29cc40`, `sub_0029CE70_0x29ce70`, `sub_0029D060_0x29d060`, `sub_0029D3A0_0x29d3a0` が `gp-0x78EC` を modulo `0x8000`、`gp-0x78E0` を modulo 64 で更新し、`SignalSema(gp-0x7DA0)` で RPC queue thread を起こす。これらは `0x3652B0 + idx * 124` 系の queue entry を書く。main-loop 側では `sub_0027EA10_0x27ea10` / `sub_0027E8A0_0x27e8a0` 経由で一部 producer が呼ばれる。`gp-0x78DC` active flag は generated code 上で clear (`sw $zero`) と read しか見えず、1 へ立てる writer が generated code 側に無い。ELF static init や library IRX が立てない限り `sub_0029DAF0_0x29daf0` は consume 経路だけを進め、`gp-0x7D9C` / `gp-0x7D7C` 完了 signal を出さない可能性が高い。
    - host RPC loop gap: `sceSifRpcLoop` stub (`ps2_stubs::sceSifRpcLoop`) と `sceSifExecRequest` stub は 0 を返すだけ。generated RPC server thread `sub_00111EC0_0x111ec0` は `sceSifSetRpcQueue` を queue `0x35FC0` に対し、`sceSifRegisterRpc` を sd `0x35FD8`, sid `0x80000400`, func `0x1122F8`, buf `0x306040` で呼んだ後 `sceSifRpcLoop(0x35FC0)` へ tail call するため、host stub では RPC request queue loop が継続しない。現行 wall の直接対象がこの sid かは未確認だが、EE-side RPC queue 要求を host が処理していない候補として保持する。
    - よって target RPC server の最有力候補は (a) `0x80001300` / `0x80001363` の DBCMAN version query 系統、(b) `0x1010101` のゲーム側独自 service / IRX server 系統。どちらが現行 `vblank=12430`, `pc=0x28a1b4` wall に対応するかは runtime mapping が必要だが、本指示により実装は行わない。

## その28 通信完了条件静的解析（2026-12-05 04:30 JST・status client 0x364520）

- 対象 dump: `scratch/r024_main_no_diag_wall_1/rdram.bin`。検査スクリプト `docs/ai/tmp/inspect_rpc_completion_addresses.py` を実行し、出力 `scratch/main_rpc_status_table_inspect.txt` を全 206 行確認した。実行コマンド:
  `python docs/ai/tmp/inspect_rpc_completion_addresses.py scratch/r024_main_no_diag_wall_1/rdram.bin > scratch\main_rpc_status_table_inspect.txt`
- `0x364520` は host `sceSifGetOtherData` の metadata 更新により生成された痕跡がある。dump では:
  - `0x364520 + 0x10 = 0x364530 = 0x001C7F40`
  - `0x364520 + 0x14 = 0x364534 = 0x00364490`
  - `0x364520 + 0x18 = 0x364538 = 0x00000084`
  - `0x364520 + 0x20 = 0x364540` 以降に status data 相当の `0x02/0x01/0x03` pattern が続く。
- host `SIF.cpp::sceSifGetOtherData` は成功時に第 1 引数 `rdAddr` の offset `0x10`, `0x14`, `0x18` へ src/dst/size を書く。上の dump 値は status helper `sub_0029D9B0_0x29d9b0` が呼ぶ `GetOtherData(0x364520, gp-0x78CC, 0x364490, 132)` に対応する。つまり `gp-0x78CC = 0x1C7F40` からの IOP→EE 転送が少なくとも 1 回成功し、`0x364520` の receive metadata が更新されている。
- `gp-0x78CC` の静的生成経路は `sub_0029B640_0x29b640` 内にある。`sceSifAllocSysMemory` 系呼び出しの結果を `gp-0x78FC` / `gp-0x78F8` / `gp-0x78D0` へ保持し、`0x29B714`〜`0x29B724` で `gp-0x78D0` から 16 byte 丸めした値を `gp-0x78CC` へ保存する。`gp-0x78D0` への direct write は `sub_0029B640_0x29b640` 内のみ、`gp-0x78CC` への direct write も同じ関数内のみ。
- status helper の gate:
  - `sub_0027E7D0_0x27e7d0` が `sub_0027EA10_0x27ea10`, `sub_0027E8A0_0x27e8a0` の後に `sub_0029D9B0_0x29d9b0` を呼ぶ。
  - `sub_0029D9B0_0x29d9b0` は `gp-0x78C4` を 1 増やし、`gp-0x78C4 + 1` の LSB が 0 のときだけ `SifCheckStatRpc(0x364520)` 経路へ入る。LSB が 1 のとき、データ取得を飛ばして semaphore completion 側へ進む。
  - host `SifCheckStatRpc` は `g_rpc_clients` に `0x364520` が無いと 0 を返す。生成コードで `0x364520` を `sceSifBindRpc` へ渡す direct call は未観測。よって host 上では RPC busy 判定が常に false になりうるが、data copy 側は実行されうる。
- status helper の flag/data 分岐:
  - `SifCheckStatRpc` 戻り値 0 後に `FAST_READ32(0x364510)` を読む。dump では `0x364510=0x00000000`。
  - `0x364510 != 0` なら `GetOtherData(0x364520, gp-0x78CC, 0x364490, 132)` 経路。
  - `0x364510 == 0` なら `func_11A548` = `ps2_stubs::memcpy(dst=0x364540, src=0x364490, size=0x84)` へ行き、続く 36 件 loop で `0x364540 + i` と `0x364540 + 0x40 + i` を調べ、条件により `0x3645D0 + 20*i + 0x11` / `0x3645D0 + 20*i + 0x12` を 0 にクリアする。dump では `0x364490` と `0x364540` の先頭 132 byte pattern が一致し、memcpy 後の状態と整合する。
- `0x364510` への generated direct writer は未発見。`lw $v0, 0x4510($v0)` は status helper 1 箇所のみで、`sw $..., 0x4510($...)` や `FAST_WRITE32(0x3645...)` は無い。flag の writer は生成コード内の直接参照ではなく、computed path / library / static init 候補として未確定。
- `sub_0029B640_0x29b640` は RPC status 領域初期化も行う。`gp-0x78E4`, `gp-0x78E0`, `gp-0x78D8`, `gp-0x78D4` を 0 にし、`0x3645D0` に対して 36 件分の 0 reset を `sb/sw` で書く。`gp-0x78C4` の direct writer は status helper 1 箇所のみ。
- request table / RPC queue の dump 対応候補:
  - request table `0x364A70` には `gp_watch.txt` の `gp-0x78D4=2`, `gp-0x78D8=2` と整合して idx0/idx1 のみ nonzero。
  - request idx0: `offset0=0x11`, `offset4=1`, `offsetC=0x0D`, `offset10=1`, `offset18=1`, `offset20=0x000A1000`, `offset24=0x0010A000`, `offset28=0x000A1000`, `offset2C=0x008D23E0`, `offset30=0x0027F5D0`。
  - request idx1: `offset0=0x11`, `offset4=1`, `offset8=1`, `offsetC=0x0C`, `offset10=1`, `offset14=2`, `offset18=3`, `offset20=0x00049000`, `offset24=0x0010A000`, `offset28=0x00049000`, `offset2C=0x008D23E0`, `offset30=0x0027F5D0`。
  - RPC queue consume table `0x3652B0` と active table `0x365230` は dump 上で overlap が見える。`gp_watch.txt` の `gp-0x78E0=0x36`, `gp-0x78EC=0xb6` は consume table index と RPC manager seq の現在値だが、これだけでは request table idx と consume entry idx の 1:1 対応は確定できない。
  - 静的候補: `sub_0029BBE0_0x29bbe0` 系 producer は `0x3652B0 + gp-0x78E0*124` の `offset0` に command 相当（例 `0x1B`）、`offset10` に `gp-0x7DA0` semaphore id、`offsetC` に引数を書き、`gp-0x78E0` を modulo 64、`gp-0x78EC` を modulo `0x8000` で進めて `SignalSema(gp-0x7DA0)` する。この shape から、request table の `offsetC` と consume table の `offset0` が同一 command で対応する候補が残る。
  - dump 上の候補照合:
    - request idx0 `offsetC=0x0D` ↔ consume idx10 `offset0=0x0D`, `offset4=1`, `offsetC=0x0D`
    - request idx1 `offsetC=0x0C` ↔ consume idx35 `offset0=0x0C`, `offset4=1`, `offsetC=0x0C`
    - ただし request table の `offset20/24/28` 系 memory fields は該当 consume entry にそのまま現れておらず、exact mapping は未確定。
- server route dump 状態:
  - `scratch/r024_main_no_diag_wall_1/iop_state.txt` には `loaded_modules=11`, `iop_threads=13`, `rpc_servers=7`。
  - services: MCSERV `active=0`, sid decimal `2147484672` / `2147484800` = `0x80000400` / `0x80000480`。dbcman `active=0`, sid decimal `2147488512` = `0x80001300`, `version_queries=0`, `failed_version_replies=0`。libsd `active=0`, sid decimal `2147485441` = `0x80000701`。
  - `0x1010101` に対応する host service/route は dump に無い。`sub_0029B640_0x29b640` の `sceSifBindRpc(client=0x3873C0, sid=0x1010101)` は host route 不在候補。一方 `GetOtherData` による `0x364520` / `0x364490` / `0x364540` 更新は server route とは別に IOP memory copy として成立している。
- 評価: status client `0x364520` は generated code の direct bind 先ではなく、host `GetOtherData` metadata と status data copy の中心として更新されている。通信完了条件は「RPC server route 応答そのもの」より、`GetOtherData` 完了後の status buffer copy と `sub_0029D9B0` の semaphore completion 条件、そして RPC queue active entry の完了 signal のどれが欠けるかを分ける必要がある。次はこの 3 点のうち `0x364510` writer と request table / consume entry mapping、`gp-0x78DC` active writer を静的に確定する。

## その29 通信完了条件静的解析（2026-12-05 04:58 JST・bound client 0x3873C0 / server data 0x1F10200）

- 対象 dump: `scratch/r024_main_no_diag_wall_1/rdram.bin`。追加検査スクリプト:
  - `python docs/ai/tmp/inspect_rpc_active_queue.py scratch/r024_main_no_diag_wall_1/rdram.bin > scratch\main_rpc_active_queue_inspect.txt`
  - `python docs/ai/tmp/inspect_rpc_client_semas.py scratch/r024_main_no_diag_wall_1/rdram.bin > scratch\main_rpc_client_semas_inspect.txt`
  - `python docs/ai/tmp/inspect_rpc_server_data.py scratch/r024_main_no_diag_wall_1/rdram.bin > scratch\main_rpc_server_data_inspect.txt`
- その28 の「`0x1010101` host route 不在候補」は、bound client dump により一部修正する。`sub_0029B640_0x29b640` の冒頭で `func_106650` = `sceSifBindRpc(client=0x3873C0, sid=0x1010101, mode=0)` が呼ばれ、host bind 後は client `+0x24` である `0x3873E4` が `0x01F10200` になっている。host `SifBindRpc` は `canBindRpc(sid)` が true のとき guest RAM 上の dummy `t_SifRpcServerData` を確保し `client->server` へ入れるため、少なくとも bind 時点で host RPC server registry に sid `0x1010101` が許容されている。
- bound client `0x3873C0` dump:
  - `hdr.pkt_addr = 0x00000000`
  - `hdr.rpc_id = 0x00000005`
  - `hdr.sema_id = 0xFFFFFFFF`
  - `hdr.mode = 0x00000000`
  - `command = 0x00000018`
  - `buf = 0x00000000`
  - `cbuf = 0x00000000`
  - `end_function = 0x00000000`
  - `end_param = 0x00000000`
  - `server = 0x01F10200`
- server data `0x01F10200` dump:
  - `sid = 0x01010101`
  - `func = 0x00000000`
  - `buf = 0x00000000`
  - `size = 0x00000058`
  - `client = 0x003873C0`
  - `rpc_number = 0x00000018`
  - `recvbuf = 0x00367340`
  - `rsize = 0x00000014`
  - `rmode = 0x00000001`
  - `rid = 0x00000000`
- これらは host `SifCallRpc` が更新した dummy server data と整合する。`server->func = 0` なので、この server descriptor 自体は IOP 側 RPC handler function を保持していない。`iop_state.txt` の `rpc_servers=7` は IOP RPC bridge の server 数を示すが、`sids` 一覧は dump されていない。sid `0x1010101` が bridge 側に function 付きで登録されているかは未確定。
- wrapper 名確定:
  - `func_102760` = `CreateSema` / syscall `0x40`
  - `func_102770` = `DeleteSema` / syscall `0x41`
  - `func_102780` = `SignalSema` / syscall `0x42`
  - `func_1027A0` = `WaitSema` / syscall `0x44`
  - `func_1027B0` = `PollSema` / syscall `0x45`
  - `func_105688` = `ps2_stubs::sceSifSetDma`
  - `func_102B00` = `sceSifDmaStat` / syscall `0x76`
  - `func_106830` = `ps2_syscalls::sceSifCallRpc`
  - `func_106650` = `sceSifBindRpc`
  - `func_106A30` = `SifCheckStatRpc`
  - `func_106388` = `sceSifGetOtherData`
  - `func_11A548` = `ps2_stubs::memcpy`
- status helper の semaphore completion は `PollSema` である。`sub_0029D9B0_0x29d9b0` の末尾:
  - `$s0 = gp-0x7D8C` を保存し、`PollSema(gp-0x7D8C)` を呼ぶ。
  - 保存値と戻り値が一致する場合、`SignalSema(gp-0x7D90)` → `SignalSema(gp-0x7D8C)` を行い、次へ進む。
  - 一致しない場合、`$s0 = gp-0x7D84` を保存し、`PollSema(gp-0x7D84)` を呼ぶ。
  - 保存値と戻り値が一致する場合、`SignalSema(gp-0x7D88)` → `SignalSema(gp-0x7D84)` を行う。
- request pump `sub_0029D7D0_0x29d7d0` の status `0x11` 分岐は DMA transfer を待つ:
  - `WaitSema(gp-0x7D94)` から開始。
  - `gp-0x78D8 != gp-0x78D4` のとき request entry を処理。
  - `entry.offset0 == 0x11` なら stack に `src=entry.offset2C`, `dest=entry.offset24`, `size=entry.offset28`, `attr=0` の DMA descriptor を組み、`sceSifSetDma(sp+0x40, 1)` を呼ぶ。
  - DMA id を `$s1` に保持し、`SignalSema(gp-0x7D84)` → `WaitSema(gp-0x7D88)` → `sceSifDmaStat($s1)` の loop を `sceSifDmaStat` が負になるまで回し、最後に `WaitSema(gp-0x7D84)` へ進む。
  - dump request idx0 の DMA descriptor 相当: `src=0x008D23E0`, `dest=0x0010A000`, `size=0x000A1000`。idx1 相当: `src=0x008D23E0`, `dest=0x00049000`, `size=0x00049000`。
- request pump / RPC queue consume の RPC tail は bound client `0x3873C0` を使う:
  - `WaitSema(gp-0x7D80)`
  - `memcpy(0x367360, entry + 0xC, 0x54)`
  - `sceSifCallRpc(client=0x3873C0, command=entry.offset0, mode=0, send=0x367360, sendSize=0, recv=0x367340, recvSize=0x14, endFunction=0, endParameter=0)`
  - response 先頭 20 byte を `entry + 0x60` へ copy
  - `SignalSema(gp-0x7D80)`
  - `entry.offset4 = 1`
- host `SifCallRpc` の completion semaphore は `client->hdr.sema_id`、またはそれが `0xFFFFFFFF` / `0` なら `endParameter`。dump client では `hdr.sema_id = 0xFFFFFFFF` かつ `endParameter = 0` なので、host RPC 完了 signal は id 0 として無効化される。guest 側の完了進行は `gp-0x7D80`, `gp-0x7D84` / `gp-0x7D88`, `gp-0x7D8C` / `gp-0x7D90` の semaphore handshake で見る必要がある。
- current wall の RPC queue 状態:
  - `gp-0x78E4 = 0x35` = consume index
  - `gp-0x78E0 = 0x36` = produce index
  - `gp-0x78EC = 0xB6` = seq counter
  - `gp-0x78DC = 0x00000000` = active flag off
  - hard-coded active entry base `0x365230` の `offset0x74 = 0`、active entry idx0 は全 0。active path は active flag off で skip。
  - consume entry idx `0x35` は `0x366C5C`: `offset0=0x18`, `offset4=2`, `offset8=0xB5`, `offsetC=0x16`, `offset10=0x2000`。
  - produce slot idx `0x36` は `0x366CD8`: `offset0=0x0D`, `offset4=1`, `offset8=0x76`, `offsetC=0x17`, `offset10=0x2000`。
- これにより current wall では RPC queue consume path が command `0x18` を RPC tail へ渡す状態にある。request table 側の `0x11` DMA entries と RPC queue consume `0x18` / `0x0D` は、current dump 上では同じ index・同じ entry としては対応しない。request pump と RPC queue pump は bound client `0x3873C0` を共通利用するが、entry layout の producer 経路は別系統として扱うべき。
- `gp-0x78DC` は generated direct writer が `0x29DBF4` の clear (`sw $zero, -0x78DC($gp)`) 1 箇所のみで、set 経路は未確定。active path の handshake semas `gp-0x7D9C` / `gp-0x7D7C` も、init で `CreateSema` され dump では id `0xB` / `0x8` だが、runtime でどちらが signal されうるかは静的に未確定。
- 次の静的解析: sid `0x1010101` の host RPC bridge server registration (`function != 0`)、RPC queue consume entry `0x35` の producer、request pump DMA handshake と status helper `PollSema` 完了条件の接続、`gp-0x78DC` set 経路を特定する。

## その30 RPC queue producer 静的解析（2026-12-05 05:03 JST・consume entry 0x35 / command 0x18）

- RPC queue consume entry idx `0x35` command `0x18` の producer は `sub_0029BE20_0x29be20` と確定した。`sub_0029BE20` は:
  - `0x3652B0 + gp-0x78E0 * 124` の `offset0` に `0x18` を書く。
  - 同じ entry の `offset0x74` / `offset0x78` を 0 にして応答待ち状態にする。
  - `func_1027D0` = `ReferSemaStatus(gp-0x7DA0)` を読み、signal sema の count が max より小さいときだけ producer を進める。
  - `0x3652B4 + idx*124` こと `offset4` に `2` を書く。
  - `0x3652B8 + idx*124` こと `offset8` に `gp-0x78EC` の旧 seq を書く。
  - `gp-0x78EC` を modulo `0x8000`、`gp-0x78E0` を modulo 64 で進め、`SignalSema(gp-0x7DA0)` する。
- dump 値はこの producer と整合する:
  - consume idx `0x35` entry `0x366C5C`: `offset0=0x18`, `offset4=2`, `offset8=0xB5`
  - `gp-0x78EC=0xB6` は producer 後の seq。
  - `gp-0x78E0=0x36` は producer 後の produce index。
  - produce slot idx `0x36` の `offset0=0x0D`, `offset4=1`, `offset8=0x76` は別 producer 系統の古い残存値であり、この producer による現在の書き込みではない。
- `sub_0029BE20` の直接 caller には `sub_0027EDC0_0x27edc0` がある。`sub_0027EDC0` は:
  - `gp-0x7ACC != 0` なら、
  - `gp-0x7ABC != 0xFF` なら、
  - `sub_0029BE20` を呼び、
  - 呼び出し後に `gp-0x7AC0 = 0` へクリアする。
  - `gp-0x7ABC == 0xFF` のとき producer を呼ばず `gp-0x7AC0` をクリアする。
- wall dump の gate:
  - `gp-0x7ACC @0x2FC5A4 = 1`
  - `gp-0x7ABC @0x2FC5B4 = 4`
  - `gp-0x7AC0 @0x2FC5B0 = 0`
  - つまり command `0x18` producer は gate を通過できる状態、かつ `gp-0x7AC0` は producer 後の clear 状態と整合する。
- request table producer 系統は別にある。`sub_0029C340_0x29c340` は status index `< 0x25` を受理し、`0x3645CF + statusIndex * 36` などの status table 値を見て、`sub_0029C4C0_0x29c4c0` 経由で request entry を生成する。`sub_0029C4C0` は request entry `offset0` に `0x11` を書き、status table 由来の値を `offset10/14/18/1C/20/24/28/2C/30/34` などに展開する。その後の request pump が status `0x11` を DMA として処理し、bound client `0x3873C0` へ RPC tail を渡す。
- 現在分離できた系統:
  - status data 系統: `sub_0029D9B0` が `0x364520`, `gp-0x78CC`, `0x364490`, `0x364540`, `0x3645D0` を扱い、`PollSema(gp-0x7D8C)` / `PollSema(gp-0x7D84)` で完了 semaphore を確認する。
  - request table 系統: status table から request entry `0x11` を生成し、request pump が `sceSifSetDma` / `sceSifDmaStat` handshake を行い、bound client `0x3873C0` へ RPC する。
  - RPC queue 系統: `sub_0029BE20` 系が consume entry command `0x18` を queue へ投入し、`sub_0029DAF0` consume path が bound client `0x3873C0` へ RPC する。
- 未確定は次の 2 点に絞れた:
  - request pump の DMA handshake 完了が `gp-0x7D84` / `gp-0x7D88` pair を介して status helper の `PollSema(gp-0x7D84)` 条件にどう接続するか、host `sceSifDmaStat` が guest 側の負値待ちを終了させる条件になっているか。
  - sid `0x1010101` の host IOP RPC bridge 側に `function != 0` の server registration があるか。dummy server data `0x1F10200` は存在するが `func = 0` なので、RPC handler が実際に呼ばれたかは bridge 内部状態を見ない限り確定できない。

## その31 request pump DMA handshake と status helper 完了接続の確定（2026-12-05 05:25 JST・PollSema host semantics）

- host `sceSifDmaStat` は `scratch/vendor/PS2Recomp/ps2xRuntime/src/lib/Kernel/Stubs/SIF.cpp` で常に `-1` を返す。コメントは "Transfers are applied immediately by `sceSifSetDma` in this runtime"。したがって request pump の status `0x11` DMA ループは host DMA 完了待ちでは回っておらず、guest semaphore handshake が完了条件本体である。
- request pump `sub_0029D7D0_0x29d7d0` の status `0x11` branch 確定:
  - request entry `+0x2C` src, `+0x24` dest, `+0x28` size を stack descriptor `sp+0x40`, `sp+0x44`, `sp+0x48` に書き、attr `sp+0x4C` は 0。
  - dest が 0 なら DMA branch を skip して label `0x29D89C` の handler/RPC tail へ飛ぶ。
  - `sceSifSetDma(sp+0x40, 1)` が 0 を返したときだけ `0x29D850` で再試行する。
  - 0 でない返り値 `$s1` を DMA transfer id として保持する。
  - `SignalSema(gp-0x7D84)` して `gp-0x7D84` に 1 を预積みする。
  - `WaitSema(gp-0x7D88)` でブロックする。
  - `sceSifDmaStat($s1)` を呼び、結果が 0 以上なら `WaitSema(gp-0x7D88)` ループへ戻る。この host では `-1` が即返るので通常 1 回で抜ける。
  - `WaitSema(gp-0x7D84)` で status helper 側の signal を待つ。
- status helper `sub_0029D9B0_0x29d9b0` の完了接続確定:
  - `sceSifGetOtherData(client=0x364520, 0x364490, 0x364540, 0x84, gp-0x78CC)` を呼ぶ。
  - `gp-0x7D8C` の semaphore id を `$s0` に退避し、`PollSema(gp-0x7D8C)` を呼ぶ。
  - host `PollSema` は count ではなく、成功時は semaphore id を返し、count が 0 なら `KE_SEMA_ZERO` を返す (`EeScheduler::pollSemaphore` が `--count` 後 id を返す)。
  - `$s0 == $v0` は「PollSema がその sema を消費できた」判定であり、semaphore id と return id を比較している。
  - 分岐:
    - `PollSema(gp-0x7D8C)` 成功時: `SignalSema(gp-0x7D90)`、`SignalSema(gp-0x7D8C)` してから `gp-0x7D84` 側を消費する。
    - `PollSema(gp-0x7D8C)` 失敗時: `gp-0x7D84` 側を消費する。
    - いずれの場合も `PollSema(gp-0x7D84)` を試し、成功時のみ `SignalSema(gp-0x7D88)` してから `SignalSema(gp-0x7D84)` を返す。失敗時は signal せず戻る。
- これにより request pump status `0x11` handshake と status helper の接続は次の形で確定した:
  1. request pump が `gp-0x7D84` を signal して预積み、`gp-0x7D88` でブロックする。
  2. status helper が `PollSema(gp-0x7D84)` でその预積みを消費する。
  3. status helper が `gp-0x7D88` を signal して request pump の `WaitSema(gp-0x7D88)` を開放する。
  4. status helper が `gp-0x7D84` を signal して request pump の `WaitSema(gp-0x7D84)` を開放する。
- したがって request pump の DMA 完了は host `sceSifDmaStat` の返り値ではなく、status helper が `gp-0x7D84` を消費できる状態にあるかどうかで完了する。dump の wall 時点では request produce/consume が `0x2/0x2` なので request pump は status `0x11` branch に留まっていない可能性が高い。
- RPC tail の `sceSifCallRpc` 引数訂正:
  - `sub_0029D7D0` / `sub_0029DAF0` とも、host `SifCallRpc` は register convention を採用している:
    - `$a0 = client = 0x3873C0`
    - `$a1 = entry.offset0 = command/rpcNum`
    - `$a2 = mode = 0`
    - `$a3 = 0x367360`
    - `$t0 = sendSize = [0x3673B4] + (0x3673B8 - 0x367360) = [0x3673B4] + 0x58`
    - `$t1 = recv = 0x367340`
    - `$t2 = recvSize = 0x14`
    - `$t3 = endFunction = 0`
  - host は `sendSize` を `server->size` に書く。dump server `size = 0x58` は `sendSize` であり、旧記録の `sendSize=0` は誤り。
- host `handleRpc` の server route:
  - `IopSubsystem::canBindRpc(sid)` は core service route または `emulator.hasRpcServer(sid)` が true なら server dummy を alloc する。
  - `SifBindRpc` は IOP bridge 側 `hasRpcServer(0x1010101)` が true なら guest dummy `0x1F10200` を作って `g_rpc_servers[0x1010101]` に登録する。dummy の `func` は 0 のまま。
  - `SifCallRpc` では bridge が handled なら `serverDispatchPolicy = Suppress` で guest `server->func` dispatch  suppress、bridge の `RpcServer.function` を実行して recv buffer へ写す。
  - bridge 未 handle で guest dummy `server->func=0` なら、host RPC は unhandled fallback で recv buffer を 0 で埋める可能性がある。つまり通信完了そのものは semaphore/queue で進むが、server handler による意味的な応答があるかは IOP bridge registration の dump が無い限り未確定として残す。
- 更新された remaining blocker:
  - `gp-0x78DC` set 経路: RPC queue active path の handshake は clear 側だけ確認済み。set 候補は request pump / status table / RPC producer 周辺に残る。
  - sid `0x1010101` bridge server registration: host dump は `rpc_servers=7` の数だけ示し、`sid` / `function` / `serverData` 内訳を出さない。次は host dump 拡張または IOP 側 generated / module state の確認が必要。

## その32 scheduler dump による wall 時点の通信 thread / semaphore 状態（2026-12-05 05:33 JST）

- `scratch/r024_main_no_diag_wall_1/scheduler.txt` は通信系の thread と semaphore を直接示す。
- wall 時点の thread:
  - `thread id=1 pc=0x102788 ra=0x29bf24`: `sub_0029BE20` の末尾近く。`0x29bf1c` の `SignalSema(gp-0x7DA0)` 直後で、RPC queue producer が signal した状態。
  - `thread id=3 pc=0x1027a8 ra=0x29db1c entry=0x29daf0`: RPC queue pump `sub_0029DAF0`。`gp-0x7DA0` 側で ready/wait-from-signal の状態。producer の `SignalSema(gp-0x7DA0)` によって RPC consume path が起動可能であることと整合する。
  - `thread id=4 pc=0x1027a8 ra=0x29d7e8 entry=0x29d7b0 wait=2(id=10)`: request pump 側スレッド。`gp-0x7D94` pump sema id10 でブロック中。request produce/consume `0x2/0x2` と整合する。
  - `thread id=2 pc=0x1027a8 ra=0x2984b4 entry=0x2984a0 wait=2(id=4)`: `sub_002984A0` が `0x35D704` に保存された sema id4 でブロック中。`0x35D704` には `sub_00298CD0_0x298cd0` が `CreateSema(init=0,max=0xFF)` の id を保存し、`sub_002984D0_0x2984d0` が同じ sema を signal する。
- wall 時点の semaphore:
  - id4: `count=0 max=255 waiters=1`。thread2 が `0x35D704` 経由で待機中。
  - id7 `gp-0x7D80`: `count=1 max=1`。RPC mutex sema が available。
  - id8 `gp-0x7D7C`: `count=1 max=1`。active handshake sema が available。
  - id9 `gp-0x7DA0`: `count=0 max=64 waiters=0`。producer 直後で waiter が解放され count 0。host `SignalSema` は waiter がいる側で count を増やさず wake する。
  - id10 `gp-0x7D94`: `count=0 max=16 waiters=1`。request pump が request 投入待ち。
  - id11 `gp-0x7D9C`: `count=0 max=1`。
  - id12 `gp-0x7D90`: `count=0 max=1`。
  - id13 `gp-0x7D8C`: `count=0 max=1`。status helper の first PollSema は現在の dump では成功しない状態。
  - id14 `gp-0x7D88`: `count=0 max=1`。request pump DMA handshake 開放待ちの状態。
  - id15 `gp-0x7D84`: `count=0 max=1`。request pump が预積み signal を保持していない状態。
- これにより wall 時点では status helper が request pump の DMA handshake を開放するための `gp-0x7D84` 预積みは無い。request pump id10 で待機中なので status `0x11` branch には入っていない可能性が高い。
- RPC consume path 側の状態:
  - `gp-0x7D80` id7 count1。RPC tail の `WaitSema(gp-0x7D80)` は取れる。
  - `gp-0x7DA0` id9 は signal 直後で waiter を解放済み。RPC pump thread3 が consume entry idx `0x35` を処理できる位置にある。
  - `gp-0x7D88` id14 count0 は RPC consume 本体ではなく request pump status `0x11` handshake 側で必要。
- `0x35D704` sema id4 の system は通信完了 handshake とは別だが、main thread 起点で signal される worker loop であることが scheduler と code から分かる:
  - `sub_002984A0`: `WaitSema(0x35D704)` -> `func_298890` 実行ループ。
  - `sub_002984D0`: `SignalSema(0x35D704)`。
  - `sub_00298CD0`: `CreateSema(init=0,max=0xFF)` して `0x35D704` に保存。
  - `0x123538` から `sub_002984D0` が呼ばれる。

## その33 request table producer `sub_0029C340` / `sub_0029C4C0` の入口と queue signal（2026-12-05 05:40 JST）

- `sub_0029C340_0x29c340` の signature は `$a0 = statusIndex` として振る舞い、`0 < $a0 < 0x25` のときだけ status table を見る。
- status table gate:
  - `$v1 = ($a0 << 2 + $a0) << 2` こと `$a0 * 20`。
  - `0x3645CF + $a0 * 20` の byte が 0 なら request を作らない。
  - `0x3645BC + $a0 * 20` の byte が 0 なら request を作らない。
  - 両方許可されたときだけ label `0x29C3BC` で request entry を生成する。
- `sub_0029C340` は request entry base として `0x364A70 + gp-0x78D4 * 124` を選び、`sub_0029C4C0` を呼ぶ。
- `sub_0029C4C0` の確定した entry 展開:
  - `entry.offset0 = 0x11` を常に書く。
  - `entry.offset14 = [0x3645C0 + statusIndex * 20]`。
  - `entry.offset18 = byte [0x3645BC + statusIndex * 20]`。
  - `entry.offset1C = [0x3645C4 + statusIndex * 20]`。
  - `entry.offset20 = $a3`。
  - `entry.offset24`, `offset28`, `offset2C` は request pump の DMA descriptor src/dest/size として使われる。`sub_0029C4C0` は `$a2`, `$a3`, `[0x3645C0...]` 等からこれらを埋める。
  - `entry.offset30`, `offset34` は handler function pointer / handler arg として request pump が `jalr` で使う。
  - `entry.offset74`, `offset78` は 0 に初期化され、RPC response length / response data pointer として後段で使う。
- `sub_0029C4C0` には status table 値の追加 check もある:
  - `$a1 == 2` なら byte を 1 にして check 分岐へ進む。
  - status table の `0x3649C8 + statusIndex*4`, `0x3649F0 + statusIndex*4`, `0x364A38 + statusIndex*4` を見て、`$a3` より小さい場合に `$t5 = -1` となり、後続で `entry.offset24` を 0 に戻す。
  - これにより status table 側の容量/状態条件が request entry の DMA dest field を無効化することがある。
- `sub_0029C340` の queue commit:
  - `sub_0029C4C0` 後、`ReferSemaStatus(gp-0x7D94)` を読み、sema count `< max` のときだけ request queue を進める。
  - request entry `0x364A74 + gp-0x78D4 * 124` の `offset4` に `2`、`0x364A78 + gp-0x78D4 * 124` の `offset8` に `gp-0x78E8` 旧 seq を書く。
  - `gp-0x78E8` を modulo `0x8000` で進める。
  - `gp-0x78D4` request produce index を modulo `0x10` で進める。
  - `SignalSema(gp-0x7D94)` して request pump を起こす。
- request table producer の caller:
  - `sub_0027EBC0` 系は entry `$a2.offset10` が `4`, `8`, `10` などのときに `$t1 = 2` で `sub_0029C340` を呼ぶ。
  - `sub_0027F5BC` は `gp-0x7AA8` を 0 にしてから `sub_0029C340` へ tail jump する。`gp-0x7AA8` は `gp_watch` で `flag=1` だった場所であり、request 投入側の one-shot flag の候補である。
- `gp-0x78DC` については generated direct writer が `0x29DBF4` の clear だけという状態は変わっていない。`0x78DC` / `2FC794` を literal に書き込む generated code も host src 内にも見つかっていないため、RPC queue active path は generated direct set が無いまま active flag off で skip されている可能性がある。

## その33 sid 0x1010101 の IOP RPC bridge server registration 確認（2026-12-05 07:10 JST・main dump static scan）

- 使用スクリプト:
  - `python docs/ai/tmp/scan_iop_rpc_sid_layouts.py scratch/r024_main_no_diag_wall_1 scratch/iop_rpc_sid_layout_candidates_r024.txt`
  - `python docs/ai/tmp/inspect_iop_rpc_candidate.py scratch/r024_main_no_diag_wall_1/iop_ram.bin scratch/iop_rpc_sid_1010101_inspect_r024.txt`
  - `python docs/ai/tmp/scan_iop_refs_candidates.py scratch/r024_main_no_diag_wall_1/iop_ram.bin scratch/iop_rpc_sid_1010101_refs_r024.txt`
  - `python docs/ai/tmp/inspect_iop_ranges.py scratch/r024_main_no_diag_wall_1/iop_ram.bin 0x1ffe80 0x1fff00 0x00105880 0x00056d2c > scratch/iop_rpc_sid_1010101_queue_context_r024.txt`
- `IopRpcBridge::dispatchSifCmdImport` の case 17 は `sceSifRegisterRpc` 相当。`scratch/vendor/PS2Recomp/ps2xIOP/src/emulator/services/iop_rpc.cpp` では `$a4=serverData`, `$a5=sid`, `$a6=function`, `$a7=buffer`, stack args から callback / callbackBuffer / queue を取り、`m_servers[sid]` に登録し、`serverData + 0x20 = sid`, `serverData + 0x28 = function`, `serverData + 0x2C = buffer` を IOP RAM へ書く。
- host `IopEmulator` は library 名 `sifcmd` の import を `rpc.dispatchSifCmdImport(ordinal, cpu)` へ送る。つまり IOP 側 IRX が `sifcmd` import ordinal 17 を実行すると host bridge に RPC server が登録される。
- main dump `scratch/r024_main_no_diag_wall_1/iop_ram.bin` の scan で、sid `0x1010101` が bridge layout に合う 1 件の server registration として見つかった:
  - `server_data = 0x000BD214`
  - `server_data + 0x20 = 0x01010101`
  - `server_data + 0x28 = 0x00056734`
  - `server_data + 0x2C = 0x00098940`
- target function `0x00056734` は load log の loaded IRX id9 系統にある:
  - id9: `entry=0x571c8 base=0x52600 start=0`, exports 名なし。
  - したがって `0x1010101` の server registration は game-side custom IRX / id9 系統の candidate として強い。host core service route ではなく emulated IOP bridge server 側で説明できる。
- 同じ layout の validation candidate:
  - DBCMAN `0x80001300`: sid @`0x018E00`, server_data `0x018DE0`, function `0x017C88`, buffer `0x018F08`。
  - dynamic DBCMAN `0x8000131C`: sid @`0x018E48`, server_data `0x018E28`, function `0x017BCC`, buffer `0x018F98`。
  - LIBSD `0x80000701`: sid @`0x03CB00`, server_data `0x03CAE0`, function `0x03BA88`, buffer `0x03D130`。
  - MCSERV `0x80000400`: sid @`0x108DF8`, server_data `0x108DD8`, function `0x105924`, buffer `0x108990`。
- これにより `iop_state.txt` の `rpc_servers=7` の内訳として、少なくとも以下が bridge server 候補として裏付けられる:
  - target `0x1010101` -> function `0x00056734`, buffer `0x00098940`。
  - DBCMAN `0x80001300`。
  - dynamic DBCMAN `0x8000131C`。
  - LIBSD `0x80000701`。
  - MCSERV `0x80000400`。
- host `IopRpcBridge::hasServer(sid)` は `function != 0` を要求する。target candidate は `function = 0x00056734` を持つため、`hasRpcServer(0x1010101)` を成立させる registration 形状と一致する。EE dummy server data `0x1F10200` の `func = 0` とは別に、IOP RAM 側 registered server descriptor は non-zero function を保持している。
- target RPC handler candidate `0x00056734` の code 周辺、および別 handler candidate `0x00056D2C` の code にも `0x1010101` 相当の sid 組み立てが見える:
  - `0x00056E20: 0x3c020101` = `lui 0x101`
  - `0x00056E24: 0x34450101` = `ori 0x101`
  - これは id9 module 内の service RPC 処理が `0x1010101` を扱う可能性を補強する。
- target buffer `0x00098940` の先頭は `0x00000015`, `0x00002000`。IOP stack/queue 周辺 `0x001FFEC8`, `0x001FFEE4` でも `0x00098940` 参照が見える。server RPC buffer / queue 状態の candidate として保持する。
- 更新された remaining blocker:
  - `sid 0x1010101` の host RPC bridge server registration は、IOP RAM 配線・loaded IRX id9・non-zero function により「不在」ではなくなった。
  - 現行 wall の rpcNum `0x18` / request status `0x11` 経路が実際に id9 handler `0x00056734` へ dispatch されたかは、dump だけからは未確定。
  - `gp-0x78DC` active writer、`0x364510` writer、request table gate `0x3645BC` / `0x3645CF` の初期 set path は未確定のまま。

## その34 status table gate initial set path の静的確定（2026-12-05 08:34 JST）

- 追加の run / 実装変更なし。生成コードの静的確認のみで、その30 以降に残っていた `0x3645BC` / `0x3645CF` gate の non-zero initial set path を特定した。
- status table layout 再確認:
  - entry base: `0x3645D0`
  - entry stride: 20 bytes
  - loop index `s1 = 0..35` は status entry index。request producer 側 `statusIndex = 1..36` に対しては entry index = `statusIndex - 1`。
  - `BC` gate = entry `+0x00`。absolute form: `0x3645BC + statusIndex * 20`。
  - `C0` word = entry `+0x04`。absolute form: `0x3645C0 + statusIndex * 20`。
  - `C4` word = entry `+0x08`。absolute form: `0x3645C4 + statusIndex * 20`。
  - `CE` byte = entry `+0x12`。absolute form: `0x3645CE + statusIndex * 20`。
  - `CF` byte = entry `+0x13`。absolute form: `0x3645CF + statusIndex * 20`。
- gate set writer は `sub_0029D060_0x29d060` 内の jump-in entry `0x29D1F0` / `label_29d1f0` である。
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp:67448` に `g_ps2RecompiledFunctionTable[423034] = sub_0029D060_0x29d060; // 0x29d1f0` として登録済み。
  - `scratch/vendor/PS2Recomp/ps2xRuntime/src/runner/generated/ps2_recompiled_functions_part_014.cpp:104427` の `case 0x29d1f0u: goto label_29d1f0;` から activation path へ入る。
  - `label_29d1f0` の loop は `s1 = 0` から 36 まで status entry を舐め、`lb 0x13($v1)` こと `CF` が 0 の entry だけを書き換える。`CF` 非 0 の entry は skip する。
  - 該当 entry に対する書き込み:
    - `sb $a0, 0x00($a2)` で `BC` に引数 `$a0` を書く。generated line: `ps2_recompiled_functions_part_014.cpp:104935`。
    - `sw $a1, 0x00($v1)` で `C0` に引数 `$a1` を書く。generated line: `ps2_recompiled_functions_part_014.cpp:104938`。
    - `sw $zero, 0x00($v0)` で `C4` を 0 にする。generated line: `ps2_recompiled_functions_part_014.cpp:104944`。
    - `sb $zero, 0x00($v0)` で `CE` を 0 にする。generated line: `ps2_recompiled_functions_part_014.cpp:104968`。
    - `$a0 = 1` に更新後、`sb $a0, 0x00($v0)` で `CF` を 1 にする。generated line: `ps2_recompiled_functions_part_014.cpp:104983`。
  - 同じ activation path は `0x3652B0 + gp-0x78E0 * 124` の RPC consume entry へ `offset0 = 5`, `offset12 = s1`, `offset16 = low byte($a0)` を書き、`ReferSemaStatus(gp-0x7DA0)` 系の handshake へ進む。これは status activation 要求を RPC queue 側にも通知する candidate である。
- activation wrappers:
  - `sub_0027F3C0_0x27f3c0`: `daddu $a1,$a0,$zero` 後に delay slot で `addiu $a0,$zero,0x3` を立て `0x29D1F0` へ tail jump。つまり `$a0=3`, `$a1=caller arg` で BC=3 を立てる path。
  - `sub_0027F3D0_0x27f3d0`: `addiu $a0,$zero,0x1` / `daddu $a1,$zero,$zero` で `0x29D1F0` へ tail jump。つまり BC=1, C0=0 で status entry を活性化する path。
  - `sub_0027F570_0x27f570`: delay slot で `andi $a0,$a0,0xFF` だけを行い `0x29D1F0` へ tail jump。caller の `$a0` / `$a1` を activation mode / C0 値として使う path。
- request init 側の入口:
  - `sub_00123020_0x123020` の `0x1230EC` で `sub_0027F9B0_0x27f9b0` が呼ばれる。
  - `sub_0027F9B0_0x27f9b0` は `func_1201A0` 実行後、`gp-0x7AA0` が非 0 なら早期 return し、初回のみ `gp-0x7AA0=1`, `gp-0x7AA4=1` を立てて `sub_00280B80_0x280b80` と `sub_0027F1F0_0x27f1f0` を呼ぶ。
  - `sub_0027F1F0_0x27f1f0` は `gp-0x7AB8` に `func_11F210(0x3C,0x20)` で 14 件分の領域を確保し、`sub_0027F3D0` を 14 回呼ぶ。したがって request init 初回に BC=1 activation path が実行される candidate が確定的になった。
  - `sub_00280B80_0x280b80` は `sub_0027F3C0` / `sub_0027F570` を呼ぶ経路を持ち、mode 2 / mode 3 系の status activation candidate を供給する。
- clear/reset 側との関係:
  - `sub_0029D060_0x29d060` の通常入口 (`0x29D060`) は statusIndex を 1 件指定して `BC` / `C0` / `C4` / `CE` / `CF` を 0 にクリアし、RPC queue へ command `6` 相当の cancel を投入する。
  - `sub_0029D1F0` 相当の activation loop は `CF` が 0 の entry のみを `BC` / `CF` 非 0 へ戻す。よって gate は「clear 側」と「activation 側」の両方を持ち、activation 側が request producer が必要とする non-zero 条件を満たす。
- dump 側の整合:
  - `scratch/status_gate_fields_r024.txt` では `idx=00 base=0x3645BC` の `bc=00`, `cf=00` だが、`idx=01 base=0x3645D0` 以降は `bc=01|02|03`, `cf=01` になっている。
  - request producer は `0x3645BC + statusIndex * 20` を使うため、`statusIndex=1` の gate base は `0x3645D0`、すなわち dump の `idx=01` に対応する。dump 上の statusIndex 1 以降 gate non-zero は `0x29D1F0` activation path が実際に non-zero gate を立てる設計と矛盾しない。
- 更新された判定:
  - `request table gate 0x3645BC` / `0x3645CF` の初期 set path は未確定ではなくなった。status table 活性 path `0x29D1F0` があり、request init `0x1230EC` から到達する wrapper 群が確認できた。
  - ただし現行 wall で request producer `sub_0029C340_0x29c340` が実際にどの `statusIndex` で gate を通過し、どの request entry として消費されたかまでの runtime mapping は未確定。dump 上の status table 値と request produce/consume index の対応づけが要る。
- `gp-0x78DC` active writer は generated direct writer として `0x29DBF4` の clear (`sw $zero, -0x78DC($gp)`) しか見えない状態は変わっていない。host `Kernel/Syscalls/RPC.cpp` には host 変数 `g_rpc_active_queue` の管理があるが、guest RAM の `gp-0x78DC` へ直接 1 を立てる host writer は未確認。
- `0x364510` writer は生成コード上で `ps2_recompiled_functions_part_014.cpp:107627` の read しか見えておらず、direct writer は未確定のまま。status helper が `0x364510` 非 0 時に `GetOtherData(0x364520, gp-0x78CC, 0x364490, 132)` 経路へ入る条件は確定しているが、flag 生成主体は library / computed path / host RPC state 側候補として残る。
- `rpcNum 0x18` / request status `0x11` から IOP handler `0x00056734` への dispatch 接続は、status gate 初期 set path の確定後も runtime evidence 未確定。

## その35 通信完了条件静的解析（2026-12-05 12:03 JST・gp-0x78DC / 0x364510 / dispatch 接続の確定と wall 性格修正）

- リモートタスク `docs/ai/tasks/2026-12-05-hokuto-comm-analysis-handover.md` §35 分（実施内容1〜3）の実施記録。静的解析のみ：新規 run / build / dump は行っていない。既存 `scratch/r018_stall_dump_main_fullenv_2165f0`（= `apply_2165f0_fullenv_run` 終端 wall・vblank=166348・pc=0x1e1a70・dma/gif=53310）、`scratch/r024_main_no_diag_wall_1`（退行 run `apply_1e1a70_fullenv_run` 終端・vblank=12430・pc=0x28a1b4・dma/gif=6324）、`scratch/status_gate_fields_r024.txt` を再利用した（同じ status/gate fields の再取得はしない）。
- 引き継ぎの「確定事項（§34 以降・主タスクファイル未記録）」（リモートタスクファイル §引き継ぎ時点の確定事項）は本節の前提として取り込む。再調査はしていない。取り込む項目：gp-0x78CC writer=sub_0029B640（0x29B724 set / 0x29B698 clear）、RPC consume command writer 群（7=sub_0029CE70 / 2=sub_0029D6A0 / 3=sub_0029D590 / 0x16=sub_0029C060 / 0x17=sub_0029BF40 / 0x18=sub_0029BE20）、request status 0x11 writer=sub_0029C4C0、status helper sub_0029D9B0 の分岐、host stub 対応表（sub_00106388=GetOtherData / sub_00106A30=CheckStatRpc / sub_00106A70=SetRpcQueue / sub_00106B08=RegisterRpc / sub_00106BD8=RemoveRpc / sub_00106C70=RemoveRpcQueue / sub_00106650=BindRpc）、RPC client 初期化経路（sub_0027EF40 を 0x27F9F8 から呼ぶ）、sub_0029B0D0 lookup helper。
- RPC consume table base `0x3652B0`・stride 124・write cursor gp-0x78E0・read cursor gp-0x78E4。request table base `0x364A70 + gp-0x78D4 * 124`。

### 35-1 gp-0x78DC active writer：setter 不在。active path は現ビルドではデッドコード

- generated コードの網羅検索（gp 相対 decimal offset 4294936356、絶対 0x2FC794、コメント `78DC`、FAST_WRITE32 形）：直接アクセスは 2 箇所のみ。
  - read: `0x29DB1C`（`lw $v1, -0x78DC($gp)`・sub_0029DAF0 の active 分岐判定。part_014.cpp:108021）
  - clear: `0x29DBF4`（`sw $zero, -0x78DC($gp)`。part_014.cpp:108257）
  - **non-zero を立てる writer は存在しない**。
- active table `0x365230`：generated 側への書き込みなし（sub_0029DAF0 が read のみ）。r018 / r024 dump とも全ゼロ。
- handshake sema `gp-0x7D9C`(id11) / `gp-0x7D7C`(id8)：全 part 検索で参照は sub_0029B640 の作成・保存（0x29b86c-0x29b9a8）と active path の signal load（0x29dbfc / 0x29dc0c）のみ。generated 側に **WaitSema なし** → EE 側 waiter 不在（wall 時点の scheduler dump でも sema8 waiters=0・sema11 waiters=0）。part_006 の `lwc1 $f0, -0x7D9C($v1)`（0x1c2b68）は $v1 基準の float load で無関係。
- active path（0x29DB2C-0x29DC0C）の構造：sceSifCallRpc 呼び出し（0x29dbd0 `jal func_106830`）→ gp-78DC clear（0x29dbf4）→ entry+4 書き込み（0x29dc04 delay slot）→ SignalSema(gp-7D9C)（0x29dc00 `jal func_102780`=syscall 0x42）→ SignalSema(gp-7D7C)（0x29dc08-0x29dc0c）。ただし gp-78DC が 1 になることが無く、この path は実行されない。
- host `g_rpc_active_queue`（Kernel/Syscalls/RPC.cpp:310/923-974）との関係：**無関係**。これは host 内部の `t_SifRpcDataQueue` チェーン先頭（SifSetRpcQueue / SifRemoveRpcQueue で管理）であり、EE RPC server thread（sub_00111EC0・sid 0x80000400）が登録する queue は 0x35FC0 のみ。host は gp-0x78DC に書き込まない。
- host 側 guest RAM 書き込み経路を照合（SifCallRpc/SifBindRpc は client/server descriptor、GetOtherData は 0x364490、SetDma は DMA descriptor の dest — 観測 dest は 0x10A000/0x12A000/0x15A000/0x182000 等の framebuffer 領域）：いずれも 0x2FC794 に書き込まない。IOP→EE DMA でも 0x2FC794 を target とする descriptor の証拠なし。
- ELF 静的初期値 0（0x2FC794 は .bss・filesz 0x2FC380 終端）。r018 / r024 dump とも gp-78DC=0。
- **結論**：現ビルドで gp-0x78DC に 1 を立てる主体は存在しない。sub_0029DAF0 の active 入口 path は到達不能なデッドコード。RPC 完了は consume path でのみ進行し、consume path は gp-0x7D9C/gp-0x7D7C を signal しない（両 sema は EE 側 waiter 不在のまま）。§29 の仮説と整合。「active path 完了待ち」型の完了条件は存在しない。

### 35-2 0x364510 writer：host sceSifGetOtherData の IOP→EE コピー。最終 writer は IOP 側 producer

- generated EE コード：read のみ `ps2_recompiled_functions_part_014.cpp:107627`（0x29d9fc・status helper sub_0029D9B0）。direct write なし（offset 0x4510 の sw、FAST_WRITE32(0x364510)、絶対参照いずれも不在）。
- writer = host `sceSifGetOtherData`（Kernel/Stubs/SIF.cpp:383）：IOP source → EE destination へ `size` bytes コピー。status helper の呼び出し引数は dest=0x364490・size=132 → コピー範囲 0x364490..0x364513、**0x364510 = source offset 0x80**。
- source = `gp-0x78CC` = 0x1C7F40（r018 dump）。0x1C7F40 < 0x200000 = IOP RAM（dump `iop_ram_readable_end=0x200000`・host readIopMemory は isMemoryRange（iop_emulator.cpp:983）で判定）→ 有効な IOP アドレス。
- **最終 writer**：IOP 0x1C7F40+0x80 の status buffer を埋める IOP 側 producer（RPC handler 0x00056734 / id9 の背後にあるゲームの IOP モジュール）。EE 側は GetOtherData 経由で受動的に受け取るのみ。
- 初期値 0（0x364510 は .bss）。r018 / r024 dump とも 0x364510=0 → 最終コピー時の IOP source[0x80] は 0 だった。
- flag 分岐と GetOtherData 経路の関係（**§28 の記述を精密化**）：
  - status helper sub_0029D9B0（偶数 parity + SifCheckStatRpc(0x364520)==0 の反復）:
    - `0x364510 != 0` → GetOtherData のみ。
    - `0x364510 == 0` → 先に memcpy(0x364540←0x364490, 132) + 36 entry gate clear loop（entry+0x12/CE は statusData[i]==1、entry+0x11 は statusData[0x40+i]∈{1,2}）→ **fall through で GetOtherData へ**（0x29da74 nop → 0x29da78）。
  - つまり **GetOtherData は両分岐とも呼ばれる**。0x364510 が選ぶのは local data 再処理（0x364540 コピー + gate clear）の有無のみ。§28 の「非 0 → GetOtherData 経路、0 → copy 経路」は「0 → copy 経路 + GetOtherData」と理解する。
  - 末尾：PollSema(gp-0x7D8C)/(gp-0x7D84) ハンドシェークが request pump の DMA ハンドシェーク（gp-7D84 先行 signal / gp-7D88 wait・§31）に接続。

### 35-3 RPC consume 0x18 / request 0x11 と IOP handler 0x00056734 の dispatch 接続：同一値チェーン確定

- `func_106830` = `ps2_syscalls::sceSifCallRpc` 直呼び stub（part_000.cpp:25700-25706）。両 RPC pump がこれを呼ぶ。
- **consume path**（sub_0029DAF0・0x29DCA4-0x29DCD8）：`lw $a1, 0x0($s0)`（rpcNum = consume entry offset0 = command）→ `lui/addiu $a0` で client=0x3873C0 構成 → `jal func_106830`（sceSifCallRpc(client=0x3873C0, rpcNum=command, mode=0, send=0x367360, sendSize=[0x3673B4]+s1, recv=0x367340, recvSize=0x14, endFunc=0)）→ recv コピー（entry+0x60←0x367340）。
- **request pump RPC 尾部**（sub_0029D7D0・0x29d8b0-0x29d988）：entry+0x74 レスポンス参数処理（0x3673B8 scratch・0x3673B4 へ size 保存）→ WaitSema(gp-0x7D80)（0x29d8f4 `jal func_1027A0`=syscall 0x44）→ memcpy(0x367360←entry+0xC, 0x54)（0x29d908）→ `jal func_106830`（0x29d950・rpcNum=entry+0=0x11・sendSize=[0x3673B4]+0x58）→ memcpy(entry+0x60←0x367340, 0x14)（0x29d964）→ SignalSema(gp-0x7D80)（0x29d96c `jal func_102780`=syscall 0x42）→ **`sw $a0=1, 0x4($s0)` 消費マーク（0x29d97c）** → gp-78D8+1 mod 16（0x29d980-0x29d988）。RPC 尾部是无条件収束（status 0x11/0x1D は DMA+handler 後、その他 status は直接 0x29d8b4 へ、両方 0x29d950 の sceSifCallRpc へ）。
- host チェーン：SifCallRpc（RPC.cpp:414）が `$a1`(reg5) を rpcNum として読む → `RpcRequest.function = rpcNum` → IopRpcBridge::handleRpc（iop_rpc.cpp:293）が `m_servers[sid=0x1010101]` を引き → `executeGuestFunction(0x00056734, request.function, server.buffer=0x98940, sendSize, 0, gp)`（iop_rpc.cpp:312）→ `callFunction(address, a0..a3, gp)`（iop_emulator.cpp:515-523）が rpcNum を **IOP handler 0x00056734 の第 1 引数（$a0）** として渡す。
- **引き継ぎの重要な未確定点を解消：consume command 0x18 と host `RpcRequest.function = rpcNum = 0x18` は同一値**。generated 側の queue command フィールド（offset0）は rpcNum として直接使用されており、ゲーム側 queue 値だけではない。IOP handler は 0x18（consume）/ 0x11（request）を自己的呼び出し引数として受け取る。
- runtime evidence（r018 wall）：request entry 16 件すべて offset4=1（消費マークは RPC 尾部之后に書かれる）→ 全 request が rpcNum 0x11 で 0x00056734 への RPC dispatch を完了。RPC consume queue は drained（produce=consume=gp-78E0/78E4=0x31=49）。最後の RPC = command 0x1A（consume idx48・seq 1264）で client->command=0x1A と server rpc_number=0x1A が一致。
- request producer mapping（§34 の残課題「runtime mapping」）：request entry offsetC = statusIndex-1。消費済み 16 entry は **statusIndex {1, 5, 9, 11}** 由来（handler 0x27EA00 = si9/11・bc=02、0x27F5D0 = si1/5・bc=03）。gate 値は §34 の activation 設計と整合（idx01-08+13 bc=03、idx09-12 bc=02、idx14-27 bc=01=sub_0027F1F0 の14回、idx28-36 ゼロ）。
  - 対照：r024 wall（退行 run）は si14→idx0（BC=1）、si13→idx1（BC=3/C0=2）。run が違っても mapping 規則（offsetC=si-1）は同一。

### wall 性格の修正：通信完了待ちではなく main thread 死亡（jump-in 欠落）

- 引き継ぎ「現在地」の「デモ再生後に通信処理の完了待ちで停止する」という性格付けは成立しない。r018 wall の証拠：
  - `[guest-branch:missing-target] kind=IndirectCall op=JALR source=0x1d5754 target=0x1e1a70`（apply_2165f0_fullenv_run.log:9386）。
  - `[EeScheduler:missing-target] thread=1 entry=0x100008 pc=0x1e1a70` + `[guest-branch:missing-target] kind=DirectJump op=EE scheduler source=0x1e1a70 target=0x1e1a70`（self-jump）。
  - vblank=98500 以降 r011 state hash の ram/ctx が凍結（EE 実行停止）。vblank カウンタは 166348 まで進む（IOP 側）→ R013 stall detector 発火。
- 機構（EeScheduler.cpp:605-741）：`!hasFunction(pc)` かつ pending invocation 無し → `reportMissingFunction` → **`makeDormant(*running)` = thread 殺伤** → `m_currentThreadId=0`。thread 1（main・prio 0/1）が殺伤 → runnable thread 無 → `run()` return → "Game thread returned. PC=0x1e1a70" → EE 凍結。
- **thread 1 の状態 = DORMANT（status=5・wait=0(id=0)）** — READY でも WAIT でもない（EeThreadStatus: Running=0/Ready=1/Waiting=2/WaitingSuspended=3/Suspended=4/Dormant=5・ee_scheduler.h:26-34。wait=2=Semaphore）。thread 2/3/4 は空 sema sema4/9/10 への Waiting（status=2・count=0・waiters=1）。通信系 thread はすべて正しく idle（queue drained）。「通信完了待ち」型の停止は存在しない。
- 呼び出し文脈：0x1d5754 は block `0x1d5720-0x1d5770` 内（part_007.cpp:22455）。`lw $v1,-0x7BA4($gp)` → `[v1+0xC4]` 非ゼロゲート → `jalr $a0`（$a0=0x1e1a70）。trace に record manager 系統（0x1ce6d0 等）が載る。
- 0x1e1a70 本体：word=0x3e00008=`jr $ra`（return stub）、後続 nop（0x1e1a74-7c）、実関数 prologue は 0x1e1a80（`addiu $sp,-0x30` / `jal func_11F210`）。元のゲームではこの呼び出しは**即座に戻る no-op**。
- **これは退行歴のある既知候補**：`docs/ai/reference/r004-jump-in-gap-loop.md` 候補表 + known-issue `KI-20261204-25-jumpin-1e1a70-regression.md` — 単点適用（`apply_1e1a70_build`）→ 検証 run `apply_1e1a70_fullenv_run` が**退行**（state は vblank>12400 で分岐・terminal `pc=0x28a1b4 vblank=12430 dma/gif=6324` = r024 dump）→ **取り消し済み**（`revert_1e1a70_build`）。**再投入禁止**。次の main jump-in 投入は 0x28a1b4 分類完了まで保留 → 分類は完了済み（`docs/ai/decisions/2026-12-04-main-1e1a70-revert-stoppoint-28a1b4-classification.md`：semaphore wait 系で jump-in ではない。次は sema4/10 signal 経路 + pump/record manager lifecycle 診断）。
- 退行原因候補（KI-20261204-25）：scheduler 優先度反転 — terminal で main thread1 `status=0`（Running・prio 0/1）、thread3（RPC pump）`status=1`（Ready・prio 4/4）。`EeScheduler::hasReadyAtOrAbovePriority()` は `m_readyQueues[0..currentPriority]` を見るため、priority 4 の Ready thread は currentPriority=1 の main に preempt されない。stub を登録すると main が走り続け thread3 が Ready 状態でstarve する可能性がある。
- 現行 build 状態：0x1e1a70 未登録 → wall は vblank=166348 / pc=0x1e1a70（main thread Dormant）のまま。r024 dump の所在 = 退行 run 側の止点（vblank=12430・pc=0x28a1b4・dma/gif=6324・elapsed 2821s・stall_samples=60/sample_ticks=300）。§28〜§34 が用いた gate fields（status_gate_fields_r024.txt）はここ由来。構造は r018 と一致（gate は init 時点で確定・両 run 同一）。

### 副次発見：host RPC 固定プールがゲーム arena と重複（descriptor 上書き）

- host 固定プール（State.h:245-260）：packet `0x1F00000`（64KB）/ server `0x1F10000`（64KB・stride 0x80・512 slot）/ TLS `0x1F20000`（64KB）/ bootmode `0x1F30000`（4KB）— いずれもゲーム arena `[0x8CB140, 0x1FCB140)` 内（gp_watch: allocator 3088d0/d4/d8=0x8cb140/0x1fcb140/0x1700000）。
- r018 wall：server descriptor 0x1F10200（slot 4・client->server）の sid/func/buf/cfunc/cbuf/size2 がゲームデータで上書き済み（sid=0x3B01120A・func=0x47044009・buf=0xBBB15F05・cfunc=0x000101FF・cbuf=0x9BAAABB1・size2=0x18888887）。一方 host 書き込みフィールド（size=0x58・client=0x3873C0・rpc_number=0x1A）は無傷（host が毎 SifCallRpc で書き直すため）。r024 wall では同一 descriptor が無傷（sid=0x01010101・func=0）→ 上書きはゲーム実行中に発生（ゲーム側 allocator が 0x1F10200 を自身の領域として割り当てて書き込み）。
- dispatch への影響：**なし**。SifCallRpc/handleRpc は host 側 `g_rpc_clients`/`g_rpc_servers` と IOP bridge の `m_servers[sid]`（sid=0x1010101・function=0x00056734）を使い、guest descriptor の sid/func は参照しない。かつ `serverDispatchPolicy=Suppress`（bridge処理済み）により不正な func の EE 側 dispatch も防がれる。
- ただし packet/TLS/bootmode プールも同様に arena 内 → 潜在的上書きリスク。known-issue `KI-20261205-32-rpc-fixed-pools-overlap-game-arena.md` に記録。数値・プールレイアウトの変更は行わない（実装変更は別タスク要）。

### 本節の結論 / 変更なし項目 / 変更案

- 結論：35-1（setter 不在・active path デッドコード）、35-2（writer=host GetOtherData の IOP→EE コピー・最終 writer は IOP 側 producer・flag は local 再処理のみ選択）、35-3（0x18/0x11 = rpcNum = IOP handler 0x00056734 の第 1 引数・dispatch 接続確定・mapping si{1,5,9,11}）— すべて静的に確定。wall は通信待ちではなく main thread 死亡による jump-in 欠落（既知候補・退行歴あり・再投入禁止）。
- 実装変更なし（§35 分は静的解析のみ）。記録：§35（本節）、Status/Next Action、current-task.tsv（task_manager 経由）、known-issue KI-20261205-32。
- 変更案（実施は別タスク。本タスクでは実施しない）：
  1. wall 解決：0x1e1a70 の再投入は禁止（KI-20261204-25）。0x28a1b4 分類決定（decision 2026-12-04）に従い sema4/10 signal 経路 + pump/record manager lifecycle 診断へ移行。その前に scheduler 優先度反転候補（hasReadyAtOrAbovePriority の [0..currentPriority] 範囲）の有無を確認する。
  2. プール重複：host RPC 固定プール（0x1F00000-0x1F31000）をゲーム arena 外へ移すか host heap 側で予約する — レイアウト変更は別検証要（KI-20261205-32）。
