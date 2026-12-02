# R004 jump-in 欠落解決の標準手順（採取→列挙→単点適用→検証サイクル）

作成: 2026-12-03（ユーザー指示により標準手順として固定）。対象: dispatch テーブルの jump-in 欠落系統。項目6 のような「待ち」の特定ではなく、未登録 jump-in 先の系統問題として扱う。

## 標準手順

1. **止点の分類**: 採取ダンプ（2回取り・`tools/analysis/r004/r013_diff_dumps.py` で diff し決定性を確認）とランタイム `[guest-branch:missing-target]` ログから、止点を「未登録 target への self-jump spin」「semaphore 等での wait」「ループ」に先に分類する。分類前は修正を開始しない。
2. **候補の列挙**: 未登録 target の場合、その target を含む生成関数の範囲と register table を突き合わせ、範囲内でテーブル行の無い jump-in 先を静的に列挙する。列挙スクリプト: `tools/analysis/r004/jumpin_gap_enum.py <func>`（出力 `scratch/jumpin_gaps_<func>.txt`）。各候補に根拠を付ける: runtime 証拠（missing-target ログ・candidate ファイルの `confirmed_by_runtime_target`）→ 生成 part 内の参照（refs 値は同一 part のアドレスコメントも含むため相対比較にのみ使う）→ 隣接登録行の存在。優先順位は runtime 証拠 > refs 多数 > 隣接。同型 stub 関数へも広げてよい。
3. **適用と検証の単位（単点サイクル）**: 列挙はまとめてよいが、テーブル追加は常に 1 件ずつ。「1 件追加（`tools/r004/pipeline/r004_apply_dispatch_entries_v2.py` 経由・候補ファイルは 1 件）→ 増分ビルド（`pwsh -NoProfile -File tools/analysis/r004/ninja_main_dev_noltcg.ps1 -Mode build`・出力 exe は `scratch/build/PS2Recomp_main_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe`）→ 採取 run（full env）で検証」を繰り返す。**ビルドは audit PASS 確認後**に開始する。経路は通常ビルド（`background_build.ps1`・Strata を生かしたまま）で回す。ヘビー経路（`background_build_heavy.ps1`）はフル／クリーンビルドとビルド時間計測 purpose のときだけ（基準: `AGENTS.md` §「ビルド実行経路の使い分け」、`docs/ai/decisions/2026-12-03-build-route-heavy-vs-normal.md`）。**`cmake --build scratch/build/PS2Recomp`（VS/MSBuild ツリー）はサイクルで使わない**（unity でないため generated 大量再コンパイル・exe も run が使わない場所・2026-12-03 実測で 80 秒経っても running）。検証観測: 終端が動いたか・ダンプ/状態が DETERMINISTIC か・前進（dma/vblank/到達 pc）があったか。**前進判定に stall vblank を単独の基準にしない**（2026-12-03 実測: 0x1fd3f0 適用で stall vblank 132800→130100 と減少したが、dma 16744→16749 増・`frame.png` のゲームタイマー 73→72 と表示は進行）。判定は (1) `dma`/`gif` 増加 (2) `frame.png` のタイマーとキャラクター位置 (3) 前回 run との state-hash 分岐点 (4) 未登録 target が resolve された自己 jump ではなくなったか の併用。state-hash の分岐点は各適用について **vblank 30900 付近**で観測されている（遅い領域の block 登録でも effect が 30900 from 出る。run1/run2 間は 30800）。到達点が後退した場合はその 1 件を取り消し「棄却」と理由を本ファイルの候補表へ記録して次へ進む。**機械的な一括再生成・一括登録は禁止**（review 系統で fall-through の実行意味が変わり退行した実績: `docs/ai/decisions/2026-12-02-review-line-closure.md`）。
4. **実行環境の固定**: 到達点の比較に使う run は candidate runner 正典 env 5 変数（`PS2X_CALLBACK_STACK_DIAG=1`・`PS2X_R004_DIAG_STOP=1`・`PS2X_STATE_HASH=100`・`PS2X_GUEST_HEAP_GUARD=0`・`PS2X_SCHED_DETERMINISTIC=1`）を必ず揃える。env の異なる run の結果を到達点比較に使わない。ベースライン再現（full env）が済むまで「真の止点」は確定扱いにしない。採取 run（DIAG_STOP なし）は `tools/analysis/r004/main_run_capture_fullenv.ps1`（5 変数のうち DIAG_STOP を抜いた form・`-DumpDir` 可）。**run 起動運用**: 1 ジョブ 1 slug（同じ slug の再 start はログ上書きと watch `state=lost` を招く・`docs/ai/known-issues/KI-20261203-19-runner-start-before-link-completion-crash.md`）。ビルドの `exit:0` と exe の更新日時/サイズを確認してから runner を起動し、local `ps2EntryRunner.exe` は同時に 1 本だけ。
5. **許可範囲**: jump-in 登録の系統のテーブル行追加は本タスク範囲内で 1 件ごとのユーザー判断を不要。それ以外（wait の機構・IOP 側・入力・FPS 変更など）は従来通り単点変更案として報告に含めユーザー判断を仰ぐ。

