# リモートタスク: review 系統の閉鎖記録とメイン側クラッシュ調査への採取移植

**Status**: 進行中
ps_v3_pure_speed_control_1 remote build/run 投入済み。perf窓比較設計済み)
**Next Action**: 項目6: main_capture_fullenv_14_run 実行中（0x1e1bc0 検証）terminal待ち。run14 terminal後 state/wall/dump比較、0x1e1bc0判定。その15 minimal_test_2 clean terminal/state/perf判定完了。その16 AGENTSポインタ重複整理実施中。その9 host FPS A/Bは main runner idle後。最終報告2本はその16/main結果後。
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