## 対象領域の事実（実測で確定）

- stub 領域 `sub_001FAFF0_0x1faff0` = 0x1faff0-0x200220（part_008・指令 5123 件・nop 列と末尾 `jr $ra`）。jump-in switch は存在し（`case 0x1fb4f0u: goto label_1fb4f0;` / `case 0x1fb5f0u: goto label_1fb5f0;` の 2 件のみ）、nop 列側のアドレス（0x1fb510・0x1fe6c0 など）は case/label 欠落。テーブル行が無い jump-in 先 4138 件（一覧 `scratch/jumpin_gaps_sub_001faff0.txt`）。
- **同一 thunk 群（実測・優先順位の材料）**: part_008 に `// 0x<addr>: 0x80834d0  j func_20D340` の同一命令が 8 箇所（0x1fa950・0x1fac00・0x1fad40・0x1faf10・0x1fb090・0x1fb290・0x1fb510・0x1fb770）。0x1fb510 / 0x1fb290 適用後の登録状況: registered=True は 0x1fa950・0x1fac00・0x1faf10・0x1fb510・0x1fb770・0x1fb290、**未登録は 0x1fad40・0x1fb090**。runtime が順に unresolved にする先はこの群の内側であり、次候補の絞り込みは 4138 件の全列挙ではなくこの thunk 群と missing-target ログから行う。
- 領域内の runtime 観測 wall 群: 0x1fc4c0（旧終端・登録済み）、0x1fe6c0（partial env の wall・2026-12-03）、0x1fe6d0（登録済み・0x1fe6c0 の +0x10 隣接）、0x1ff5a0・0x1ff990・0x1ffb70（remote triage 期・登録済み）、**0x1fb510（full env の wall・vblank 30700・未適用）**、0x1fb5f0（登録済み）。
- 登録済み候補は全て `g_ps2RecompiledFunctionTable[<idx>] = sub_001FAFF0_0x1faff0; // 0x<addr>` 形式（REGISTER_BLOCK_ENTRY）。この 1 件追加方式は 0x1fc4c0 系統で前進実績あり。
- 採取 A/B（partial env・2026-12-03）: 止点 0x1fe6c0 は両 run で完全一致（ra=0x280dd4・dma=7150 で凍結・ee_context/gp_watch sha256 一致）。止点前の thread interleave は partial env では揺れる（tick_ring 相位差）→ 到達点比較には full env 必須。
- **DIAG_STOP なしの採取 run の終端（2026-12-03・`scratch/main_capture_fullenv_1_run.log`・`scratch/r013_stall_dump_main_fullenv`）**: `reason=stall`・**vblank=125100**・`pc=0x1fb510 ra=0x280dd4`・`dma=16711 gif=16711 gs_write=0 vif_write=0`・elapsed 2448.91 秒。 scheduler: thread1 status=5（pc=0x1fb510）、thread2-4 は semaphore 4/9/10 で wait。→ 0x1fb510 の self-jump spin は full env では 30700 以降も繰り返され、DIAG_STOP あり run は最初の停滞検出（30700）で終了し、DIAG_STOP なし run は装置の停滞条件（125100）まで進む。到達点比較では「どの終端を見るか」を run 形式で揃えること。
- **frame.png 実測（同一ダンプ・10 点揃う）**: meta `frame=1 frame_size=640x512`・`frame.png` 531,047 bytes。開鍵でき、内容は実際の表示画面（対戦シーン: GUARD/BOOST・AURA バー、タイマー 73、拳王と闘神、観客列）と一致。取得経路は §採取ダンプ標準構成 の CPU バッファ経路（`UploadFrame` の `s_uploadBuffer` → `ExportImage`）で、GS 提示内容そのものであることを確認。
- **診断上の注意（同一ダンプで確認）**: meta は `gs_write=0 vif_write=0` だが frame.png は実際の対戦画面を映している。→ `gs_write` / `vif_write` カウンタは host 提示に至る書換経路を捕捉していない（FPS 律速解析でこの値だけを根拠にしない）。状态記録: `docs/ai/known-issues/KI-20261128-17-r004-title-low-fps-input-unconfirmed.md`。
- **env ゲート軸の実測（2026-12-03・`scratch/main_baseline_run_1.log`・elapsed 35分31秒・exit:0）**: 正典 env 5 変数（DIAG_STOP 込み）の full env run の終端は **vblank=30700・target 0x1fb510**（`IndirectCall JALR source=0x280dcc target=0x1fb510` → `DirectJump source=0x1fb510 target=0x1fb510` の self-jump spin・ra=0x280dd4・`Game thread returned. PC=0x1fb510`）。ログの `missing-target` は 3 行のみで全て 0x1fb510 系統、**0x1fe6c0 は unresolved target として 1 回も出ない**。→ full env の真の wall は 0x1fb510@30700（diag128 のベースライン再現）。0x1fe6c0 は partial env 固有の止点で、到達点比較に使わない。終端の heap 余裕（`[r010:heap-callback-summary]`）: heapEnd=0x1fcb180・heapLimit=0x2000000・callbackTop=0x1fd8000・minGap=0x10e80・worstGap=0xce80・allocCount=3・**allocFailCount=0**・guardHits=0 → 終端は heap 不足ではない。
- **単点連鎖の実測コストと形（2026-12-03・run2..run7）**: 各 run の unresolved target は **1 住所のみ**（self-jump を除く）で、1 件登録すると次の run で別の 1 住所が現れる連鎖。連鎖: 0x1fb510 → 0x1fb290（site 0x280dcc）→ 0x1fb180（site 0x280f30）→ 0x1fd3f0 → 0x1fcee0 → 0x1fe7f0 → 0x1fd820（いずれも site 0x280dcc）。**0x1fd3f0 以降の 4 件は全て `jr $ra` の return stub**。進行メトリクスの推移: dma/gif 16711 → 16732 → 16743 → 16744 → 16749 → 16779 → **16896（+117・最大）**、frame.png のゲームタイマー 73 → 73 → 72 → 72（animation 状態は進行）。**1 cycle ≒ 増分ビルド 1分8秒〜1分20秒 ＋ 採取 run 30分39秒〜34分**。
- **連鎖残りの静的見積り（2026-12-03・`tools/analysis/r004/jumpin_return_stub_count.py`）**: 対象領域 `0x1faff0-0x200220` に `jr $ra` の return stub が **180 件**あり、register table への登録済みは **26 件**、**未登録 154 件**。runtime 連鎖は 0x280dcc 経由でこの stub 群を順に突いているため、単点継続は最悪 150 件級（1 件 ≈ 32 分）になる。選択肢は (A) 単点継続 (B) stub 群の一括登録（生成 switch への大量 case 追加＝fall-through 退行リスク・現行規則では一括生成/一括登録禁止） (C) dispatch 側で「target の先頭命令が `jr $ra` かつ登録済み function の範囲内なら return として扱う」規則を実装（生成物を変えない・実行時判定）。(C) は実行機構の変更なのでユーザー判断事項。

## 採取ダンプ標準構成（frame.png 含む・2026-12-03 指示で固定）

ダンプ一式 = meta.txt・ee_context.txt・scheduler.txt・gs_registers.txt・gp_watch.txt・iop_state.txt・iop_ram.bin・rdram.bin・tick_ring.txt・**frame.png**。

- **frame.png の取得元（採用経路）**: ホスト提示経路そのもの。`ps2_runtime.cpp` の `UploadFrame` は `rt->gs().latchHostPresentationFrame()` → `copyLatchedHostPresentationFrame()` → `s_scratch` → `s_uploadBuffer`（RGBA8・FB_WIDTH×FB_HEIGHT）へコピーして `UpdateTexture(tex, ...)` で raylib へ提示する。その `s_uploadBuffer` と同一内容を、アップロード成功時にファイルスコープ static（`s_r013LastFrame`/`W`/`H`）へコピーし、ダンプ時に raylib `ExportImage`（`PIXELFORMAT_UNCOMPRESSED_R8G8B8A8`）で `frame.png` として書き出す。GS backend 出力バッファからの直接取得ではなく、**提示済み内容の CPU バッファ経路**を正典とする。
- **env ゲート**: スナップショットは `PS2X_R013_STALL_DUMP` または `PS2X_R013_TARGET_VBLANK` が有効な run だけで発生（static const env 判定）。装置無効な通常 run の挙動・コストに影響なし。
- **注意点**: `PS2X_R013_MINIMAL_PRESENT=1`（fast-forward）はアップロード自体をスキップするため、frame.png は直前に実際に提示されたフレームの内容になる（提示 0 回の run では frame.png が出ず meta の `frame=0` になる）。
- meta.txt に `frame=<0|1> frame_size=<W>x<H>` 行を追加。

## 候補状態表（jump-in 系統）

| 住所 | 状態 | 根拠 | 適用後終端 |
|---|---|---|---|
| 0x1fb510 | 適用済み（単点・case+label+table 1 行）・**前進確認済み** | full env wall の runtime 証拠（`main_baseline_run_1` vblank30700 / `main_capture_fullenv_1` vblank125100）。apply 実測: `APPLIED: 2 generated edits, 1 register lines` → `case 0x1fb510u: goto label_1fb510;`（part_008 L61009）・`label_1fb510:`（L63726）・table `[257346]`。audit PASS | `main_capture_fullenv_2`: 止点 **0x1fb290** へ移動・vblank=108300・dma 16711→16732・state-hash は vblank30800 から分岐（100..30700 は一致）・frame.png 516,935 bytes（表示も進行） |
| 0x1fb290 | 適用済み（単点・case+label+table 1 行）・**前進確認済み** | `main_capture_fullenv_2` の missing-target（`JALR source=0x280dcc target=0x1fb290` 3 行）。apply 実測: `case 0x1fb290u: goto label_1fb290;`（L61009）・`label_1fb290:`（L62891）・table `[257186]`。audit PASS（problems 0） | `main_capture_fullenv_3`: 止点 **0x1fb180** へ移動・vblank=131300・dma 16732→16743・elapsed 34分1秒・heap allocFailCount=0（minGap=0x10e80）・frame.png あり |
| 0x1fb180 | 適用済み（単点）・**前進確認済み** | `main_capture_fullenv_3` の missing-target（`IndirectCall op=JALR source=0x280f30 target=0x1fb180`＋self-jump）。**thunk ではなく実コード先頭**（`lw $a1,0x74($a0)`・part_008:62529）。apply 実測: `case 0x1fb180u: goto label_1fb180;`（L61009）・`label_1fb180:`（L62530）・table `[257118]`。audit PASS | `main_capture_fullenv_4`: 止点 **0x1fd3f0** へ移動・vblank=132800・dma 16743→16744・elapsed 30分56秒・allocFailCount=0・frame.png 527,260 bytes |
| 0x1fd3f0 | 適用済み（単点）・**前進確認済み**（stall vblank は減少したが進行は前進） | `main_capture_fullenv_4` の missing-target（`IndirectCall op=JALR source=0x280dcc target=0x1fd3f0`＋self-jump・`ra=0x280dd4`）。**`jr $ra` の return stub**（part_008:74019）で未登録。apply 実測: table `[259322]`・audit PASS・増分ビルド 1分10秒（exe @05:45:57） | `main_capture_fullenv_5`: 止点 **0x1fcee0** へ移動・stall vblank=130100（132800 から減少）・**dma/gif 16744→16749**・**frame.png のゲームタイマー 73→72**（THOUGHTER の姿勢・位置も進行）・elapsed 31分5秒・allocFailCount=0 |
| 0x1fcee0 | 適用済み（単点）・**前進確認済み** | `main_capture_fullenv_5` の missing-target（`IndirectCall op=JALR source=0x280dcc target=0x1fcee0`＋self-jump）。同じ `jr $ra` return stub（part_008:72402）。apply 実測: `APPLIED: 2 generated edits, 1 register lines`・audit PASS・増分ビルド 1分11秒（exe 56,747,008 @06:21:46） | `main_capture_fullenv_6`: 止点 **0x1fe7f0** へ移動・vblank=132780・**dma/gif 16749→16779（+30・現連鎖で最大の増加）**・elapsed 31分26秒・`frame.png` 502,739 bytes は同じタイマー 72 だが animation 状態が変わった（THOUGHTER 起き上がり・白服キャラと並立・下部の転倒キャラ消失） |
| 0x1fe7f0 | 適用済み（単点）・**前進確認済み** | `main_capture_fullenv_6` の missing-target（`IndirectCall op=JALR source=0x280dcc target=0x1fe7f0`＋self-jump）。`jr $ra` return stub（part_008:80799）。apply 実測: table `[260602]`・audit PASS・増分ビルド 1分8秒（exe @06:56:28） | `main_capture_fullenv_7`: 止点 **0x1fd820** へ移動・vblank=128199・**dma/gif 16779→16896（+117）**・elapsed 30分39秒・frame.png 539,326 bytes（タイマー 72・animation 継続） |
| 0x1fd820 | 適用済み（単点）・検証 run 待ち | `main_capture_fullenv_7` の missing-target（`IndirectCall op=JALR source=0x280dcc target=0x1fd820`＋self-jump）。`jr $ra` return stub（part_008:75398）。apply 実測: table `[259590]`・audit PASS・増分ビルド 1分9秒・exit:0（exe @07:30:22） | 検証 run 待ち（`main_capture_fullenv_8`）。**次の単点適用は方針判断（return stub 自動扱い案）の回答まで保留** |
| 0x1fb090 / 0x1fad40 | 未登録 thunk（`j func_20D340`・part_008:62230 / 60124）・次候補 | 同一 thunk 群 8 箇所のうち未登録はこの 2 件（0x1fa950・0x1fac00・0x1faf10・0x1fb290・0x1fb510・0x1fb770 は登録済み）。まだ runtime missing-target としては未観測 | - |
| 0x1fe6c0 | partial env 限定の止点（full env では unresolved 観測ゼロ・適用優先度を下げた） | 採取 A/B runtime 証拠（partial env）。`scratch/r004_candidates_jumpin_1fe6c0.txt`（audit PASS・未適用） | - |
| 0x1fc4c0 | 適用済み（登録行あり） | 旧 wall・diag5x 期 | 領域前進実績 |
| 0x1fe6d0 | 適用済み | remote triage 期 wall・登録行 `[260530]` | 0x1fe6c0 側が新しい jump-in 例 |
| 0x1ff5a0 | 適用済み | relay diag102 期 wall・登録行 `[261478]` | - |
| 0x1ff990 | 適用済み | relay diag101 期 wall・登録行 `[261730]` | - |
| 0x1ffb70 | 適用済み | relay diag99 期 wall・登録行 `[261850]` | - |
| 0x1fb5f0 | 適用済み | 登録行 `[257402]` | - |
| 静的候補 4138 件 | 未検証（列挙のみ・一括登録禁止） | `scratch/jumpin_gaps_sub_001faff0.txt`（refs 順） | - |

## vendor 再生成時の再適用（jump-in 成果の保持）

- 恒久 patch `tools/analysis/patches/ps2recomp-scratch-modifications.patch` は**手書き runtime 源 15 ファイルのみ**を収録する（2026-12-03 実測: `staged_files=15 patch_files=15 / verify applied_files=15 gap_files=0`、`diff --git` 一覧に `src/runner/generated/*`・`register_functions.cpp` は含まれない）。生成 C++ は著作権境界でリポジトリに置かないため、**jump-in 適用（case/label/table 行）は patch に載らない**。
- jump-in 成果の再現は候補ファイル从再適用で行う。恒久置き場: `tools/analysis/r004/candidates/`（git 追跡。現状 `r004_candidates_jumpin_1fb510/1fb290/1fb180/1fd3f0/1fe6c0.txt`）。手順: vendor を再クローン → patch 適用（`docs/ai/reference/ps2recomp-scratch-environment.md` §0.1）→ `python tools/r004/pipeline/r004_apply_dispatch_entries_v2.py tools/analysis/r004/candidates/<file> --apply` を**1 件ずつ**（各後に audit）→ ninja 増分ビルド → 採取 run で終端確認。
- 新しい適用・棄却が発生するたびに本節のファイル一覧と §候補状態表を同時更新する。

## 更新ルール

- 本ファイルは `AGENTS.md` §「続行手順（作業の入口）」の jump-in 欠落系統の入口と §「重要事項」→ §「jump-in 欠落系統の標準手順（要点）」から参照される。手順そのものを変えたときは AGENTS.md の要点行も同時に更新する（`python tools/analysis/agents_pointer_check.py` で導線検査）。
- 適用・棄却の判定が発生するたびに本表の該当行を更新する（状態・適用 run slug・検証結果の終端観測）。セッションが変わったら本ファイルと `docs/ai/current-task.tsv` から再開する。
- 採取装置の恒久仕様は `docs/ai/reference/r004-dispatch-candidate-loop.md` §採取と、`docs/ai/decisions/2026-12-02-review-runtime-stall-capture-device.md` を参照。
